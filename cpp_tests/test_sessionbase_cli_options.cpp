#include <gtest/gtest.h>

#include <algorithm>
#include <functional>
#include <string>
#include <vector>

#include "exceptionsbase.h"
#include "sessionbase.h"

#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif

class SessionBaseCliOptionsTest : public ::testing::Test {};

TEST_F(SessionBaseCliOptionsTest, PrintOptionsConstructor) {
   SessionOptions opts;
   opts.hostname = "localhost";
   opts.port_number = "161";
   opts.version = "1";
   opts.community = "public";
   opts.retries = "";
   opts.timeout = "";
   opts.print_enums_numerically = true;
   opts.print_full_oids = true;
   opts.print_oids_numerically = true;
   opts.print_timeticks_numerically = true;
   opts.print_hex_strings = true;
   SessionBase session(opts);
   auto args = session._get_args();
   std::vector<std::string> expected = {"-c", "public", "-v", "1", "-O", "e", "-O",           "f",
                                        "-O", "n",      "-O", "t", "-O", "x", "localhost:161"};
   ASSERT_EQ(args, expected);
}

TEST_F(SessionBaseCliOptionsTest, MaxRepeatersConstructorParam) {
   SessionOptions opts;
   opts.hostname = "localhost";
   opts.port_number = "161";
   opts.version = "2c";
   opts.community = "public";
   opts.retries = "";
   opts.timeout = "";
   opts.set_max_repeaters_to_num = "25";
   SessionBase session(opts);

   auto args = session._get_args();
   EXPECT_NE(std::find(args.begin(), args.end(), "-Cr25"), args.end());
}

struct PrintOptionSetterCase {
   std::string name;
   std::function<void(SessionBase&, bool)> setter;
   std::function<bool(SessionBase const&)> getter;
};

class SessionBasePrintOptionSetterTest : public ::testing::TestWithParam<PrintOptionSetterCase> {};

TEST_P(SessionBasePrintOptionSetterTest, TogglesOutputFlag) {
   PrintOptionSetterCase const& tc = GetParam();
   SessionBase session(SessionOptions{"localhost", "161", "2c", "public"});

   tc.setter(session, true);
   EXPECT_TRUE(tc.getter(session));
   auto args_on = session._get_args();
   EXPECT_NE(std::find(args_on.begin(), args_on.end(), "-O"), args_on.end());

   tc.setter(session, false);
   EXPECT_FALSE(tc.getter(session));
   auto args_off = session._get_args();
   EXPECT_EQ(std::find(args_off.begin(), args_off.end(), "-O"), args_off.end());
   EXPECT_GT(args_on.size(), args_off.size());
}

INSTANTIATE_TEST_SUITE_P(
    PrintOptionSetters,
    SessionBasePrintOptionSetterTest,
    ::testing::Values(
        PrintOptionSetterCase{
            "PrintEnumsNumerically",
            [](SessionBase& s, bool v) { s._set_print_enums_numerically(v); },
            [](SessionBase const& s) { return s._get_print_enums_numerically(); }},
        PrintOptionSetterCase{"PrintFullOids",
                              [](SessionBase& s, bool v) { s._set_print_full_oids(v); },
                              [](SessionBase const& s) { return s._get_print_full_oids(); }},
        PrintOptionSetterCase{"PrintOidsNumerically",
                              [](SessionBase& s, bool v) { s._set_print_oids_numerically(v); },
                              [](SessionBase const& s) { return s._get_print_oids_numerically(); }},
        PrintOptionSetterCase{
            "PrintTimeticksNumerically",
            [](SessionBase& s, bool v) { s._set_print_timeticks_numerically(v); },
            [](SessionBase const& s) { return s._get_print_timeticks_numerically(); }},
        PrintOptionSetterCase{"PrintHexStrings",
                              [](SessionBase& s, bool v) { s._set_print_hex_strings(v); },
                              [](SessionBase const& s) { return s._get_print_hex_strings(); }}),
    [](testing::TestParamInfo<PrintOptionSetterCase> const& info) { return info.param.name; });

struct MibSetterCase {
   std::string name;
   std::string flag;
   std::string value;
   std::function<void(SessionBase&, std::string const&)> setter;
};

class SessionBaseMibSetterTest : public ::testing::TestWithParam<MibSetterCase> {};

TEST_P(SessionBaseMibSetterTest, SetsAndClearsFlag) {
   MibSetterCase const& tc = GetParam();
   SessionBase session(SessionOptions{"localhost", "161", "2c", "public"});

   tc.setter(session, tc.value);
   auto args = session._get_args();
   EXPECT_NE(std::find(args.begin(), args.end(), tc.flag), args.end());

   tc.setter(session, "");
   args = session._get_args();
   EXPECT_EQ(std::find(args.begin(), args.end(), tc.flag), args.end());
}

INSTANTIATE_TEST_SUITE_P(
    MibSetters,
    SessionBaseMibSetterTest,
    ::testing::Values(
        MibSetterCase{"LoadMibs", "-m", "ALL",
                      [](SessionBase& s, std::string const& v) { s._set_load_mibs(v); }},
        MibSetterCase{"MibDirectories", "-M", "/usr/share/snmp/mibs",
                      [](SessionBase& s, std::string const& v) { s._set_mib_directories(v); }}),
    [](testing::TestParamInfo<MibSetterCase> const& info) { return info.param.name; });

TEST_F(SessionBaseCliOptionsTest, MaxRepeatersToNumSetter) {
   SessionBase session(SessionOptions{"localhost", "161", "2c", "public"});

   session._set_max_repeaters_to_num("50");
   auto args = session._get_args();
   EXPECT_NE(std::find(args.begin(), args.end(), "-Cr50"), args.end());
}

TEST_F(SessionBaseCliOptionsTest, NewCliOptionsDefaults) {
   SessionBase session;

   EXPECT_FALSE(session._get_print_only_last_symbolic_element_of_oid());
   EXPECT_FALSE(session._get_print_mib_module_id_plus_last_element());
   EXPECT_FALSE(session._get_print_oids_ucd_style());
   EXPECT_FALSE(session._get_print_ascii_strings());
   EXPECT_FALSE(session._get_print_leading_zero_for_hex());
   EXPECT_FALSE(session._get_print_text_along_with_hex_strings());
   EXPECT_FALSE(session._get_dont_break_oid_indexes_down());
   EXPECT_FALSE(session._get_escape_quotes_in_string_indices());
   EXPECT_FALSE(session._get_extended_index_format());
   EXPECT_FALSE(session._get_dont_print_units());
   EXPECT_EQ(session._get_display_float_precision(), "");

   EXPECT_FALSE(session._get_do_regex_matching_for_mib_node());
   EXPECT_FALSE(session._get_dont_apply_display_hints());
   EXPECT_FALSE(session._get_dont_check_values_for_range());
   EXPECT_FALSE(session._get_do_random_access_to_oid_labels());
   EXPECT_FALSE(session._get_top_level_oids_must_have_dot_prefix());
   EXPECT_EQ(session._get_append_oid_suffix(), "");
   EXPECT_EQ(session._get_prepend_oid_prefix(), "");

   EXPECT_EQ(session._get_set_non_repeaters_to_num(), "");
   EXPECT_FALSE(session._get_dont_check_returned_oids_are_increasing());
   EXPECT_FALSE(session._get_include_given_oid_in_search_range());
   EXPECT_FALSE(session._get_dont_include_given_oid());
   EXPECT_EQ(session._get_end_walk_at_oid(), "");
   EXPECT_FALSE(session._get_dont_fix_errors_and_retry());
   EXPECT_FALSE(session._get_allow_underlines_in_mib_symbols());
   EXPECT_FALSE(session._get_disallow_double_dash_to_terminate_comments());
   EXPECT_FALSE(session._get_replace_mib_symbols_from_latest_module());
}

namespace {

void expect_all_new_cli_options(SessionBase const& session,
                                std::string const& display_float_precision,
                                std::string const& append_oid_suffix,
                                std::string const& prepend_oid_prefix,
                                std::string const& set_non_repeaters_to_num,
                                std::string const& end_walk_at_oid) {
   EXPECT_TRUE(session._get_print_only_last_symbolic_element_of_oid());
   EXPECT_TRUE(session._get_print_mib_module_id_plus_last_element());
   EXPECT_TRUE(session._get_print_oids_ucd_style());
   EXPECT_TRUE(session._get_print_ascii_strings());
   EXPECT_TRUE(session._get_print_leading_zero_for_hex());
   EXPECT_TRUE(session._get_print_text_along_with_hex_strings());
   EXPECT_TRUE(session._get_dont_break_oid_indexes_down());
   EXPECT_TRUE(session._get_escape_quotes_in_string_indices());
   EXPECT_TRUE(session._get_extended_index_format());
   EXPECT_TRUE(session._get_dont_print_units());
   EXPECT_EQ(session._get_display_float_precision(), display_float_precision);
   EXPECT_TRUE(session._get_do_regex_matching_for_mib_node());
   EXPECT_TRUE(session._get_dont_apply_display_hints());
   EXPECT_TRUE(session._get_dont_check_values_for_range());
   EXPECT_TRUE(session._get_do_random_access_to_oid_labels());
   EXPECT_TRUE(session._get_top_level_oids_must_have_dot_prefix());
   EXPECT_EQ(session._get_append_oid_suffix(), append_oid_suffix);
   EXPECT_EQ(session._get_prepend_oid_prefix(), prepend_oid_prefix);
   EXPECT_EQ(session._get_set_non_repeaters_to_num(), set_non_repeaters_to_num);
   EXPECT_TRUE(session._get_dont_check_returned_oids_are_increasing());
   EXPECT_TRUE(session._get_include_given_oid_in_search_range());
   EXPECT_TRUE(session._get_dont_include_given_oid());
   EXPECT_EQ(session._get_end_walk_at_oid(), end_walk_at_oid);
   EXPECT_TRUE(session._get_dont_fix_errors_and_retry());
   EXPECT_TRUE(session._get_allow_underlines_in_mib_symbols());
   EXPECT_TRUE(session._get_disallow_double_dash_to_terminate_comments());
   EXPECT_TRUE(session._get_replace_mib_symbols_from_latest_module());
}

} // namespace

TEST_F(SessionBaseCliOptionsTest, NewCliOptionsConstructorAndArgs) {
   SessionOptions opts;
   opts.hostname = "localhost";
   opts.port_number = "161";
   opts.version = "2c";
   opts.community = "public";
   opts.set_max_repeaters_to_num = "10";
   opts.print_only_last_symbolic_element_of_oid = true;
   opts.print_mib_module_id_plus_last_element = true;
   opts.print_oids_ucd_style = true;
   opts.print_ascii_strings = true;
   opts.print_leading_zero_for_hex = true;
   opts.print_text_along_with_hex_strings = true;
   opts.dont_break_oid_indexes_down = true;
   opts.escape_quotes_in_string_indices = true;
   opts.extended_index_format = true;
   opts.dont_print_units = true;
   opts.display_float_precision = "%.2f";
   opts.do_regex_matching_for_mib_node = true;
   opts.dont_apply_display_hints = true;
   opts.dont_check_values_for_range = true;
   opts.do_random_access_to_oid_labels = true;
   opts.top_level_oids_must_have_dot_prefix = true;
   opts.append_oid_suffix = ".1";
   opts.prepend_oid_prefix = ".iso";
   opts.set_non_repeaters_to_num = "2";
   opts.dont_check_returned_oids_are_increasing = true;
   opts.include_given_oid_in_search_range = true;
   opts.dont_include_given_oid = true;
   opts.end_walk_at_oid = "1.3.6.1.2.1.2";
   opts.dont_fix_errors_and_retry = true;
   opts.allow_underlines_in_mib_symbols = true;
   opts.disallow_double_dash_to_terminate_comments = true;
   opts.replace_mib_symbols_from_latest_module = true;
   SessionBase session(opts);

   expect_all_new_cli_options(session, "%.2f", ".1", ".iso", "2", "1.3.6.1.2.1.2");

   auto const& args = session._get_args();
   auto has_pair = [&args](std::string const& a, std::string const& b) {
      for (size_t i = 0; i + 1 < args.size(); ++i) {
         if (args[i] == a && args[i + 1] == b) {
            return true;
         }
      }
      return false;
   };
   auto has_single = [&args](std::string const& a) {
      return std::find(args.begin(), args.end(), a) != args.end();
   };

   EXPECT_TRUE(has_pair("-O", "s"));
   EXPECT_TRUE(has_pair("-O", "S"));
   EXPECT_TRUE(has_pair("-O", "u"));
   EXPECT_TRUE(has_pair("-O", "a"));
   EXPECT_TRUE(has_pair("-O", "0"));
   EXPECT_TRUE(has_pair("-O", "T"));
   EXPECT_TRUE(has_pair("-O", "b"));
   EXPECT_TRUE(has_pair("-O", "E"));
   EXPECT_TRUE(has_pair("-O", "X"));
   EXPECT_TRUE(has_pair("-O", "U"));
   EXPECT_TRUE(has_pair("-Op", ".2"));
   EXPECT_TRUE(has_pair("-I", "b"));
   EXPECT_TRUE(has_pair("-I", "h"));
   EXPECT_TRUE(has_pair("-I", "r"));
   EXPECT_TRUE(has_pair("-I", "R"));
   EXPECT_TRUE(has_pair("-I", "u"));
   EXPECT_TRUE(has_pair("-Is", ".1"));
   EXPECT_TRUE(has_pair("-IS", ".iso"));
   EXPECT_TRUE(has_single("-Cr10"));
   EXPECT_TRUE(has_single("-Cn2"));
   EXPECT_TRUE(has_single("-Cc"));
   EXPECT_TRUE(has_single("-Ci"));
   EXPECT_TRUE(has_single("-CI"));
   EXPECT_TRUE(has_pair("-CE", "1.3.6.1.2.1.2"));
   EXPECT_TRUE(has_single("-Cf"));
   EXPECT_TRUE(has_pair("-P", "u"));
   EXPECT_TRUE(has_pair("-P", "c"));
   EXPECT_TRUE(has_pair("-P", "R"));
}

TEST_F(SessionBaseCliOptionsTest, FromOptionsStaticFactory) {
   SessionOptions opts;
   opts.hostname = "localhost";
   opts.port_number = "11161";
   opts.version = "2c";
   opts.community = "public";
   opts.print_oids_numerically = true;
   opts.allow_underlines_in_mib_symbols = true;

   SessionBase session = SessionBase::from_options(opts);
   EXPECT_EQ(session._get_hostname(), "localhost");
   EXPECT_EQ(session._get_port_number(), "11161");
   EXPECT_EQ(session._get_version(), "2c");
   EXPECT_TRUE(session._get_print_oids_numerically());
   EXPECT_TRUE(session._get_allow_underlines_in_mib_symbols());
}

TEST_F(SessionBaseCliOptionsTest, NewCliOptionsSetters) {
   SessionBase session(SessionOptions{"localhost", "161", "2c", "public"});

   session._set_print_only_last_symbolic_element_of_oid(true);
   session._set_print_mib_module_id_plus_last_element(true);
   session._set_print_oids_ucd_style(true);
   session._set_print_ascii_strings(true);
   session._set_print_leading_zero_for_hex(true);
   session._set_print_text_along_with_hex_strings(true);
   session._set_dont_break_oid_indexes_down(true);
   session._set_escape_quotes_in_string_indices(true);
   session._set_extended_index_format(true);
   session._set_dont_print_units(true);
   session._set_display_float_precision("%.3f");
   session._set_do_regex_matching_for_mib_node(true);
   session._set_dont_apply_display_hints(true);
   session._set_dont_check_values_for_range(true);
   session._set_do_random_access_to_oid_labels(true);
   session._set_top_level_oids_must_have_dot_prefix(true);
   session._set_append_oid_suffix(".0");
   session._set_prepend_oid_prefix(".1.3");
   session._set_set_non_repeaters_to_num("4");
   session._set_dont_check_returned_oids_are_increasing(true);
   session._set_include_given_oid_in_search_range(true);
   session._set_dont_include_given_oid(true);
   session._set_end_walk_at_oid(".1.3.6.1");
   session._set_dont_fix_errors_and_retry(true);
   session._set_allow_underlines_in_mib_symbols(true);
   session._set_disallow_double_dash_to_terminate_comments(true);
   session._set_replace_mib_symbols_from_latest_module(true);

   expect_all_new_cli_options(session, "%.3f", ".0", ".1.3", "4", ".1.3.6.1");

   auto const& args = session._get_args();
   EXPECT_NE(std::find(args.begin(), args.end(), "-Cn4"), args.end());
   EXPECT_NE(std::find(args.begin(), args.end(), "-Cf"), args.end());
   EXPECT_NE(std::find(args.begin(), args.end(), "-Op"), args.end());
   EXPECT_NE(std::find(args.begin(), args.end(), "-P"), args.end());
}

struct ScopedCFlagsCase {
   std::string name;
   std::string target_oid;
   std::function<void(SessionBase&, std::string const&)> invoke;
   std::vector<std::string> expected_present;
   std::vector<std::string> expected_absent;
};

class SessionBaseOperationScopedCFlagsTest : public ::testing::TestWithParam<ScopedCFlagsCase> {};

TEST_P(SessionBaseOperationScopedCFlagsTest, ScopesCFlagsWithoutParseError) {
   ScopedCFlagsCase const& tc = GetParam();
   SessionOptions opts;
   opts.hostname = "localhost";
   opts.port_number = "11161";
   opts.version = "2c";
   opts.community = "public";
   opts.retries = "0";
   opts.timeout = "1";
   SessionBase session(opts);
   session._set_max_repeaters_to_num("5");
   session._set_set_non_repeaters_to_num("1");
   session._set_dont_check_returned_oids_are_increasing(true);
   session._set_include_given_oid_in_search_range(true);
   session._set_dont_include_given_oid(true);
   session._set_end_walk_at_oid(".1.3.6.1.2.1.2");
   session._set_dont_fix_errors_and_retry(true);

   try {
      tc.invoke(session, tc.target_oid);
   } catch (ParseErrorBase const& e) {
      FAIL() << tc.name << " threw ParseErrorBase: " << e.what();
   } catch (std::exception const&) {
   }

   auto const& args = session._get_args();
   auto has_arg = [&args](std::string const& flag) {
      return std::find(args.begin(), args.end(), flag) != args.end();
   };

   for (auto const& flag : tc.expected_present) {
      EXPECT_TRUE(has_arg(flag)) << "Expected flag present: " << flag;
   }
   for (auto const& flag : tc.expected_absent) {
      EXPECT_FALSE(has_arg(flag)) << "Expected flag absent: " << flag;
   }
}

INSTANTIATE_TEST_SUITE_P(
    OperationScopedCFlags,
    SessionBaseOperationScopedCFlagsTest,
    ::testing::Values(
        ScopedCFlagsCase{"Get",
                         ".1.3.6.1.2.1.1.1.0",
                         [](SessionBase& s, std::string const& oid) { (void)s.get(oid); },
                         {"-Cf"},
                         {"-Cr5", "-Cn1", "-Cc"}},
        ScopedCFlagsCase{"Walk",
                         ".1.3.6.1.2.1.1",
                         [](SessionBase& s, std::string const& oid) { (void)s.walk(oid); },
                         {"-Cc", "-Ci", "-CI", "-CE"},
                         {"-Cr5", "-Cf"}},
        ScopedCFlagsCase{"BulkGet",
                         ".1.3.6.1.2.1.1.1.0",
                         [](SessionBase& s, std::string const& oid) { (void)s.bulk_get(oid); },
                         {"-Cr5", "-Cn1"},
                         {"-Cc", "-Cf"}},
        ScopedCFlagsCase{"BulkWalk",
                         ".1.3.6.1.2.1.1",
                         [](SessionBase& s, std::string const& oid) { (void)s.bulk_walk(oid); },
                         {"-Cr5", "-Cn1", "-Cc", "-Ci"},
                         {"-CI", "-CE", "-Cf"}}),
    [](testing::TestParamInfo<ScopedCFlagsCase> const& info) { return info.param.name; });

TEST(SessionBaseTransportOptionsTest, LocalAddressAndTransportConfigDefaultsAndSetters) {
   SessionOptions opts;
   opts.hostname = "localhost";
   opts.port_number = "11161";
   opts.version = "2c";
   opts.community = "public";
   SessionBase session(opts);

   EXPECT_EQ(session._get_local_address(), "");
   EXPECT_TRUE(session._get_transport_configuration().empty());

   session._set_local_address("127.0.0.1");
   session._set_transport_configuration({"sourceAddr=127.0.0.1", "", "defDomain=udp"});

   EXPECT_EQ(session._get_local_address(), "127.0.0.1");
   ASSERT_EQ(session._get_transport_configuration().size(), 3u);

   auto const& args = session._get_args();
   auto has_pair = [&args](std::string const& flag, std::string const& val) {
      for (size_t i = 0; i + 1 < args.size(); ++i) {
         if (args[i] == flag && args[i + 1] == val) {
            return true;
         }
      }
      return false;
   };
   EXPECT_TRUE(has_pair("-s", "127.0.0.1"));
   EXPECT_TRUE(has_pair("-T", "sourceAddr=127.0.0.1"));
   EXPECT_TRUE(has_pair("-T", "defDomain=udp"));
   // Empty transport_configuration entry must not emit a stray -T flag.
   EXPECT_EQ(std::count(args.begin(), args.end(), std::string("-T")), 2);
}

TEST(SessionBaseTransportOptionsTest, InvalidTransportConfigThrowsParseError) {
   SessionOptions opts;
   opts.hostname = "localhost";
   opts.port_number = "11161";
   opts.version = "2c";
   opts.community = "public";
   opts.retries = "0";
   opts.timeout = "1";
   opts.transport_configuration = {"missing_equals_sign"};
   SessionBase session(opts);

   EXPECT_THROW((void)session.get(".1.3.6.1.2.1.1.1.0"), ParseErrorBase);
}

#if defined(__clang__) || defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
