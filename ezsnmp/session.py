from .sessionbase import SessionBase
from .exceptions import _handle_error, GenericError
from typing import Union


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

    def __init__(
        self,
        hostname: str = "localhost",
        port_number: Union[str, int] = "",
        version: Union[str, int] = "3",
        community: str = "public",
        auth_protocol: str = "",
        auth_passphrase: str = "",
        security_engine_id: str = "",
        context_engine_id: str = "",
        security_level: str = "",
        context: str = "",
        security_username: str = "",
        privacy_protocol: str = "",
        privacy_passphrase: str = "",
        boots_time: str = "",
        retries: Union[str, int] = "3",
        timeout: Union[str, int] = "1",
        load_mibs: str = "",
        mib_directories: str = "",
        print_enums_numerically: bool = False,
        print_full_oids: bool = False,
        print_oids_numerically: bool = False,
        print_timeticks_numerically: bool = False,
        print_hex_strings: bool = False,
        set_max_repeaters_to_num: Union[str, int] = "10",
    ):
        """Initialize the Session object with NetSNMP session parameters.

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

        """

        # Note that underlying SessionBase object depends on all parameters to be strings.
        # This is the case, since at the end of the day we are building a command line string
        # to pass to the NetSNMP command line tool.
        try:

            temp_version = ""
            if version == 2:
                temp_version = "2c"
            else:
                temp_version = str(version)

            # Initialize the SWIG-wrapped C++ SessionBase via super().__init__().
            # This ensures that calling inherited methods like _get_context() directly
            # on the Session object works correctly (fixes GitHub issue #656).
            super().__init__(
                hostname,
                str(port_number),
                temp_version,
                community,
                auth_protocol,
                auth_passphrase,
                security_engine_id,
                context_engine_id,
                security_level,
                context,
                security_username,
                privacy_protocol,
                privacy_passphrase,
                boots_time,
                str(retries),
                str(timeout),
                load_mibs,
                mib_directories,
                print_enums_numerically,
                print_full_oids,
                print_oids_numerically,
                print_timeticks_numerically,
                print_hex_strings,
                "",  # Set to empty string here. We will set it in the bulk methods.
            )

            # Track the closed state for __del__ and multiple closes
            self._closed = False
            self.__set_max_repeaters_to_num = str(set_max_repeaters_to_num)

        except Exception as e:
            _handle_error(e)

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
            try:
                self._close_session()
            except Exception as e:
                _handle_error(e)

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

        try:
            return super().walk(oid)
        except Exception as e:
            _handle_error(e)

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

        try:
            if oids is None:
                oids = []
            self.set_max_repeaters_to_num = self.__set_max_repeaters_to_num
            return self._bulk_walk(oids)
        except Exception as e:
            _handle_error(e)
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

        try:
            if oids is None:
                oids = []
            if not oids:
                return ()
            return super().get(oids)
        except Exception as e:
            _handle_error(e)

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

        try:
            if oids is None:
                oids = []
            if not oids:
                return ()
            return super().get_next(oids)
        except Exception as e:
            _handle_error(e)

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

        try:
            if oids is None:
                oids = []
            self.set_max_repeaters_to_num = self.__set_max_repeaters_to_num
            return self._bulk_get(oids)
        except Exception as e:
            _handle_error(e)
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

        try:
            if oids is None:
                oids = []
            if not oids:
                return ()
            return self._set(oids)
        except Exception as e:
            _handle_error(e)

    def _set(self, oids):
        return super().set(oids)
