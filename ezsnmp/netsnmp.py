from .netsnmpbase import (
    encode_keychange as netsnmp_encode_keychange,
    snmpbulkget as netsnmp_snmpbulkget,
    snmpbulkwalk as netsnmp_snmpbulkwalk,
    snmpdelta as netsnmp_snmpdelta,
    snmpdf as netsnmp_snmpdf,
    snmpget as netsnmp_snmpget,
    snmpgetnext as netsnmp_snmpgetnext,
    snmpnetstat as netsnmp_snmpnetstat,
    snmpping as netsnmp_snmpping,
    snmpps as netsnmp_snmpps,
    snmpset as netsnmp_snmpset,
    snmpstatus as netsnmp_snmpstatus,
    snmptable as netsnmp_snmptable,
    snmptranslate as netsnmp_snmptranslate,
    snmptrap as netsnmp_snmptrap,
    snmpusm as netsnmp_snmpusm,
    snmpvacm as netsnmp_snmpvacm,
    snmpwalk as netsnmp_snmpwalk,
)


def snmpget(netsnmp_args=[], init_app_name="ezsnmp_snmpget"):
    """
    Perform an SNMP GET operation using the provided arguments.

    This function uses the `netsnmp_snmpget` function to perform an SNMP GET
    operation and returns the result.

    :param netsnmp_args: The arguments required for the SNMP GET operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing the SNMP request
    :type init_app_name: str
    :return: A tuple of Result objects containing SNMP variable bindings. Each Result object has
            attributes: oid (str), index (str), value (str), and type (str)
    :rtype: tuple[Result]

    :raises ConnectionError: If the exception type is `ConnectionErrorBase`
    :raises GenericError: If the exception type is `GenericErrorBase`
    :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`
    :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`
    :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`
    :raises PacketError: If the exception type is `PacketErrorBase`
    :raises ParseError: If the exception type is `ParseErrorBase`
    :raises TimeoutError: If the exception type is `TimeoutErrorBase`
    :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`
    :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`
    :raises Exception: If the exception type does not match any of the above

    Example:
        >>> from ezsnmp.netsnmp import snmpget
        >>> NETSNMP_SESS_V2_ARGS = ["-v", "2c", "-c", "public", "localhost:11161"]
        >>> netsnmp_args = NETSNMP_SESS_V2_ARGS + [".iso.org.dod.internet.mgmt.mib-2.system.sysDescr.0"]
        >>> result = snmpget(netsnmp_args)
        >>> print("OID:", result[0].oid)
        >>> print("Index:", result[0].index)
        >>> print("Value:", result[0].value)
        >>> print("Type:", result[0].type)
    """
    return netsnmp_snmpget(netsnmp_args, init_app_name)


def snmpgetnext(netsnmp_args=[], init_app_name="ezsnmp_snmpgetnext"):
    """
    Perform an SNMP GETNEXT operation using the provided arguments.

    This function uses the `netsnmp_snmpgetnext` function to perform an SNMP GETNEXT
    operation and returns the result.

    :param netsnmp_args: The arguments required for the SNMP GETNEXT operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing the SNMP request
    :type init_app_name: str
    :return: A tuple of Result objects containing SNMP variable bindings. Each Result object has
            attributes: oid (str), index (str), value (str), and type (str)
    :rtype: tuple[Result]

    :raises ConnectionError: If the exception type is `ConnectionErrorBase`
    :raises GenericError: If the exception type is `GenericErrorBase`
    :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`
    :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`
    :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`
    :raises PacketError: If the exception type is `PacketErrorBase`
    :raises ParseError: If the exception type is `ParseErrorBase`
    :raises TimeoutError: If the exception type is `TimeoutErrorBase`
    :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`
    :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`
    :raises Exception: If the exception type does not match any of the above

    Example:
        >>> from ezsnmp.netsnmp import snmpgetnext
        >>> NETSNMP_SESS_V2_ARGS = ["-v", "2c", "-c", "public", "localhost:11161"]
        >>> netsnmp_args = NETSNMP_SESS_V2_ARGS + [".iso.org.dod.internet.mgmt.mib-2.system.sysDescr.0"]
        >>> result = snmpgetnext(netsnmp_args)
        >>> print("OID:", result[0].oid)
        >>> print("Index:", result[0].index)
        >>> print("Value:", result[0].value)
        >>> print("Type:", result[0].type)
    """
    return netsnmp_snmpgetnext(netsnmp_args, init_app_name)


def snmpwalk(netsnmp_args=[], init_app_name="ezsnmp_snmpwalk"):
    """
    Perform an SNMP WALK operation using the provided arguments.

    This function uses the `netsnmp_snmpwalk` function to perform an SNMP WALK
    operation and returns the result.

    :param netsnmp_args: The arguments required for the SNMP WALK operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing the SNMP request
    :type init_app_name: str
    :return: A tuple of Result objects containing SNMP variable bindings. Each Result object has
            attributes: oid (str), index (str), value (str), and type (str)
    :rtype: tuple[Result]

    :raises ConnectionError: If the exception type is `ConnectionErrorBase`
    :raises GenericError: If the exception type is `GenericErrorBase`
    :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`
    :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`
    :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`
    :raises PacketError: If the exception type is `PacketErrorBase`
    :raises ParseError: If the exception type is `ParseErrorBase`
    :raises TimeoutError: If the exception type is `TimeoutErrorBase`
    :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`
    :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`
    :raises Exception: If the exception type does not match any of the above

    Example:
        >>> from ezsnmp.netsnmp import snmpwalk
        >>> NETSNMP_SESS_V2_ARGS = ["-v", "2c", "-c", "public", "localhost:11161"]
        >>> netsnmp_args = NETSNMP_SESS_V2_ARGS + [".iso.org.dod.internet.mgmt.mib-2.system.sysDescr"]
        >>> result = snmpwalk(netsnmp_args)
        >>> print("OID:", result[0].oid)
        >>> print("Index:", result[0].index)
        >>> print("Value:", result[0].value)
        >>> print("Type:", result[0].type)
    """
    return netsnmp_snmpwalk(netsnmp_args, init_app_name)


def snmpbulkget(netsnmp_args=[], init_app_name="ezsnmp_snmpbulkget"):
    """
    Perform an SNMP BULKGET operation using the provided arguments.

    This function uses the `netsnmp_snmpbulkget` function to perform an SNMP BULKGET
    operation and returns the result.

    :param netsnmp_args: The arguments required for the SNMP BULKGET operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing the SNMP request
    :type init_app_name: str
    :return: A tuple of Result objects containing SNMP variable bindings. Each Result object has
            attributes: oid (str), index (str), value (str), and type (str)
    :rtype: tuple[Result]

    :raises ConnectionError: If the exception type is `ConnectionErrorBase`
    :raises GenericError: If the exception type is `GenericErrorBase`
    :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`
    :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`
    :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`
    :raises PacketError: If the exception type is `PacketErrorBase`
    :raises ParseError: If the exception type is `ParseErrorBase`
    :raises TimeoutError: If the exception type is `TimeoutErrorBase`
    :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`
    :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`
    :raises Exception: If the exception type does not match any of the above

    Example:
        >>> from ezsnmp.netsnmp import snmpbulkget
        >>> NETSNMP_SESS_V2_ARGS = ["-v", "2c", "-c", "public", "localhost:11161"]
        >>> netsnmp_args = NETSNMP_SESS_V2_ARGS + [".iso.org.dod.internet.mgmt.mib-2.system.sysDescr.0"]
        >>> result = snmpbulkget(netsnmp_args)
        >>> print("OID:", result[0].oid)
        >>> print("Index:", result[0].index)
        >>> print("Value:", result[0].value)
        >>> print("Type:", result[0].type)
    """
    return netsnmp_snmpbulkget(netsnmp_args, init_app_name)


def snmpbulkwalk(netsnmp_args=[], init_app_name="ezsnmp_snmpbulkwalk"):
    """
    Perform an SNMP BULKWALK operation using the provided arguments.

    This function uses the `netsnmp_snmpbulkwalk` function to perform an SNMP BULKWALK
    operation and returns the result.

    :param netsnmp_args: The arguments required for the SNMP BULKWALK operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing the SNMP request
    :type init_app_name: str
    :return: A tuple of Result objects containing SNMP variable bindings. Each Result object has
            attributes: oid (str), index (str), value (str), and type (str)
    :rtype: tuple[Result]

    :raises ConnectionError: If the exception type is `ConnectionErrorBase`
    :raises GenericError: If the exception type is `GenericErrorBase`
    :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`
    :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`
    :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`
    :raises PacketError: If the exception type is `PacketErrorBase`
    :raises ParseError: If the exception type is `ParseErrorBase`
    :raises TimeoutError: If the exception type is `TimeoutErrorBase`
    :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`
    :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`
    :raises Exception: If the exception type does not match any of the above

    Example:
        >>> from ezsnmp.netsnmp import snmpbulkwalk
        >>> NETSNMP_SESS_V2_ARGS = ["-v", "2c", "-c", "public", "localhost:11161"]
        >>> netsnmp_args = NETSNMP_SESS_V2_ARGS + [".iso.org.dod.internet.mgmt.mib-2.system.sysDescr"]
        >>> result = snmpbulkwalk(netsnmp_args)
        >>> print("OID:", result[0].oid)
        >>> print("Index:", result[0].index)
        >>> print("Value:", result[0].value)
        >>> print("Type:", result[0].type)
    """
    return netsnmp_snmpbulkwalk(netsnmp_args, init_app_name)


def snmpset(netsnmp_args=[], init_app_name="ezsnmp_snmpset"):
    """
    Perform an SNMP SET operation using the provided arguments.

    This function uses the `netsnmp_snmpset` function to perform an SNMP SET
    operation and returns the result.

    :param netsnmp_args: The arguments required for the SNMP SET operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing the SNMP request
    :type init_app_name: str
    :return: A tuple of Result objects containing SNMP variable bindings. Each Result object has
            attributes: oid (str), index (str), value (str), and type (str)
    :rtype: tuple[Result]

    :raises ConnectionError: If the exception type is `ConnectionErrorBase`
    :raises GenericError: If the exception type is `GenericErrorBase`
    :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`
    :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`
    :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`
    :raises PacketError: If the exception type is `PacketErrorBase`
    :raises ParseError: If the exception type is `ParseErrorBase`
    :raises TimeoutError: If the exception type is `TimeoutErrorBase`
    :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`
    :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`
    :raises Exception: If the exception type does not match any of the above

    Example:
        >>> from ezsnmp.netsnmp import snmpset
        >>> NETSNMP_SESS_V2_ARGS = ["-v", "2c", "-c", "public", "localhost:11161"]
        >>> netsnmp_args = NETSNMP_SESS_V2_ARGS + [".iso.org.dod.internet.mgmt.mib-2.system.sysContact.0", "s", "admin@example.com"]
        >>> result = snmpset(netsnmp_args)
        >>> print("OID:", result[0].oid)
        >>> print("Index:", result[0].index)
        >>> print("Value:", result[0].value)
        >>> print("Type:", result[0].type)
    """
    return netsnmp_snmpset(netsnmp_args, init_app_name)


def snmptrap(netsnmp_args=[], init_app_name="ezsnmp_snmptrap"):
    """
    Perform an SNMP TRAP operation using the provided arguments.

    This function uses the `netsnmp_snmptrap` function to send an SNMP TRAP
    and returns 0 on success. Unlike other SNMP operations, traps do not
    receive a response from the agent (fire-and-forget).

    :param netsnmp_args: The arguments required for the SNMP TRAP operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing the SNMP request
    :type init_app_name: str
    :return: 0 on success
    :rtype: int

    :raises ConnectionError: If the exception type is `ConnectionErrorBase`
    :raises GenericError: If the exception type is `GenericErrorBase`
    :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`
    :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`
    :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`
    :raises PacketError: If the exception type is `PacketErrorBase`
    :raises ParseError: If the exception type is `ParseErrorBase`
    :raises TimeoutError: If the exception type is `TimeoutErrorBase`
    :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`
    :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`
    :raises Exception: If the exception type does not match any of the above

    Example:
        >>> from ezsnmp.netsnmp import snmptrap
        >>> # Send a SNMPv2c coldStart trap; uptime defaults to current if empty string
        >>> netsnmp_args = ["-v", "2c", "-c", "public", "localhost:11162",
        ...                 "", ".1.3.6.1.6.3.1.1.5.1"]
        >>> result = snmptrap(netsnmp_args)
        >>> print("Return code:", result)  # 0 on success
    """
    return netsnmp_snmptrap(netsnmp_args, init_app_name)


def snmpdf(netsnmp_args=[], init_app_name="ezsnmp_snmpdf"):
    """
    Display disk space usage on a network entity via SNMP.

    This function uses the `netsnmp_snmpdf` function to query disk space usage
    from HOST-RESOURCES-MIB::hrStorageTable or UCD-SNMP-MIB::dskTable (with ``-Cu``)
    and returns a tuple of formatted table lines.

    :param netsnmp_args: The arguments required for the snmpdf operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing the SNMP request
    :type init_app_name: str
    :return: A tuple of formatted disk usage table lines
    :rtype: tuple[str, ...]

    :raises ConnectionError: If the exception type is `ConnectionErrorBase`
    :raises GenericError: If the exception type is `GenericErrorBase`
    :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`
    :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`
    :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`
    :raises PacketError: If the exception type is `PacketErrorBase`
    :raises ParseError: If the exception type is `ParseErrorBase`
    :raises TimeoutError: If the exception type is `TimeoutErrorBase`
    :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`
    :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`
    :raises Exception: If the exception type does not match any of the above

    Example:
        >>> from ezsnmp.netsnmp import snmpdf
        >>> snmpdf(["-v", "2c", "-c", "public", "localhost:11161"])
        ('Description              Size (kB)            Used       Available Used%', ...)
    """
    return netsnmp_snmpdf(netsnmp_args, init_app_name)


def snmpstatus(netsnmp_args=[], init_app_name="ezsnmp_snmpstatus"):
    """
    Retrieve status information from an SNMP network entity using the provided
    arguments.

    This function uses the `netsnmp_snmpstatus` function to query system
    description, uptime, IP packet statistics, and interface status/packet
    counters.

    :param netsnmp_args: The arguments required for the snmpstatus operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing the request
    :type init_app_name: str
    :return: A tuple of formatted status summary lines
    :rtype: tuple[str]

    :raises ConnectionError: If the exception type is `ConnectionErrorBase`
    :raises GenericError: If the exception type is `GenericErrorBase`
    :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`
    :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`
    :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`
    :raises PacketError: If the exception type is `PacketErrorBase`
    :raises ParseError: If the exception type is `ParseErrorBase`
    :raises TimeoutError: If the exception type is `TimeoutErrorBase`
    :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`
    :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`
    :raises Exception: If the exception type does not match any of the above

    Example:
        >>> from ezsnmp.netsnmp import snmpstatus
        >>> snmpstatus(["-v", "2c", "-c", "public", "localhost:11161"])
    """
    return netsnmp_snmpstatus(netsnmp_args, init_app_name)


def snmptable(netsnmp_args=[], init_app_name="ezsnmp_snmptable"):
    """
    Query and format an SNMP table using the provided arguments.

    This function uses the `netsnmp_snmptable` function to walk an SNMP table
    using GETBULK or GETNEXT requests and return the formatted table output.

    :param netsnmp_args: The arguments required for the snmptable operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing the request
    :type init_app_name: str
    :return: A tuple of formatted SNMP table output strings
    :rtype: tuple[str]

    :raises ConnectionError: If the exception type is `ConnectionErrorBase`
    :raises GenericError: If the exception type is `GenericErrorBase`
    :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`
    :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`
    :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`
    :raises PacketError: If the exception type is `PacketErrorBase`
    :raises ParseError: If the exception type is `ParseErrorBase`
    :raises TimeoutError: If the exception type is `TimeoutErrorBase`
    :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`
    :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`
    :raises Exception: If the exception type does not match any of the above

    Example:
        >>> from ezsnmp.netsnmp import snmptable
        >>> snmptable(["-v", "2c", "-c", "public", "localhost:11161", "IF-MIB::ifTable"])
    """
    return netsnmp_snmptable(netsnmp_args, init_app_name)


def snmptranslate(netsnmp_args=[], init_app_name="ezsnmp_snmptranslate"):
    """
    Translate SNMP OIDs and query MIB definitions using the provided arguments.

    This function uses the `netsnmp_snmptranslate` function to translate OIDs,
    format output (-O, -I, -P), or query MIB descriptions and trees (-T).

    :param netsnmp_args: The arguments required for the snmptranslate operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing the request
    :type init_app_name: str
    :return: A tuple of translated OID strings or MIB report strings
    :rtype: tuple[str]

    :raises ConnectionError: If the exception type is `ConnectionErrorBase`
    :raises GenericError: If the exception type is `GenericErrorBase`
    :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`
    :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`
    :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`
    :raises PacketError: If the exception type is `PacketErrorBase`
    :raises ParseError: If the exception type is `ParseErrorBase`
    :raises TimeoutError: If the exception type is `TimeoutErrorBase`
    :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`
    :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`
    :raises Exception: If the exception type does not match any of the above

    Example:
        >>> from ezsnmp.netsnmp import snmptranslate
        >>> snmptranslate(["-On", "SNMPv2-MIB::sysDescr.0"])
        ('.1.3.6.1.2.1.1.1.0',)
    """
    return netsnmp_snmptranslate(netsnmp_args, init_app_name)


def snmpusm(netsnmp_args=[], init_app_name="ezsnmp_snmpusm"):
    """
    Perform an SNMPv3 USM user management operation using the provided arguments.

    This function uses the `netsnmp_snmpusm` function to create, delete,
    activate, deactivate, clone, or change keys/passphrases for SNMPv3 USM
    users.

    :param netsnmp_args: The arguments required for the snmpusm operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing the request
    :type init_app_name: str
    :return: A tuple of status/output strings from the USM operation
    :rtype: tuple[str]

    :raises ConnectionError: If the exception type is `ConnectionErrorBase`
    :raises GenericError: If the exception type is `GenericErrorBase`
    :raises NoSuchInstanceError: If the exception type is `NoSuchInstanceErrorBase`
    :raises NoSuchNameError: If the exception type is `NoSuchNameErrorBase`
    :raises NoSuchObjectError: If the exception type is `NoSuchObjectErrorBase`
    :raises PacketError: If the exception type is `PacketErrorBase`
    :raises ParseError: If the exception type is `ParseErrorBase`
    :raises TimeoutError: If the exception type is `TimeoutErrorBase`
    :raises UndeterminedTypeError: If the exception type is `UndeterminedTypeErrorBase`
    :raises UnknownObjectIDError: If the exception type is `UnknownObjectIDErrorBase`
    :raises Exception: If the exception type does not match any of the above

    Example:
        >>> from ezsnmp.netsnmp import snmpusm
        >>> snmpusm(["-v3", "-u", "admin", "-l", "authPriv", "-a", "SHA",
        ...          "-A", "authpass1", "-x", "AES", "-X", "privpass1",
        ...          "localhost", "create", "newuser", "admin"])
        ('User successfully created.',)
    """
    return netsnmp_snmpusm(netsnmp_args, init_app_name)


def encode_keychange(netsnmp_args=[], init_app_name="ezsnmp_encode_keychange"):
    """
    Generate an RFC 3414 USM KeyChange hex string from old and new passphrases.

    Wraps the Net-SNMP ``encode_keychange`` utility using ``-t <hash>``,
    ``-O <old_passphrase>``, ``-N <new_passphrase>``, ``-E [0x]<engineID>``,
    and optional ``-v`` verbose output.

    :param netsnmp_args: The arguments required for the encode_keychange operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing Net-SNMP
    :type init_app_name: str
    :return: A tuple containing the generated KeyChange hex string (and verbose info if ``-v``)
    :rtype: tuple[str]

    :raises GenericError: If SCAPI key generation fails
    :raises ParseError: If CLI options, hash transform, engineID, or passphrases are invalid

    Example:
        >>> from ezsnmp.netsnmp import encode_keychange
        >>> encode_keychange(["-t", "sha1", "-E", "0x80001f8880",
        ...                   "-O", "old_passphrase", "-N", "new_passphrase"])
        ('...',)
    """
    return netsnmp_encode_keychange(netsnmp_args, init_app_name)


def snmpvacm(netsnmp_args=[], init_app_name="ezsnmp_snmpvacm"):
    """
    Perform an SNMPv3 VACM access control management operation.

    Wraps the Net-SNMP ``snmpvacm`` utility supporting ``createSec2Group``,
    ``deleteSec2Group``, ``createAccess``, ``deleteAccess``, ``createView``,
    ``deleteView``, ``createAuth``, and ``deleteAuth`` commands (plus ``-Ce``
    for excluded view subtrees).

    :param netsnmp_args: The arguments required for the snmpvacm operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing the request
    :type init_app_name: str
    :return: A tuple of status/output strings from the VACM operation
    :rtype: tuple[str]

    :raises ConnectionError: If the exception type is ``ConnectionErrorBase``
    :raises GenericError: If the exception type is ``GenericErrorBase``
    :raises PacketError: If the exception type is ``PacketErrorBase``
    :raises ParseError: If the exception type is ``ParseErrorBase``
    :raises TimeoutError: If the exception type is ``TimeoutErrorBase``
    :raises UnknownObjectIDError: If a view subtree OID cannot be parsed

    Example:
        >>> from ezsnmp.netsnmp import snmpvacm
        >>> snmpvacm(["-v3", "-u", "admin", "-l", "authPriv", "-a", "SHA",
        ...           "-A", "authpass1", "-x", "AES", "-X", "privpass1",
        ...           "localhost:11161", "createView", "myview", ".1.3.6.1"])
        ('View successfully created.',)
    """
    return netsnmp_snmpvacm(netsnmp_args, init_app_name)


def snmpping(netsnmp_args=[], init_app_name="ezsnmp_snmpping"):
    """
    Instruct a remote SNMP agent to execute a DISMAN-PING-MIB ping test.

    Wraps the Net-SNMP ``snmpping`` utility supporting ``-Cc<pings>`` (1-15)
    and ``-Cs<size>`` (0-65507) against agents implementing ``DISMAN-PING-MIB``.

    :param netsnmp_args: The arguments required for the snmpping operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing the request
    :type init_app_name: str
    :return: A tuple of ping header and summary statistics lines
    :rtype: tuple[str]

    :raises ConnectionError: If the exception type is ``ConnectionErrorBase``
    :raises GenericError: If the exception type is ``GenericErrorBase``
    :raises PacketError: If the exception type is ``PacketErrorBase``
    :raises ParseError: If the exception type is ``ParseErrorBase``
    :raises TimeoutError: If the exception type is ``TimeoutErrorBase``
    :raises UnknownObjectIDError: If DISMAN-PING-MIB OIDs cannot be resolved

    Example:
        >>> from ezsnmp.netsnmp import snmpping
        >>> snmpping(["-v2c", "-c", "public", "-Cc3", "localhost:11161", "127.0.0.1"])
        ('PING ...', '--- ... ping statistics ---', ...)
    """
    return netsnmp_snmpping(netsnmp_args, init_app_name)


def snmpps(netsnmp_args=[], init_app_name="ezsnmp_snmpps"):
    """
    Display the process table on a network entity via HOST-RESOURCES-MIB.

    Wraps the Net-SNMP ``snmpps`` utility supporting ``-Cp`` (show path),
    ``-Ca`` (show parameters), ``-Ct`` (sort by CPU), ``-Cm`` (sort by memory),
    and ``-Cn`` (sort by PID).

    :param netsnmp_args: The arguments required for the snmpps operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing the request
    :type init_app_name: str
    :return: A tuple of formatted table lines (header followed by process rows)
    :rtype: tuple[str]

    :raises ConnectionError: If the exception type is ``ConnectionErrorBase``
    :raises GenericError: If the exception type is ``GenericErrorBase``
    :raises PacketError: If the exception type is ``PacketErrorBase``
    :raises ParseError: If the exception type is ``ParseErrorBase``
    :raises TimeoutError: If the exception type is ``TimeoutErrorBase``
    :raises UnknownObjectIDError: If HOST-RESOURCES-MIB OIDs cannot be resolved

    Example:
        >>> from ezsnmp.netsnmp import snmpps
        >>> snmpps(["-v2c", "-c", "public", "-Cm", "localhost:11161"])
        ('  Index Type Status     Memory         CPU Command   ', ...)
    """
    return netsnmp_snmpps(netsnmp_args, init_app_name)


def snmpdelta(netsnmp_args=[], init_app_name="ezsnmp_snmpdelta"):
    """
    Monitor bounded deltas/rates of integer or counter SNMP variables.

    Wraps the Net-SNMP ``snmpdelta`` utility with bounded sample collection
    (``-Cc <count>``, default ``1``) so library calls always terminate cleanly.
    Supports ``-Cp <period>``, ``-Cv <vars/pkt>``, ``-Ct``, ``-Cs``, ``-Ck``,
    ``-Cm``, ``-CS``, ``-CT``, ``-CL <label>``, ``-CF <file>``, and ``-Cf``.

    :param netsnmp_args: The arguments required for the snmpdelta operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing the request
    :type init_app_name: str
    :return: A tuple of formatted delta output lines
    :rtype: tuple[str]

    :raises ConnectionError: If the exception type is ``ConnectionErrorBase``
    :raises GenericError: If the exception type is ``GenericErrorBase``
    :raises PacketError: If the exception type is ``PacketErrorBase``
    :raises ParseError: If the exception type is ``ParseErrorBase``
    :raises TimeoutError: If the exception type is ``TimeoutErrorBase``
    :raises UnknownObjectIDError: If any requested OID cannot be resolved

    Example:
        >>> from ezsnmp.netsnmp import snmpdelta
        >>> snmpdelta(["-v2c", "-c", "public", "-Cp", "1", "-Cc", "1",
        ...            "localhost:11161", "sysUpTime.0"])
        ('sysUpTime.0 /1 sec: ...',)
    """
    return netsnmp_snmpdelta(netsnmp_args, init_app_name)


def snmpnetstat(netsnmp_args=[], init_app_name="ezsnmp_snmpnetstat"):
    """
    Display network status information from a remote host via SNMP.

    Wraps the Net-SNMP ``snmpnetstat`` utility, supporting active TCP/UDP
    connections (default, ``-Ca`` for listening sockets), interface statistics
    (``-Ci``, ``-CI <iface>``, ``-Cb``, ``-Co``, ``-Cd``), routing tables
    (``-Cr``), protocol statistics (``-Cs``), protocol filtering
    (``-Cp <proto>``), numeric display (``-Cn``), and GETBULK max-repeaters
    (``-CR <num>``).

    :param netsnmp_args: The arguments required for the snmpnetstat operation
    :type netsnmp_args: list
    :param init_app_name: The name of the application initializing the request
    :type init_app_name: str
    :return: A tuple of formatted network status output lines
    :rtype: tuple[str]

    :raises ConnectionError: If the exception type is ``ConnectionErrorBase``
    :raises GenericError: If the exception type is ``GenericErrorBase``
    :raises PacketError: If the exception type is ``PacketErrorBase``
    :raises ParseError: If the exception type is ``ParseErrorBase``
    :raises TimeoutError: If the exception type is ``TimeoutErrorBase``

    Example:
        >>> from ezsnmp.netsnmp import snmpnetstat
        >>> snmpnetstat(["-v2c", "-c", "public", "-Ci", "localhost:11161"])
        ('Name                Mtu        Ipkts    Ierrs        Opkts    Oerrs', ...)
    """
    return netsnmp_snmpnetstat(netsnmp_args, init_app_name)
