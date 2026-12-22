import platform
import pytest

from ezsnmp.session import Session
from ezsnmp.exceptions import ConnectionError, ParseError, TimeoutError, PacketError
import faulthandler

faulthandler.enable()


@pytest.mark.parametrize("version", ["1", "2c", "3", 1, 2, 3])
def test_session_print_enums_numerically(version):

    if version == "3" or version == 3:
        session = Session(
            version=version,
            hostname="localhost",
            port_number="11161",
            auth_protocol="SHA",
            security_level="authPriv",
            security_username="secondary_sha_aes",
            privacy_protocol="AES",
            privacy_passphrase="priv_second",
            auth_passphrase="auth_second",
            print_enums_numerically=True,
            print_full_oids=False,
            print_oids_numerically=False,
        )

        # Verify only enum option was set
        args = session.args

        assert args == (
            "-A",
            "auth_second",
            "-a",
            "SHA",
            "-X",
            "priv_second",
            "-x",
            "AES",
            "-r",
            "3",
            "-l",
            "authPriv",
            "-u",
            "secondary_sha_aes",
            "-t",
            "1",
            "-v",
            "3",
            "-O",
            "e",
            "localhost:11161",
        )

    else:
        session = Session(
            hostname="localhost:11161",
            version=version,
            print_enums_numerically=True,
            print_full_oids=False,
            print_oids_numerically=False,
        )

        # Verify only enum option was set
        args = session.args

        assert args == (
            "-c",
            "public",
            "-r",
            "3",
            "-t",
            "1",
            "-v",
            "2c" if version == 2 else f"{version}",
            "-O",
            "e",
            "localhost:11161",
        )

    # Verify session can do snmpget
    res = session.get(["ifAdminStatus.1"])
    assert len(res) == 1
    assert res[0].oid == "IF-MIB::ifAdminStatus"
    assert res[0].value == "1"
    assert res[0].type == "INTEGER"
    assert res[0].index == "1"

    # With print_enums_numerically=False
    # IF-MIB::ifAdminStatus
    # up(1)
    # INTEGER
    # 1

    del session


@pytest.mark.parametrize("version", ["1", "2c", "3", 1, 2, 3])
def test_session_print_full_oids(version):

    if version == "3" or version == 3:
        session = Session(
            version=version,
            hostname="localhost",
            port_number="11161",
            auth_protocol="SHA",
            security_level="authPriv",
            security_username="secondary_sha_aes",
            privacy_protocol="AES",
            privacy_passphrase="priv_second",
            auth_passphrase="auth_second",
            print_enums_numerically=False,
            print_full_oids=True,
            print_oids_numerically=False,
        )

        # Verify only enum option was set
        args = session.args

        assert args == (
            "-A",
            "auth_second",
            "-a",
            "SHA",
            "-X",
            "priv_second",
            "-x",
            "AES",
            "-r",
            "3",
            "-l",
            "authPriv",
            "-u",
            "secondary_sha_aes",
            "-t",
            "1",
            "-v",
            "3",
            "-O",
            "f",
            "localhost:11161",
        )

    else:
        session = Session(
            hostname="localhost:11161",
            version=version,
            print_enums_numerically=False,
            print_full_oids=True,
            print_oids_numerically=False,
        )

        # Verify only enum option was set
        args = session.args

        assert args == (
            "-c",
            "public",
            "-r",
            "3",
            "-t",
            "1",
            "-v",
            "2c" if version == 2 else f"{version}",
            "-O",
            "f",
            "localhost:11161",
        )

    # Verify session can do snmpget
    res = session.get(["ifAdminStatus.1"])
    assert len(res) == 1
    assert (
        res[0].oid
        == ".iso.org.dod.internet.mgmt.mib-2.interfaces.ifTable.ifEntry.ifAdminStatus"
    )
    assert res[0].value == "up(1)"
    assert res[0].type == "INTEGER"
    assert res[0].index == "1"

    # With print_enums_numerically=False
    # IF-MIB::ifAdminStatus
    # up(1)
    # INTEGER
    # 1

    del session


@pytest.mark.parametrize("version", ["1", "2c", "3", 1, 2, 3])
def test_session_print_oids_numerically(version):

    if version == "3" or version == 3:
        session = Session(
            version=version,
            hostname="localhost",
            port_number="11161",
            auth_protocol="SHA",
            security_level="authPriv",
            security_username="secondary_sha_aes",
            privacy_protocol="AES",
            privacy_passphrase="priv_second",
            auth_passphrase="auth_second",
            print_enums_numerically=False,
            print_full_oids=False,
            print_oids_numerically=True,
        )

        # Verify only enum option was set
        args = session.args

        assert args == (
            "-A",
            "auth_second",
            "-a",
            "SHA",
            "-X",
            "priv_second",
            "-x",
            "AES",
            "-r",
            "3",
            "-l",
            "authPriv",
            "-u",
            "secondary_sha_aes",
            "-t",
            "1",
            "-v",
            "3",
            "-O",
            "n",
            "localhost:11161",
        )

    else:
        session = Session(
            hostname="localhost:11161",
            version=version,
            print_enums_numerically=False,
            print_full_oids=False,
            print_oids_numerically=True,
        )

        # Verify only enum option was set
        args = session.args

        assert args == (
            "-c",
            "public",
            "-r",
            "3",
            "-t",
            "1",
            "-v",
            "2c" if version == 2 else f"{version}",
            "-O",
            "n",
            "localhost:11161",
        )

    # Verify session can do snmpget
    res = session.get(["ifAdminStatus.1"])
    assert len(res) == 1
    assert res[0].oid == ".1.3.6.1.2.1.2.2.1.7"
    assert res[0].value == "up(1)"
    assert res[0].type == "INTEGER"
    assert res[0].index == "1"

    # With print_enums_numerically=False
    # IF-MIB::ifAdminStatus
    # up(1)
    # INTEGER
    # 1

    del session


@pytest.mark.parametrize("version", ["1", "2c", "3", 1, 2, 3])
def test_session_print_options_all_set(version):

    if version == "3" or version == 3:
        session = Session(
            version=version,
            hostname="localhost",
            port_number="11161",
            auth_protocol="SHA",
            security_level="authPriv",
            security_username="secondary_sha_aes",
            privacy_protocol="AES",
            privacy_passphrase="priv_second",
            auth_passphrase="auth_second",
            print_enums_numerically=True,
            print_full_oids=True,
            print_oids_numerically=True,
        )

        # Verify only enum option was set
        args = session.args

        assert args == (
            "-A",
            "auth_second",
            "-a",
            "SHA",
            "-X",
            "priv_second",
            "-x",
            "AES",
            "-r",
            "3",
            "-l",
            "authPriv",
            "-u",
            "secondary_sha_aes",
            "-t",
            "1",
            "-v",
            "3",
            "-O",
            "e",
            "-O",
            "f",
            "-O",
            "n",
            "localhost:11161",
        )

    else:
        session = Session(
            hostname="localhost:11161",
            version=version,
            print_enums_numerically=True,
            print_full_oids=True,
            print_oids_numerically=True,
        )

        # Verify only enum option was set
        args = session.args

        assert args == (
            "-c",
            "public",
            "-r",
            "3",
            "-t",
            "1",
            "-v",
            "2c" if version == 2 else f"{version}",
            "-O",
            "e",
            "-O",
            "f",
            "-O",
            "n",
            "localhost:11161",
        )

    # Verify session can do snmpget
    res = session.get(["ifAdminStatus.1"])
    assert len(res) == 1
    assert res[0].oid == ".1.3.6.1.2.1.2.2.1.7"
    assert res[0].value == "1"
    assert res[0].type == "INTEGER"
    assert res[0].index == "1"

    # With print_enums_numerically=False
    # IF-MIB::ifAdminStatus
    # up(1)
    # INTEGER
    # 1

    del session


@pytest.mark.parametrize("version", ["1", "2c", "3", 1, 2, 3])
def test_session_print_options_two_set_true_true_false(version):

    if version == "3" or version == 3:
        session = Session(
            version=version,
            hostname="localhost",
            port_number="11161",
            auth_protocol="SHA",
            security_level="authPriv",
            security_username="secondary_sha_aes",
            privacy_protocol="AES",
            privacy_passphrase="priv_second",
            auth_passphrase="auth_second",
            print_enums_numerically=True,
            print_full_oids=True,
            print_oids_numerically=False,
        )

        # Verify only enum option was set
        args = session.args
        assert args == (
            "-A",
            "auth_second",
            "-a",
            "SHA",
            "-X",
            "priv_second",
            "-x",
            "AES",
            "-r",
            "3",
            "-l",
            "authPriv",
            "-u",
            "secondary_sha_aes",
            "-t",
            "1",
            "-v",
            "3",
            "-O",
            "e",
            "-O",
            "f",
            "localhost:11161",
        )

    else:
        session = Session(
            hostname="localhost:11161",
            version=version,
            print_enums_numerically=True,
            print_full_oids=True,
            print_oids_numerically=False,
        )

        # Verify only enum option was set
        args = session.args
        assert args == (
            "-c",
            "public",
            "-r",
            "3",
            "-t",
            "1",
            "-v",
            "2c" if version == 2 else f"{version}",
            "-O",
            "e",
            "-O",
            "f",
            "localhost:11161",
        )

    # Verify session can do snmpget
    res = session.get(["ifAdminStatus.1"])
    assert len(res) == 1
    assert (
        res[0].oid
        == ".iso.org.dod.internet.mgmt.mib-2.interfaces.ifTable.ifEntry.ifAdminStatus"
    )
    assert res[0].value == "1"
    assert res[0].type == "INTEGER"
    assert res[0].index == "1"

    # With print_enums_numerically=False
    # IF-MIB::ifAdminStatus
    # up(1)
    # INTEGER
    # 1

    del session


@pytest.mark.parametrize("version", ["1", "2c", "3", 1, 2, 3])
def test_session_print_options_two_set_false_true_true(version):

    if version == "3" or version == 3:
        session = Session(
            version=version,
            hostname="localhost",
            port_number="11161",
            auth_protocol="SHA",
            security_level="authPriv",
            security_username="secondary_sha_aes",
            privacy_protocol="AES",
            privacy_passphrase="priv_second",
            auth_passphrase="auth_second",
            print_enums_numerically=False,
            print_full_oids=True,
            print_oids_numerically=True,
        )

        # Verify only enum option was set
        args = session.args
        assert args == (
            "-A",
            "auth_second",
            "-a",
            "SHA",
            "-X",
            "priv_second",
            "-x",
            "AES",
            "-r",
            "3",
            "-l",
            "authPriv",
            "-u",
            "secondary_sha_aes",
            "-t",
            "1",
            "-v",
            "3",
            "-O",
            "f",
            "-O",
            "n",
            "localhost:11161",
        )

    else:
        session = Session(
            hostname="localhost:11161",
            version=version,
            print_enums_numerically=False,
            print_full_oids=True,
            print_oids_numerically=True,
        )

        # Verify only enum option was set
        args = session.args
        assert args == (
            "-c",
            "public",
            "-r",
            "3",
            "-t",
            "1",
            "-v",
            "2c" if version == 2 else f"{version}",
            "-O",
            "f",
            "-O",
            "n",
            "localhost:11161",
        )

    # Verify session can do snmpget
    res = session.get(["ifAdminStatus.1"])
    assert len(res) == 1
    assert res[0].oid == ".1.3.6.1.2.1.2.2.1.7"
    assert res[0].value == "up(1)"
    assert res[0].type == "INTEGER"
    assert res[0].index == "1"

    # With print_enums_numerically=False
    # IF-MIB::ifAdminStatus
    # up(1)
    # INTEGER
    # 1

    del session


@pytest.mark.parametrize("version", ["1", "2c", "3", 1, 2, 3])
def test_session_print_options_two_set_true_false_true(version):

    if version == "3" or version == 3:
        session = Session(
            version=version,
            hostname="localhost",
            port_number="11161",
            auth_protocol="SHA",
            security_level="authPriv",
            security_username="secondary_sha_aes",
            privacy_protocol="AES",
            privacy_passphrase="priv_second",
            auth_passphrase="auth_second",
            print_enums_numerically=True,
            print_full_oids=False,
            print_oids_numerically=True,
        )

        # Verify only enum option was set
        args = session.args
        assert args == (
            "-A",
            "auth_second",
            "-a",
            "SHA",
            "-X",
            "priv_second",
            "-x",
            "AES",
            "-r",
            "3",
            "-l",
            "authPriv",
            "-u",
            "secondary_sha_aes",
            "-t",
            "1",
            "-v",
            "3",
            "-O",
            "e",
            "-O",
            "n",
            "localhost:11161",
        )

    else:
        session = Session(
            hostname="localhost:11161",
            version=version,
            print_enums_numerically=True,
            print_full_oids=False,
            print_oids_numerically=True,
        )

        # Verify only enum option was set
        args = session.args
        assert args == (
            "-c",
            "public",
            "-r",
            "3",
            "-t",
            "1",
            "-v",
            "2c" if version == 2 else f"{version}",
            "-O",
            "e",
            "-O",
            "n",
            "localhost:11161",
        )

    # Verify session can do snmpget
    res = session.get(["ifAdminStatus.1"])
    assert len(res) == 1
    assert res[0].oid == ".1.3.6.1.2.1.2.2.1.7"
    assert res[0].value == "1"
    assert res[0].type == "INTEGER"
    assert res[0].index == "1"

    # With print_enums_numerically=False
    # IF-MIB::ifAdminStatus
    # up(1)
    # INTEGER
    # 1

    del session


@pytest.mark.parametrize("version", ["1", "2c", "3", 1, 2, 3])
def test_session_print_timeticks_numerically_set(version):
    if version == "3" or version == 3:
        session = Session(
            version=version,
            hostname="localhost",
            port_number="11161",
            auth_protocol="SHA",
            security_level="authPriv",
            security_username="secondary_sha_aes",
            privacy_protocol="AES",
            privacy_passphrase="priv_second",
            auth_passphrase="auth_second",
            print_timeticks_numerically=True,
        )

        args = session.args

        assert args == (
            "-A",
            "auth_second",
            "-a",
            "SHA",
            "-X",
            "priv_second",
            "-x",
            "AES",
            "-r",
            "3",
            "-l",
            "authPriv",
            "-u",
            "secondary_sha_aes",
            "-t",
            "1",
            "-v",
            "3",
            "-O",
            "t",
            "localhost:11161",
        )

    else:
        session = Session(
            hostname="localhost:11161",
            version=version,
            print_timeticks_numerically=True,
        )

        args = session.args

        assert args == (
            "-c",
            "public",
            "-r",
            "3",
            "-t",
            "1",
            "-v",
            "2c" if version == 2 else f"{version}",
            "-O",
            "t",
            "localhost:11161",
        )

    # Test a Timeticks OID to check numeric output
    res_ticks = session.get(["sysUpTime.0"])
    assert len(res_ticks) == 1
    assert res_ticks[0].type == "Timeticks"
    # Should be a numeric string if -O t is set
    assert res_ticks[0].value.isdigit()

    del session


@pytest.mark.parametrize("version", ["1", "2c", "3", 1, 2, 3])
def test_session_print_timeticks_numerically_unset(version):
    if version == "3" or version == 3:
        session = Session(
            version=version,
            hostname="localhost",
            port_number="11161",
            auth_protocol="SHA",
            security_level="authPriv",
            security_username="secondary_sha_aes",
            privacy_protocol="AES",
            privacy_passphrase="priv_second",
            auth_passphrase="auth_second",
        )

        args = session.args

        assert args == (
            "-A",
            "auth_second",
            "-a",
            "SHA",
            "-X",
            "priv_second",
            "-x",
            "AES",
            "-r",
            "3",
            "-l",
            "authPriv",
            "-u",
            "secondary_sha_aes",
            "-t",
            "1",
            "-v",
            "3",
            "localhost:11161",
        )

    else:
        session = Session(
            hostname="localhost:11161",
            version=version,
        )

        args = session.args

        assert args == (
            "-c",
            "public",
            "-r",
            "3",
            "-t",
            "1",
            "-v",
            "2c" if version == 2 else f"{version}",
            "localhost:11161",
        )

    # Test a Timeticks OID to check numeric output
    res_ticks = session.get(["sysUpTime.0"])
    assert len(res_ticks) == 1
    assert res_ticks[0].type == "Timeticks"
    # Should NOT be a numeric string if -O t is not set
    assert not res_ticks[0].value.isdigit()

    del session


@pytest.mark.parametrize("version", ["1", "2c", "3", 1, 2, 3])
def test_session_print_hex_strings_set(version):
    if version == "3" or version == 3:
        session = Session(
            version=version,
            hostname="localhost",
            port_number="11161",
            auth_protocol="SHA",
            security_level="authPriv",
            security_username="secondary_sha_aes",
            privacy_protocol="AES",
            privacy_passphrase="priv_second",
            auth_passphrase="auth_second",
            print_hex_strings=True,
        )

        args = session.args

        assert args == (
            "-A",
            "auth_second",
            "-a",
            "SHA",
            "-X",
            "priv_second",
            "-x",
            "AES",
            "-r",
            "3",
            "-l",
            "authPriv",
            "-u",
            "secondary_sha_aes",
            "-t",
            "1",
            "-v",
            "3",
            "-O",
            "x",
            "localhost:11161",
        )

    else:
        session = Session(
            hostname="localhost:11161",
            version=version,
            print_hex_strings=True,
        )

        args = session.args

        assert args == (
            "-c",
            "public",
            "-r",
            "3",
            "-t",
            "1",
            "-v",
            "2c" if version == 2 else f"{version}",
            "-O",
            "x",
            "localhost:11161",
        )

    del session


def test_session_extended_cli_options_constructor_and_properties():
    session = Session(
        hostname="localhost:11161",
        version=2,
        print_only_last_symbolic_element_of_oid=True,
        print_mib_module_id_plus_last_element=True,
        print_oids_ucd_style=True,
        print_ascii_strings=True,
        print_leading_zero_for_hex=True,
        print_text_along_with_hex_strings=True,
        dont_break_oid_indexes_down=True,
        escape_quotes_in_string_indices=True,
        extended_index_format=True,
        dont_print_units=True,
        display_float_precision="%.2f",
        do_regex_matching_for_mib_node=True,
        dont_apply_display_hints=True,
        dont_check_values_for_range=True,
        do_random_access_to_oid_labels=True,
        top_level_oids_must_have_dot_prefix=True,
        append_oid_suffix=".1",
        prepend_oid_prefix=".iso",
        set_non_repeaters_to_num=2,
        dont_check_returned_oids_are_increasing=True,
        include_given_oid_in_search_range=True,
        dont_include_given_oid=True,
        end_walk_at_oid="1.3.6.1.2.1.2",
        dont_fix_errors_and_retry=True,
    )

    assert session.print_only_last_symbolic_element_of_oid is True
    assert session.print_mib_module_id_plus_last_element is True
    assert session.print_oids_ucd_style is True
    assert session.print_ascii_strings is True
    assert session.print_leading_zero_for_hex is True
    assert session.print_text_along_with_hex_strings is True
    assert session.dont_break_oid_indexes_down is True
    assert session.escape_quotes_in_string_indices is True
    assert session.extended_index_format is True
    assert session.dont_print_units is True
    assert session.display_float_precision == "%.2f"
    assert session.do_regex_matching_for_mib_node is True
    assert session.dont_apply_display_hints is True
    assert session.dont_check_values_for_range is True
    assert session.do_random_access_to_oid_labels is True
    assert session.top_level_oids_must_have_dot_prefix is True
    assert session.append_oid_suffix == ".1"
    assert session.prepend_oid_prefix == ".iso"
    assert session.set_non_repeaters_to_num == "2"
    assert session.dont_check_returned_oids_are_increasing is True
    assert session.include_given_oid_in_search_range is True
    assert session.dont_include_given_oid is True
    assert session.end_walk_at_oid == "1.3.6.1.2.1.2"
    assert session.dont_fix_errors_and_retry is True

    args = session.args
    assert "-Op" in args and ".2" in args
    assert "-Is" in args and ".1" in args
    assert "-IS" in args and ".iso" in args
    assert "-Cn2" in args
    assert "-Cc" in args
    assert "-Ci" in args
    assert "-CI" in args
    assert "-CE" in args and "1.3.6.1.2.1.2" in args
    assert "-Cf" in args

    # Verify setters update properties and regenerated args
    session.set_non_repeaters_to_num = "4"
    assert session.set_non_repeaters_to_num == "4"
    assert "-Cn4" in session.args

    session.dont_fix_errors_and_retry = False
    assert session.dont_fix_errors_and_retry is False
    assert "-Cf" not in session.args

    # Verify SessionBase(SessionOptions) works directly
    from ezsnmp.sessionbase import SessionBase, SessionOptions

    opts = SessionOptions()
    opts.hostname = "localhost"
    opts.version = "2c"
    opts.set_non_repeaters_to_num = "3"
    base = SessionBase(opts)
    assert base.set_non_repeaters_to_num == "3"
    assert "-Cn3" in base._get_args()
    del base
    del session


def test_session_kwargs_no_deprecation_warning():
    """Keyword-only Session(...) calls must not emit DeprecationWarning."""
    import warnings

    with warnings.catch_warnings(record=True) as caught:
        warnings.simplefilter("always")
        session = Session(
            hostname="localhost",
            port_number=11161,
            version=2,
            community="public",
            retries=2,
            timeout=3,
            set_non_repeaters_to_num=1,
            dont_fix_errors_and_retry=True,
        )
        try:
            assert session.hostname == "localhost"
            assert session.port_number == "11161"
            assert session.version == "2c"
            assert session.community == "public"
            assert session.retries == "2"
            assert session.timeout == "3"
            assert session.set_non_repeaters_to_num == "1"
            assert session.dont_fix_errors_and_retry is True
        finally:
            session.close()

    dep_warnings = [w for w in caught if issubclass(w.category, DeprecationWarning)]
    assert dep_warnings == []


def test_session_legacy_positional_args_work_with_deprecation_warning():
    """Legacy positional Session(...) calls must still work and emit DeprecationWarning."""
    with pytest.warns(DeprecationWarning, match="positional arguments"):
        session = Session("localhost", 11161, 2, "public")
    try:
        assert session.hostname == "localhost"
        assert session.port_number == "11161"
        assert session.version == "2c"
        assert session.community == "public"
    finally:
        session.close()


def test_session_invalid_constructor_arguments_raise_type_error():
    """Unknown kwargs, duplicate positional+kwarg, and >24 positional args raise TypeError."""
    with pytest.raises(
        TypeError, match="unexpected keyword argument 'not_a_real_option'"
    ):
        Session(hostname="localhost", not_a_real_option=True)

    with pytest.warns(DeprecationWarning, match="positional arguments"):
        with pytest.raises(TypeError, match="multiple values for argument 'hostname'"):
            Session("localhost", hostname="otherhost")

    with pytest.warns(DeprecationWarning, match="positional arguments"):
        with pytest.raises(TypeError, match="at most 24 positional arguments"):
            Session(*(["x"] * 25))
