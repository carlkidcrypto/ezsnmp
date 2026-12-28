import warnings
from typing import Any

from .sessionbase import SessionBase, SessionOptions

# Legacy positional parameter order preserved for backwards compatibility.
# Passing positional arguments to Session(...) is deprecated; pass keyword arguments instead.
_LEGACY_POSITIONAL_PARAMS: tuple[str, ...] = (
    "hostname",
    "port_number",
    "version",
    "community",
    "auth_protocol",
    "auth_passphrase",
    "security_engine_id",
    "context_engine_id",
    "security_level",
    "context",
    "security_username",
    "privacy_protocol",
    "privacy_passphrase",
    "boots_time",
    "retries",
    "timeout",
    "load_mibs",
    "mib_directories",
    "print_enums_numerically",
    "print_full_oids",
    "print_oids_numerically",
    "print_timeticks_numerically",
    "print_hex_strings",
    "set_max_repeaters_to_num",
)

_NEW_OPTION_PARAMS: tuple[str, ...] = (
    "print_only_last_symbolic_element_of_oid",
    "print_mib_module_id_plus_last_element",
    "print_oids_ucd_style",
    "print_ascii_strings",
    "print_leading_zero_for_hex",
    "print_text_along_with_hex_strings",
    "dont_break_oid_indexes_down",
    "escape_quotes_in_string_indices",
    "extended_index_format",
    "dont_print_units",
    "display_float_precision",
    "do_regex_matching_for_mib_node",
    "dont_apply_display_hints",
    "dont_check_values_for_range",
    "do_random_access_to_oid_labels",
    "top_level_oids_must_have_dot_prefix",
    "append_oid_suffix",
    "prepend_oid_prefix",
    "set_non_repeaters_to_num",
    "dont_check_returned_oids_are_increasing",
    "include_given_oid_in_search_range",
    "dont_include_given_oid",
    "end_walk_at_oid",
    "dont_fix_errors_and_retry",
    "allow_underlines_in_mib_symbols",
    "disallow_double_dash_to_terminate_comments",
    "replace_mib_symbols_from_latest_module",
    "local_address",
    "transport_configuration",
)

_VALID_OPTION_NAMES: frozenset[str] = frozenset(
    _LEGACY_POSITIONAL_PARAMS + _NEW_OPTION_PARAMS
)

_STR_COERCE_FIELDS: frozenset[str] = frozenset(
    ("port_number", "retries", "timeout", "set_non_repeaters_to_num")
)

_OPTION_GROUPS: dict[str, frozenset[str]] = {
    "connection": frozenset(
        (
            "hostname",
            "port_number",
            "version",
            "retries",
            "timeout",
            "local_address",
            "transport_configuration",
        )
    ),
    "auth": frozenset(
        (
            "community",
            "auth_protocol",
            "auth_passphrase",
            "security_engine_id",
            "context_engine_id",
            "security_level",
            "context",
            "security_username",
            "privacy_protocol",
            "privacy_passphrase",
            "boots_time",
        )
    ),
    "mib": frozenset(
        (
            "load_mibs",
            "mib_directories",
            "allow_underlines_in_mib_symbols",
            "disallow_double_dash_to_terminate_comments",
            "replace_mib_symbols_from_latest_module",
        )
    ),
    "output": frozenset(
        (
            "print_enums_numerically",
            "print_full_oids",
            "print_oids_numerically",
            "print_timeticks_numerically",
            "print_hex_strings",
            "print_only_last_symbolic_element_of_oid",
            "print_mib_module_id_plus_last_element",
            "print_oids_ucd_style",
            "print_ascii_strings",
            "print_leading_zero_for_hex",
            "print_text_along_with_hex_strings",
            "dont_break_oid_indexes_down",
            "escape_quotes_in_string_indices",
            "extended_index_format",
            "dont_print_units",
            "display_float_precision",
        )
    ),
    "input_options": frozenset(
        (
            "do_regex_matching_for_mib_node",
            "dont_apply_display_hints",
            "dont_check_values_for_range",
            "do_random_access_to_oid_labels",
            "top_level_oids_must_have_dot_prefix",
            "append_oid_suffix",
            "prepend_oid_prefix",
        )
    ),
    "app": frozenset(
        (
            "set_max_repeaters_to_num",
            "set_non_repeaters_to_num",
            "dont_check_returned_oids_are_increasing",
            "include_given_oid_in_search_range",
            "dont_include_given_oid",
            "end_walk_at_oid",
            "dont_fix_errors_and_retry",
        )
    ),
}


class Session(SessionBase):
    """
    Python wrapper class for SessionBase, providing a Pythonic interface
    for managing Net-SNMP sessions.

    Supports SNMP v1, v2c, and v3. Wraps the underlying C++ ``SessionBase``
    class generated via SWIG. Use as a context manager (``with`` statement)
    to ensure the session is closed and resources are released automatically.

    Supported operations:

    - :meth:`get` — SNMP GET
    - :meth:`get_next` — SNMP GETNEXT
    - :meth:`walk` — SNMP WALK
    - :meth:`bulk_get` — SNMP GETBULK (v2c/v3 only)
    - :meth:`bulk_walk` — SNMP bulk WALK (v2c/v3 only)
    - :meth:`set` — SNMP SET

    Example::

        from ezsnmp import Session

        with Session(hostname='localhost', community='public', version=2) as session:
            results = session.get(['sysDescr.0', 'sysLocation.0'])
            for item in results:
                print(item.oid, item.value)
    """

    def __init__(self, *args: Any, **kwargs: Any) -> None:
        """Initialize the Session object with NetSNMP session parameters.

        All options should be passed as keyword arguments (e.g.
        ``Session(hostname="localhost", community="public", version=2)``).
        Passing positional arguments for the legacy 24 parameters is still
        supported for backwards compatibility, but emits a
        :class:`DeprecationWarning` and will be removed in a future release.

        :param hostname: The hostname or IP address of the SNMP agent.
        :type hostname: str
        :param port_number: The port number of the SNMP agent.
        :type port_number: Union[str, int]
        :param version: The SNMP version to use. All of the following forms are
            accepted and equivalent for SNMPv2c:

            - Integer ``2`` — automatically converted to ``"2c"`` internally.
            - String ``"2"`` — passed through as-is; net-snmp accepts ``-v 2``.
            - String ``"2c"`` — the canonical form; passed through as-is.

            For other versions use ``1`` / ``"1"`` (SNMPv1) or ``3`` / ``"3"``
            (SNMPv3).
        :type version: Union[str, int]
        :param community: The community string for SNMPv1/v2c.
        :type community: str
        :param auth_protocol: The authentication protocol (e.g., "MD5", "SHA").
        :type auth_protocol: str
        :param auth_passphrase: The authentication passphrase.
        :type auth_passphrase: str
        :param security_engine_id: The security engine ID.
        :type security_engine_id: str
        :param context_engine_id: The context engine ID.
        :type context_engine_id: str
        :param security_level: The security level (e.g., "noAuthNoPriv", "authNoPriv", "authPriv").
        :type security_level: str
        :param context: The SNMPv3 context name used to identify a collection of management information (SNMPv3 only).
        :type context: str
        :param security_username: The security username.
        :type security_username: str
        :param privacy_protocol: The privacy protocol (e.g., "DES", "AES").
        :type privacy_protocol: str
        :param privacy_passphrase: The privacy passphrase.
        :type privacy_passphrase: str
        :param boots_time: The SNMPv3 authoritative engine boots and time, formatted
            as "BOOTS,TIME" (e.g., "1,100"). Used to synchronize with the agent's
            time window.
        :type boots_time: str
        :param retries: The number of retries.
        :type retries: Union[str, int]
        :param timeout: The timeout value in seconds.
        :type timeout: Union[str, int]
        :param load_mibs: Comma-separated string of MIB modules to load.
        :type load_mibs: str
        :param mib_directories: Comma-separated string of directories to search for MIB files.
        :type mib_directories: str
        :param print_enums_numerically: Whether to print enums numerically.
        :type print_enums_numerically: bool
        :param print_full_oids: Whether to print full OIDs.
        :type print_full_oids: bool
        :param print_oids_numerically: Whether to print OIDs numerically.
        :type print_oids_numerically: bool
        :param print_timeticks_numerically: Whether to print timeticks numerically.
        :type print_timeticks_numerically: bool
        :param print_hex_strings: Whether to print OCTET STRING values in hex format.
        :type print_hex_strings: bool
        :param set_max_repeaters_to_num: The maximum number of repeaters for GETBULK PDUs. Defaults to 10. Only applies to :meth:`bulk_get` and :meth:`bulk_walk`.
        :type set_max_repeaters_to_num: Union[str, int]
        :param print_only_last_symbolic_element_of_oid: Print only the last symbolic OID element (``-O s``).
        :type print_only_last_symbolic_element_of_oid: bool
        :param print_mib_module_id_plus_last_element: Print module name plus last symbolic element (``-O S``).
        :type print_mib_module_id_plus_last_element: bool
        :param print_oids_ucd_style: Print OIDs in UCD-style (``-O u``).
        :type print_oids_ucd_style: bool
        :param print_ascii_strings: Print strings as ASCII (``-O a``).
        :type print_ascii_strings: bool
        :param print_leading_zero_for_hex: Print leading zeroes in hex strings (``-O 0``).
        :type print_leading_zero_for_hex: bool
        :param print_text_along_with_hex_strings: Print ASCII text alongside hex output (``-O T``).
        :type print_text_along_with_hex_strings: bool
        :param dont_break_oid_indexes_down: Disable OID index breakdown (``-O b``).
        :type dont_break_oid_indexes_down: bool
        :param escape_quotes_in_string_indices: Escape quotes in string indexes (``-O E``).
        :type escape_quotes_in_string_indices: bool
        :param extended_index_format: Print indexes in bracketed extended format (``-O X``).
        :type extended_index_format: bool
        :param dont_print_units: Suppress MIB units in output (``-O U``).
        :type dont_print_units: bool
        :param display_float_precision: Net-SNMP precision fragment for float/double output (``-O p``), e.g. ``".2"`` (complete printf formats like ``"%.2f"`` are automatically normalized).
        :type display_float_precision: str
        :param do_regex_matching_for_mib_node: Enable regex OID matching (``-I b``).
        :type do_regex_matching_for_mib_node: bool
        :param dont_apply_display_hints: Ignore MIB DISPLAY-HINTs on input (``-I h``).
        :type dont_apply_display_hints: bool
        :param dont_check_values_for_range: Disable range checks on input values (``-I r``).
        :type dont_check_values_for_range: bool
        :param do_random_access_to_oid_labels: Enable random-access OID lookup (``-I R``).
        :type do_random_access_to_oid_labels: bool
        :param top_level_oids_must_have_dot_prefix: Read OIDs relative to UCD default prefix (``-I u``).
        :type top_level_oids_must_have_dot_prefix: bool
        :param append_oid_suffix: Suffix to append to input OIDs (``-I s``).
        :type append_oid_suffix: str
        :param prepend_oid_prefix: Prefix to prepend to input OIDs (``-I S``).
        :type prepend_oid_prefix: str
        :param set_non_repeaters_to_num: Non-repeaters for GETBULK PDUs (``-C n``).
        :type set_non_repeaters_to_num: Union[str, int]
        :param dont_check_returned_oids_are_increasing: Disable lexicographical OID checks during walks (``-C c``).
        :type dont_check_returned_oids_are_increasing: bool
        :param include_given_oid_in_search_range: Include requested OID in walk results (``-C i``).
        :type include_given_oid_in_search_range: bool
        :param dont_include_given_oid: Skip GET fallback when walk returns nothing (``-C I``).
        :type dont_include_given_oid: bool
        :param end_walk_at_oid: OID at which to stop walking (``-C E``).
        :type end_walk_at_oid: str
        :param dont_fix_errors_and_retry: Disable PDU error fixing on GET/GETNEXT (``-C f``).
        :type dont_fix_errors_and_retry: bool
        :param allow_underlines_in_mib_symbols: Allow the use of underlines in MIB symbols (``-P u``).
        :type allow_underlines_in_mib_symbols: bool
        :param disallow_double_dash_to_terminate_comments: Disallow the use of ``--`` to terminate MIB comments (``-P c``).
        :type disallow_double_dash_to_terminate_comments: bool
        :param replace_mib_symbols_from_latest_module: Replace MIB symbols from the latest loaded module (``-P R``).
        :type replace_mib_symbols_from_latest_module: bool
        :param local_address: Local source address or interface to bind (``-s <LOCALNAME>``).
        :type local_address: str
        :param transport_configuration: Transport configuration ``NAME=VALUE`` pair(s) (``-T <NAME=VALUE>``). Accepts a single string or a sequence of strings.
        :type transport_configuration: Union[str, list[str], tuple[str, ...]]

        """
        if args:
            warnings.warn(
                "Passing positional arguments to Session(...) is deprecated and will be "
                "removed in a future release; pass keyword arguments instead.",
                DeprecationWarning,
                stacklevel=2,
            )
            if len(args) > len(_LEGACY_POSITIONAL_PARAMS):
                raise TypeError(
                    f"Session() takes at most {len(_LEGACY_POSITIONAL_PARAMS)} positional "
                    f"arguments ({len(args)} given)"
                )
            for name, value in zip(_LEGACY_POSITIONAL_PARAMS, args):
                if name in kwargs:
                    raise TypeError(
                        f"Session() got multiple values for argument '{name}'"
                    )
                kwargs[name] = value

        unknown = [key for key in kwargs if key not in _VALID_OPTION_NAMES]
        if unknown:
            raise TypeError(
                f"Session() got an unexpected keyword argument '{unknown[0]}'"
            )

        # set_max_repeaters_to_num defaults to "10" in Python and is applied
        # dynamically in bulk_get()/bulk_walk(); keep the C++ SessionOptions
        # field empty at construction time.
        max_repeaters = kwargs.pop("set_max_repeaters_to_num", "10")

        # Note that underlying SessionBase object depends on string parameters
        # because Net-SNMP CLI arguments are constructed from them.
        opts = SessionOptions()
        for name, value in kwargs.items():
            if name == "version":
                value = "2c" if value == 2 else str(value)
            elif name == "transport_configuration":
                if value is None:
                    value = []
                elif isinstance(value, str):
                    value = [value] if value else []
                elif isinstance(value, (list, tuple)):
                    value = [str(item) for item in value]
                else:
                    raise TypeError(
                        "transport_configuration must be a str, list, tuple, or None"
                    )
            elif name in _STR_COERCE_FIELDS:
                value = str(value)
            setattr(opts, name, value)

        # Initialize the SWIG-wrapped C++ SessionBase via super().__init__().
        # This ensures that calling inherited methods like _get_context() directly
        # on the Session object works correctly (fixes GitHub issue #656).
        super().__init__(opts)

        # Track the closed state for __del__ and multiple closes
        self._closed = False
        self.__set_max_repeaters_to_num = str(max_repeaters)

    @classmethod
    def from_options(
        cls,
        options: SessionOptions | dict[str, Any] | None = None,
        *,
        connection: dict[str, Any] | None = None,
        auth: dict[str, Any] | None = None,
        mib: dict[str, Any] | None = None,
        output: dict[str, Any] | None = None,
        input_options: dict[str, Any] | None = None,
        app: dict[str, Any] | None = None,
        **overrides: Any,
    ) -> "Session":
        """Construct a :class:`Session` from a :class:`SessionOptions` instance or grouped option dicts.

        Allows organizing large option sets into logical groups (``connection``,
        ``auth``, ``mib``, ``output``, ``input_options``, ``app``) or passing a
        pre-configured :class:`SessionOptions` struct without breaking
        ``Session(**kwargs)`` backwards compatibility.

        :param options: Optional :class:`SessionOptions` struct or flat option ``dict``.
        :param connection: Connection options (``hostname``, ``port_number``, ``version``, ``retries``, ``timeout``, ``local_address``, ``transport_configuration``).
        :param auth: Authentication options (``community``, SNMPv3 credentials/context/engine IDs).
        :param mib: MIB loading and ``-P`` parser options.
        :param output: ``-O`` output display formatting options.
        :param input_options: ``-I`` input OID/value parsing options.
        :param app: ``-C`` application-scoped options.
        :param overrides: Optional keyword overrides applied on top of ``options`` / groups.
        :return: A newly constructed :class:`Session`.
        :raises TypeError: If ``options`` has an unsupported type or any group contains unknown/misplaced keys.
        """
        merged: dict[str, Any] = {}
        if options is not None:
            if isinstance(options, SessionOptions):
                for name in _VALID_OPTION_NAMES:
                    val = getattr(options, name)
                    if name == "set_max_repeaters_to_num" and val == "":
                        continue
                    merged[name] = val
            elif isinstance(options, dict):
                merged.update(options)
            else:
                raise TypeError(
                    "options must be a SessionOptions instance, dict, or None"
                )

        group_inputs = {
            "connection": connection,
            "auth": auth,
            "mib": mib,
            "output": output,
            "input_options": input_options,
            "app": app,
        }
        for group_name, group_dict in group_inputs.items():
            if group_dict is None:
                continue
            if not isinstance(group_dict, dict):
                raise TypeError(f"{group_name} must be a dict or None")
            allowed = _OPTION_GROUPS[group_name]
            for key, val in group_dict.items():
                if key not in allowed:
                    raise TypeError(
                        f"Unexpected option '{key}' in '{group_name}' group"
                    )
                merged[key] = val

        merged.update(overrides)
        return cls(**merged)

    def __enter__(self):
        """Enter the context manager, returning the session object."""
        return self

    def __exit__(self, exc_type, exc_value, traceback):
        """Exit the context manager, automatically closing the session."""
        self.close()
        return None

    def __del__(self):
        """
        Finalizer: A last-ditch effort to call .close() when the object
        is garbage collected, preventing resource leaks.
        """

        if hasattr(self, "_closed") and not self._closed:
            try:
                self.close()
            except Exception:
                # Must not raise exceptions in __del__
                pass

    @property
    def args(self):
        """Get the tuple of arguments used for NetSNMP commands.

        :type: tuple
        """
        return super()._get_args()

    def close(self):
        """Close the SNMP session and release resources."""
        if not self._closed:
            self._closed = True
            self._close_session()

    def _close_session(self):
        return super()._close()

    def walk(self, oid="."):
        """
        Walks through the SNMP tree starting from the given OID.
        This method performs an SNMP walk operation, which retrieves a subtree of
        management values from the SNMP agent, starting from the specified OID.

        :param oid: The starting OID for the SNMP walk. Defaults to ``"."``
                which starts the walk from the top of the OID tree.
        :type oid: str

        :return: A tuple of Result objects containing SNMP variable bindings. Each Result object has
            attributes: oid (str), index (str), value (str), and type (str)
        :rtype: tuple[Result]

        :raises ConnectionError: If the exception type is `ConnectionErrorBase`.
        :raises GenericError: If the exception type is `GenericErrorBase`.
        :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`.
        :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`.
        :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`.
        :raises PacketError: If the exception type is `PacketErrorBase`.
        :raises ParseError: If the exception type is `ParseErrorBase`.
        :raises TimeoutError: If the exception type is `TimeoutErrorBase`.
        :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`.
        :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`.
        :raises Exception: If the exception type does not match any of the above, the original
            exception `e` is raised.

        Example:
            >>> from ezsnmp import Session
            >>> session = Session(hostname="localhost", community="public", version="2")
            >>> results = session.walk("1.3.6.1.2.1")
            >>> for item in results:
            ...     print("OID:", item.oid)
            ...     print("Index:", item.index)
            ...     print("Value:", item.value)
            ...     print("Type:", item.type)
            ...     print("---")
        """

        return super().walk(oid)

    def bulk_walk(self, oids=None):
        """
        Performs a bulk SNMP walk (GETBULK-based) operation to retrieve a collection of values.
        The bulk walk operation is designed to return multiple OIDs in a single request,
        making it more efficient than regular walk operations for retrieving large amounts of data.

        Requires SNMPv2c or SNMPv3. GETBULK is not supported in SNMPv1.

        Accepts either a single OID string or a list of OID strings.

        :param oids: A single OID string or a list of base OIDs to start the walks from.
            Defaults to ``None``, which is treated as an empty list.
        :type oids: Union[str, list[str], None]
        :return: A tuple of Result objects containing SNMP variable bindings. Each Result object has
            attributes: oid (str), index (str), value (str), and type (str)
        :rtype: tuple[Result]

        :raises ConnectionError: If the exception type is `ConnectionErrorBase`.
        :raises GenericError: If the exception type is `GenericErrorBase`.
        :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`.
        :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`.
        :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`.
        :raises PacketError: If the exception type is `PacketErrorBase`.
        :raises ParseError: If the exception type is `ParseErrorBase`.
        :raises TimeoutError: If the exception type is `TimeoutErrorBase`.
        :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`.
        :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`.
        :raises Exception: If the exception type does not match any of the above, the original
            exception `e` is raised.

        Example (single OID string):
            >>> from ezsnmp import Session
            >>> session = Session(hostname="localhost", community="public", version="2")
            >>> results = session.bulk_walk("1.3.6.1.2.1")
            >>> print("OID:", results[0].oid)

        Example (list of OIDs):
            >>> results = session.bulk_walk(["1.3.6.1.2.1.1", "1.3.6.1.2.1.2"])
            >>> for item in results:
            ...     print("OID:", item.oid)
            ...     print("Index:", item.index)
            ...     print("Value:", item.value)
            ...     print("Type:", item.type)
            ...     print("---")
        """

        if oids is None:
            oids = []
        self.set_max_repeaters_to_num = self.__set_max_repeaters_to_num
        try:
            return self._bulk_walk(oids)
        finally:
            self.set_max_repeaters_to_num = ""

    def _bulk_walk(self, oids):
        return super().bulk_walk(oids)

    def get(self, oids=None):
        """
        Performs an SNMP GET operation to retrieve values for one or more OIDs.

        Accepts either a single OID string or a list of OID strings.

        :param oids: A single OID string or a list of Object Identifiers (OIDs) to retrieve
            values from. Defaults to ``None``, which is treated as an empty list.
        :type oids: Union[str, list[str], None]
        :return: A tuple of Result objects containing SNMP variable bindings with attributes:
            oid (str), index (str), value (str), and type (str)
        :rtype: tuple[Result]

        :raises GenericError: If the exception type is `GenericErrorBase`.
        :raises ConnectionError: If the exception type is `ConnectionErrorBase`.
        :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`.
        :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`.
        :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`.
        :raises PacketError: If the exception type is `PacketErrorBase`.
        :raises ParseError: If the exception type is `ParseErrorBase`.
        :raises TimeoutError: If the exception type is `TimeoutErrorBase`.
        :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`.
        :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`.
        :raises Exception: If the exception type does not match any of the above, the original
            exception `e` is raised.

        Example (single OID string):
            >>> from ezsnmp import Session
            >>> session = Session(hostname="localhost", community="public", version="2")
            >>> result = session.get("1.3.6.1.2.1.1.1.0")
            >>> print("OID:", result[0].oid)

        Example (list of OIDs):
            >>> results = session.get(["1.3.6.1.2.1.1.1.0", "1.3.6.1.2.1.1.2.0"])
            >>> for item in results:
            ...     print("OID:", item.oid)
            ...     print("Index:", item.index)
            ...     print("Value:", item.value)
            ...     print("Type:", item.type)
            ...     print("---")
        """

        if not oids:
            return ()
        return super().get(oids)

    def get_next(self, oids=None):
        """
        Performs an SNMP GETNEXT operation to retrieve the next object instance for each of the specified OIDs.

        Accepts either a single OID string or a list of OID strings.

        :param oids: A single OID string or a list of Object Identifiers (OIDs) to get
            next values from. Defaults to ``None``, which is treated as an empty list.
        :type oids: Union[str, list[str], None]
        :return: A tuple of Result objects containing SNMP variable bindings with attributes:
            oid (str), index (str), value (str), and type (str)
        :rtype: tuple[Result]

        :raises GenericError: If the exception type is `GenericErrorBase`.
        :raises ConnectionError: If the exception type is `ConnectionErrorBase`.
        :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`.
        :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`.
        :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`.
        :raises PacketError: If the exception type is `PacketErrorBase`.
        :raises ParseError: If the exception type is `ParseErrorBase`.
        :raises TimeoutError: If the exception type is `TimeoutErrorBase`.
        :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`.
        :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`.
        :raises Exception: If the exception type does not match any of the above, the original
            exception `e` is raised.

        Example:
            >>> from ezsnmp import Session
            >>> session = Session(hostname="localhost", community="public", version="2")
            >>> results = session.get_next(["1.3.6.1.2.1.1.1.0"])
            >>> for item in results:
            ...     print("OID:", item.oid)
            ...     print("Index:", item.index)
            ...     print("Value:", item.value)
            ...     print("Type:", item.type)
            ...     print("---")
        """

        if not oids:
            return ()
        return super().get_next(oids)

    def bulk_get(self, oids=None):
        """
        Performs an SNMP GETBULK operation to retrieve values for one or more OIDs.

        Requires SNMPv2c or SNMPv3. GETBULK is not supported in SNMPv1.

        Accepts either a single OID string or a list of OID strings.

        :param oids: A single OID string or a list of Object Identifiers (OIDs) to retrieve
            values from. Defaults to ``None``, which is treated as an empty list.
        :type oids: Union[str, list[str], None]
        :return: A tuple of Result objects containing SNMP variable bindings with attributes:
            oid (str), index (str), value (str), and type (str)
        :rtype: tuple[Result]

        :raises GenericError: If the exception type is `GenericErrorBase`.
        :raises ConnectionError: If the exception type is `ConnectionErrorBase`.
        :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`.
        :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`.
        :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`.
        :raises PacketError: If the exception type is `PacketErrorBase`.
        :raises ParseError: If the exception type is `ParseErrorBase`.
        :raises TimeoutError: If the exception type is `TimeoutErrorBase`.
        :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`.
        :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`.
        :raises Exception: If the exception type does not match any of the above, the original
            exception `e` is raised.

        Example:
            >>> from ezsnmp import Session
            >>> session = Session(hostname="localhost", community="public", version="2")
            >>> results = session.bulk_get(["1.3.6.1.2.1.1.1.0", "1.3.6.1.2.1.1.2.0"])
            >>> for item in results:
            ...     print("OID:", item.oid)
            ...     print("Index:", item.index)
            ...     print("Value:", item.value)
            ...     print("Type:", item.type)
            ...     print("---")
        """

        if oids is None:
            oids = []
        self.set_max_repeaters_to_num = self.__set_max_repeaters_to_num
        try:
            return self._bulk_get(oids)
        finally:
            self.set_max_repeaters_to_num = ""

    def _bulk_get(self, oids):
        return super().bulk_get(oids)

    def set(self, oids=None):
        """
        Performs an SNMP SET operation to set values for one or more OIDs.

        :param oids: A flat list of OID/type/value triples. Elements are ordered as
            ``[oid, type, value, oid, type, value, ...]`` where type is a single-character
            string indicating the SNMP data type
            (e.g. ``'i'`` for INTEGER, ``'s'`` for STRING, ``'o'`` for OBJECT IDENTIFIER,
            ``'u'`` for UNSIGNED, ``'t'`` for TIMETICKS, ``'a'`` for IPADDRESS,
            ``'x'`` for HEX STRING). For the full list see
            `snmpset(1) <https://www.net-snmp.org/docs/man/snmpset.html>`_.
            Defaults to ``None``, treated as an empty list.
        :type oids: list
        :return: A tuple of Result objects containing SNMP variable bindings with attributes:
            oid (str), index (str), value (str), and type (str)
        :rtype: tuple[Result]

        :raises GenericError: If the exception type is `GenericErrorBase`.
        :raises ConnectionError: If the exception type is `ConnectionErrorBase`.
        :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`.
        :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`.
        :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`.
        :raises PacketError: If the exception type is `PacketErrorBase`.
        :raises ParseError: If the exception type is `ParseErrorBase`.
        :raises TimeoutError: If the exception type is `TimeoutErrorBase`.
        :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`.
        :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`.
        :raises Exception: If the exception type does not match any of the above, the original
            exception `e` is raised.

        Example:
            >>> from ezsnmp import Session
            >>> session = Session(hostname="localhost", community="public", version="2")
            >>> results = session.set([
            ...     ".1.3.6.1.6.3.12.1.2.1.2.116.101.115.116", "o", ".1.3.6.1.6.1.1",
            ...     ".1.3.6.1.6.3.12.1.2.1.3.116.101.115.116", "s", "1234",
            ...     ".1.3.6.1.6.3.12.1.2.1.9.116.101.115.116", "i", "4"
            ... ])
            >>> for item in results:
            ...     print("OID:", item.oid)
            ...     print("Index:", item.index)
            ...     print("Value:", item.value)
            ...     print("Type:", item.type)
            ...     print("---")
        """

        if not oids:
            return ()
        return self._set(oids)

    def _set(self, oids):
        return super().set(oids)
