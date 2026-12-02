import warnings
from typing import Any, Dict, Optional, Union

from .sessionbase import SessionBase

_LEGACY_PARAM_SPECS = (
    ("hostname", "connection"),
    ("port_number", "connection"),
    ("version", "connection"),
    ("community", "connection"),
    ("auth_protocol", "v3"),
    ("auth_passphrase", "v3"),
    ("security_engine_id", "v3"),
    ("context_engine_id", "v3"),
    ("security_level", "v3"),
    ("context", "v3"),
    ("security_username", "v3"),
    ("privacy_protocol", "v3"),
    ("privacy_passphrase", "v3"),
    ("boots_time", "v3"),
    ("retries", "connection"),
    ("timeout", "connection"),
    ("load_mibs", "mib"),
    ("mib_directories", "mib"),
    ("print_enums_numerically", "mib"),
    ("print_full_oids", "mib"),
    ("print_oids_numerically", "mib"),
    ("print_timeticks_numerically", "mib"),
    ("print_hex_strings", "mib"),
    ("set_max_repeaters_to_num", "operation"),
)
_LEGACY_PARAM_GROUPS = dict(_LEGACY_PARAM_SPECS)


def _normalize_option_value(key: str, value: Any) -> str:
    """Convert a Python option value into the string representation expected by SessionBase."""
    if isinstance(value, bool):
        return "true" if value else "false"
    if key == "version" and value == 2:
        return "2c"
    return str(value)


def _normalize_option_map(options: Optional[Dict[str, Any]]) -> Dict[str, str]:
    """Normalize an optional dict of session options into ``dict[str, str]``."""
    if not options:
        return {}
    return {str(k): _normalize_option_value(str(k), v) for k, v in options.items()}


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

        with Session(
            connection_options={
                "hostname": "localhost",
                "community": "public",
                "version": 2,
            }
        ) as session:
            results = session.get(["sysDescr.0", "sysLocation.0"])
            for item in results:
                print(item.oid, item.value)
    """

    def __init__(
        self,
        connection_options: Optional[Dict[str, Any]] = None,
        v3_options: Optional[Dict[str, Any]] = None,
        mib_and_output_options: Optional[Dict[str, Any]] = None,
        operation_options: Optional[Dict[str, Any]] = None,
        *legacy_args: Any,
        **legacy_kwargs: Any,
    ):
        """Initialize the Session object with grouped NetSNMP session options.

        :param connection_options: Connection and transport options dictionary.
            Supported keys:

            - ``hostname`` (``str``): Hostname or IP address of the SNMP agent.
            - ``port_number`` (``Union[str, int]``): Port number of the SNMP agent.
            - ``version`` (``Union[str, int]``): SNMP version (``1`` / ``"1"``,
              ``2`` / ``"2"`` / ``"2c"`` where integer ``2`` is converted to
              ``"2c"``, or ``3`` / ``"3"``).
            - ``community`` (``str``): Community string for SNMPv1/v2c.
            - ``retries`` (``Union[str, int]``): Number of retries.
            - ``timeout`` (``Union[str, int]``): Timeout value in seconds.
        :type connection_options: Optional[Dict[str, Any]]
        :param v3_options: SNMPv3 authentication, privacy, and context options
            dictionary. Supported keys:

            - ``auth_protocol`` (``str``): Authentication protocol (e.g., ``"MD5"``, ``"SHA"``).
            - ``auth_passphrase`` (``str``): Authentication passphrase.
            - ``security_engine_id`` (``str``): Security engine ID.
            - ``context_engine_id`` (``str``): Context engine ID.
            - ``security_level`` (``str``): Security level (e.g., ``"noAuthNoPriv"``, ``"authNoPriv"``, ``"authPriv"``).
            - ``context`` (``str``): SNMPv3 context name.
            - ``security_username`` (``str``): Security username.
            - ``privacy_protocol`` (``str``): Privacy protocol (e.g., ``"DES"``, ``"AES"``).
            - ``privacy_passphrase`` (``str``): Privacy passphrase.
            - ``boots_time`` (``str``): Authoritative engine boots and time (``"BOOTS,TIME"``).
        :type v3_options: Optional[Dict[str, Any]]
        :param mib_and_output_options: MIB loading, input parsing, and output
            formatting options dictionary. Supported keys:

            - ``load_mibs`` (``str``): Comma-separated MIB modules to load.
            - ``mib_directories`` (``str``): Comma-separated MIB search directories.
            - ``print_enums_numerically`` (``bool``): Print enums numerically.
            - ``print_full_oids`` (``bool``): Print full OIDs.
            - ``print_oids_numerically`` (``bool``): Print OIDs numerically.
            - ``print_timeticks_numerically`` (``bool``): Print timeticks numerically.
            - ``print_hex_strings`` (``bool``): Print OCTET STRING values in hex.
            - ``print_oid_suffix_only`` (``bool``): Print only the last symbolic OID element (``-O s``).
            - ``print_oid_module_name`` (``bool``): Print module name plus last symbolic element (``-O S``).
            - ``print_oid_ucd_style`` (``bool``): Print OIDs in UCD-style (``-O u``).
            - ``print_ascii_strings`` (``bool``): Print strings as ASCII (``-O a``).
            - ``print_leading_zero_hex`` (``bool``): Print leading zeroes in hex strings (``-O 0``).
            - ``print_hex_text`` (``bool``): Print ASCII text alongside hex output (``-O T``).
            - ``dont_breakdown_oids`` (``bool``): Disable OID index breakdown (``-O b``).
            - ``escape_quotes_in_indexes`` (``bool``): Escape quotes in string indexes (``-O E``).
            - ``extended_index_format`` (``bool``): Print indexes in bracketed extended format (``-O X``).
            - ``dont_print_units`` (``bool``): Suppress MIB units in output (``-O U``).
            - ``output_precision`` (``str``): Net-SNMP precision fragment for float/double output (``-O p``), e.g. ``".2"`` (complete printf formats like ``"%.2f"`` are automatically normalized to ``".2"``).
            - ``regex_oid_matching`` (``bool``): Enable regex OID matching (``-I b``).
            - ``ignore_display_hints`` (``bool``): Ignore MIB DISPLAY-HINTs on input (``-I h``).
            - ``dont_check_range`` (``bool``): Disable range checks on input values (``-I r``).
            - ``random_access_oid`` (``bool``): Enable random-access OID lookup (``-I R``).
            - ``read_ucd_style_oid`` (``bool``): Read OIDs relative to UCD default prefix (``-I u``).
            - ``oid_suffix`` (``str``): Suffix to append to input OIDs (``-I s``).
            - ``oid_prefix`` (``str``): Prefix to prepend to input OIDs (``-I S``).
            - ``mib_allow_underline`` (``bool``): Allow underscores in MIB labels (``-P u``). Applied before initial MIB loading; changing ``-P`` flags on a later session reloads the cached MIB tree.
            - ``mib_comment_to_eol`` (``bool``): Treat ``--`` MIB comments as extending to EOL (``-P c``). Applied before initial MIB loading; changing ``-P`` flags on a later session reloads the cached MIB tree.
            - ``mib_replace_with_latest`` (``bool``): Replace duplicate MIB objects with latest definition (``-P R``). Applied before initial MIB loading; changing ``-P`` flags on a later session reloads the cached MIB tree.
        :type mib_and_output_options: Optional[Dict[str, Any]]
        :param operation_options: SNMP operation behavior options dictionary.
            Supported keys:

            - ``set_max_repeaters_to_num`` (``Union[str, int]``): Max repeaters for GETBULK PDUs (defaults to ``10``; applies to :meth:`bulk_get` and :meth:`bulk_walk`).
            - ``non_repeaters`` (``Union[str, int]``): Non-repeaters for GETBULK PDUs (``-C n``).
            - ``walk_dont_check_lexicographic`` (``bool``): Disable lexicographical OID checks during walks (``-C c``).
            - ``walk_include_requested`` (``bool``): Include requested OID in walk results (``-C i``).
            - ``walk_dont_get_requested`` (``bool``): Skip GET fallback when walk returns nothing (``-C I``).
            - ``walk_end_oid`` (``str``): OID at which to stop walking (``-C E``).
            - ``dont_fix_pdus`` (``bool``): Disable PDU error fixing on GET/GETNEXT (``-C f``).
        :type operation_options: Optional[Dict[str, Any]]
        :param legacy_args: Deprecated legacy flat positional arguments.
        :param legacy_kwargs: Deprecated legacy flat keyword arguments.

        .. deprecated::
            Passing individual flat positional or keyword parameters to
            ``Session.__init__()`` is deprecated and will be removed in a
            future release. Pass grouped dictionaries (``connection_options``,
            ``v3_options``, ``mib_and_output_options``, ``operation_options``)
            instead.
        """

        first_four = (
            connection_options,
            v3_options,
            mib_and_output_options,
            operation_options,
        )
        is_legacy_positional = bool(legacy_args) or any(
            arg is not None and not isinstance(arg, dict) for arg in first_four
        )

        if is_legacy_positional:
            if legacy_args:
                positional_legacy = first_four + legacy_args
            else:
                end = len(first_four)
                while end > 0 and first_four[end - 1] is None:
                    end -= 1
                positional_legacy = first_four[:end]

            if len(positional_legacy) > len(_LEGACY_PARAM_SPECS):
                raise TypeError(
                    f"Session.__init__() takes at most {len(_LEGACY_PARAM_SPECS)} positional "
                    f"arguments ({len(positional_legacy)} given)"
                )

            conn_opts: Dict[str, str] = {}
            v3_opts: Dict[str, str] = {}
            mib_opts: Dict[str, str] = {}
            op_opts: Dict[str, str] = {}
        else:
            positional_legacy = ()
            conn_opts = _normalize_option_map(connection_options)
            v3_opts = _normalize_option_map(v3_options)
            mib_opts = _normalize_option_map(mib_and_output_options)
            op_opts = _normalize_option_map(operation_options)

        group_targets = {
            "connection": conn_opts,
            "v3": v3_opts,
            "mib": mib_opts,
            "operation": op_opts,
        }

        used_legacy_params = False
        seen_legacy_names = set()

        for (param_name, group_name), val in zip(
            _LEGACY_PARAM_SPECS, positional_legacy
        ):
            used_legacy_params = True
            seen_legacy_names.add(param_name)
            group_targets[group_name][param_name] = _normalize_option_value(
                param_name, val
            )

        for key, val in legacy_kwargs.items():
            group_name = _LEGACY_PARAM_GROUPS.get(key)
            if group_name is None:
                raise TypeError(
                    f"Session.__init__() got an unexpected keyword argument '{key}'"
                )
            if key in seen_legacy_names:
                raise TypeError(
                    f"Session.__init__() got multiple values for argument '{key}'"
                )
            used_legacy_params = True
            seen_legacy_names.add(key)
            group_targets[group_name][key] = _normalize_option_value(key, val)

        if used_legacy_params:
            warnings.warn(
                "Passing individual flat parameters to Session.__init__() is deprecated and "
                "will be removed in a future release. Pass grouped dictionaries "
                "(connection_options, v3_options, mib_and_output_options, operation_options) "
                "instead.",
                DeprecationWarning,
                stacklevel=2,
            )

        # Note that underlying SessionBase object depends on all parameters to be strings.
        # This is the case, since at the end of the day we are building a command line string
        # to pass to the NetSNMP command line tool.
        max_repeaters = op_opts.pop("set_max_repeaters_to_num", "10")

        # Initialize the SWIG-wrapped C++ SessionBase via super().__init__().
        # This ensures that calling inherited methods like _get_context() directly
        # on the Session object works correctly (fixes GitHub issue #656).
        super().__init__(conn_opts, v3_opts, mib_opts, op_opts)

        # Track the closed state for __del__ and multiple closes
        self._closed = False
        self.__set_max_repeaters_to_num = max_repeaters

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

    @property
    def non_repeaters(self):
        """Get the number of non-repeaters for GETBULK PDUs.

        :type: str
        """
        return super()._get_non_repeaters()

    @non_repeaters.setter
    def non_repeaters(self, value: Union[str, int]):
        """Set the number of non-repeaters for GETBULK PDUs.

        Accepts either ``str`` or ``int`` and normalizes to ``str`` before
        delegating to ``SessionBase._set_non_repeaters``.

        :param value: The number of non-repeaters. Only applies to bulk_walk
            and bulk_get operations.
        :type value: Union[str, int]
        """
        super()._set_non_repeaters(str(value))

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
