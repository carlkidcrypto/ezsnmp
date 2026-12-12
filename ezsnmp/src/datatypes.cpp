#include "datatypes.h"

#include <algorithm>
#include <cctype> // For ::isspace, ::isdigit
#include <string>
#include <string_view>

namespace {

inline int hex_nibble(unsigned char c) noexcept {
   if (c >= '0' && c <= '9') {
      return c - '0';
   }
   if (c >= 'a' && c <= 'f') {
      return 10 + (c - 'a');
   }
   if (c >= 'A' && c <= 'F') {
      return 10 + (c - 'A');
   }
   return -1;
}

inline std::string_view extract_numeric_view(std::string_view val_str) noexcept {
   // 1. Match first "(<digits>)" anywhere in val_str (e.g. "up(1)", "Timeticks: (60000) ...")
   std::size_t pos = 0;
   while ((pos = val_str.find('(', pos)) != std::string_view::npos) {
      std::size_t const start = pos + 1;
      std::size_t end = start;
      while (end < val_str.size() && std::isdigit(static_cast<unsigned char>(val_str[end]))) {
         ++end;
      }
      if (end > start && end < val_str.size() && val_str[end] == ')') {
         return val_str.substr(start, end - start);
      }
      pos = start;
   }

   // 2. Match optional leading whitespace, optional '-', then one or more digits
   std::size_t i = 0;
   while (i < val_str.size() && std::isspace(static_cast<unsigned char>(val_str[i]))) {
      ++i;
   }
   std::size_t const start = i;
   if (i < val_str.size() && val_str[i] == '-') {
      ++i;
   }
   std::size_t const digit_start = i;
   while (i < val_str.size() && std::isdigit(static_cast<unsigned char>(val_str[i]))) {
      ++i;
   }
   if (i > digit_start) {
      return val_str.substr(start, i - start);
   }

   return val_str;
}

} // namespace

Result::ConvertedValue Result::_make_converted_value(std::string const& type,
                                                     std::string const& value) {
   // Convert type to lower case for case-insensitive comparison
   std::string type_lower = type;
   std::transform(type_lower.begin(), type_lower.end(), type_lower.begin(),
                  [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

   // Helper lambda for numeric conversions to reduce code duplication
   auto convert_numeric = [&](auto stox_func) -> Result::ConvertedValue {
      std::string_view const numeric_view = extract_numeric_view(value);
      if (numeric_view.empty() && value.empty()) {
         return type + " Conversion Error: Empty value for numeric type";
      }
      try {
         // Numeric strings fit in SSO (<= 22 chars) so this avoids heap allocation.
         return stox_func(std::string(numeric_view));
      } catch (std::exception const& e) {
         return type + " Conversion Error: " + e.what();
      }
   };

   if (type_lower == "integer" || type_lower == "integer32") {
      return convert_numeric([](std::string const& s) { return std::stoi(s); });
   } else if (type_lower == "gauge32" || type_lower == "counter32" || type_lower == "timeticks") {
      return convert_numeric(
          [](std::string const& s) { return static_cast<uint32_t>(std::stoul(s)); });
   } else if (type_lower == "counter64") {
      return convert_numeric(
          [](std::string const& s) { return static_cast<uint64_t>(std::stoull(s)); });
   } else if (type_lower == "hex-string") {
      std::vector<unsigned char> byte_vector;
      std::size_t const n = value.size();
      byte_vector.reserve(n / 3 + 1);

      // Parse line-by-line without stringstream allocations so Net-SNMP -O T
      // ASCII annotations (e.g. "48 65 6C 6C 6F  [Hello]") are stripped before
      // hex byte parsing while Result::value preserves the full display text.
      std::size_t line_start = 0;
      while (line_start < n) {
         std::size_t const nl = value.find('\n', line_start);
         std::size_t line_end = (nl == std::string::npos) ? n : nl;
         std::size_t const next_line = (nl == std::string::npos) ? n : (nl + 1);

         while (line_end > line_start &&
                (value[line_end - 1] == '\r' || value[line_end - 1] == ' ' ||
                 value[line_end - 1] == '\t')) {
            --line_end;
         }
         if (line_end > line_start && value[line_end - 1] == ']') {
            std::size_t const open_bracket = value.find('[', line_start);
            if (open_bracket != std::string::npos && open_bracket > line_start &&
                open_bracket < line_end &&
                (value[open_bracket - 1] == ' ' || value[open_bracket - 1] == '\t')) {
               line_end = open_bracket;
            }
         }

         std::size_t i = line_start;
         while (i < line_end) {
            while (i < line_end && std::isspace(static_cast<unsigned char>(value[i]))) {
               ++i;
            }
            if (i >= line_end) {
               break;
            }
            std::size_t const tok_start = i;
            while (i < line_end && !std::isspace(static_cast<unsigned char>(value[i]))) {
               ++i;
            }
            std::size_t const tok_len = i - tok_start;
            if (tok_len > 2) {
               return type + " Conversion Error: Malformed hex part '" +
                      value.substr(tok_start, tok_len) + "'";
            }
            int const hi = hex_nibble(static_cast<unsigned char>(value[tok_start]));
            if (hi < 0) {
               return type + " Conversion Error: Malformed hex part '" +
                      value.substr(tok_start, tok_len) + "'";
            }
            unsigned char byte_val = static_cast<unsigned char>(hi);
            if (tok_len == 2) {
               int const lo = hex_nibble(static_cast<unsigned char>(value[tok_start + 1]));
               if (lo < 0) {
                  return type + " Conversion Error: Malformed hex part '" +
                         value.substr(tok_start, tok_len) + "'";
               }
               byte_val = static_cast<unsigned char>((hi << 4) | lo);
            }
            byte_vector.push_back(byte_val);
         }

         line_start = next_line;
      }
      return byte_vector;

   } else if (type_lower == "octetstr") {
      // Convert string to vector of unsigned chars (byte-by-byte)
      std::vector<unsigned char> byte_vector;
      byte_vector.reserve(value.length()); // Optimize allocation
      for (char c : value) {
         byte_vector.push_back(static_cast<unsigned char>(c));
      }
      return byte_vector;

   } else if (type_lower == "string" || // STRING typically represents printable text
              type_lower == "oid" || type_lower == "objid" || // OID as string representation
              type_lower == "objidentity" || type_lower == "ipaddress" ||
              type_lower == "network address" || // IP addresses as string
              type_lower == "opaque" || type_lower == "bitstring" || type_lower == "nsapaddress" ||
              type_lower == "traptype" || type_lower == "notiftype" || type_lower == "objgroup" ||
              type_lower == "notifgroup" || type_lower == "modid" || type_lower == "agentcap" ||
              type_lower == "modcomp" || type_lower == "null" || type_lower == "other") {
      // For these types, the 'value' string itself is the most appropriate representation
      // for 'converted_value' if no further specific C++ type conversion is needed.
      return value; // Return the original string value
   }

   // Fallback for truly unknown types
   return "Unknown Type Conversion";
}

std::string Result::_converted_value_to_string() const {
   // Use std::visit for type-safe, idiomatic variant handling (as suggested by Gemini review)
   return std::visit(
       [](auto&& arg) -> std::string {
          using T = std::decay_t<decltype(arg)>;

          if constexpr (std::is_same_v<T, int>) {
             return std::to_string(arg);
          } else if constexpr (std::is_same_v<T, uint32_t>) {
             return std::to_string(arg);
          } else if constexpr (std::is_same_v<T, uint64_t>) {
             return std::to_string(arg);
          } else if constexpr (std::is_same_v<T, double>) {
             return std::to_string(arg);
          } else if constexpr (std::is_same_v<T, std::string>) {
             return arg;
          } else if constexpr (std::is_same_v<T, std::vector<unsigned char>>) {
             static constexpr char kHex[] = "0123456789abcdef";
             std::size_t const shown = std::min(arg.size(), std::size_t(32));
             std::string out;
             out.reserve(16 + shown * 3 + 3);
             out += "bytes[";
             out += std::to_string(arg.size());
             out += "]: ";
             for (std::size_t i = 0; i < shown; ++i) {
                if (i > 0) {
                   out.push_back(' ');
                }
                unsigned char const b = arg[i];
                out.push_back(kHex[b >> 4]);
                out.push_back(kHex[b & 0x0F]);
             }
             if (arg.size() > 32) {
                out += "...";
             }
             return out;
          } else {
             return "<variant holds unexpected type>";
          }
       },
       converted_value);
}

std::string Result::_to_string() const {
   return "oid: " + this->oid + ", index: " + this->index + ", type: " + this->type +
          ", value: " + this->value + ", converted_value: " + _converted_value_to_string();
}

void Result::update_converted_value() {
   this->converted_value = _make_converted_value(this->type, this->value);
}