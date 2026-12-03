import os
import re
import subprocess
import sys

import pytest

from ezsnmp import snmptranslate as top_level_snmptranslate
from ezsnmp.exceptions import GenericError, ParseError, UnknownObjectIDError
from ezsnmp.netsnmp import snmptranslate


def test_top_level_export():
    """Test that snmptranslate is exported at the top-level ezsnmp package."""
    assert top_level_snmptranslate is snmptranslate


def test_translate_to_numeric():
    """Test translating a symbolic OID to numeric format with -On."""
    result = snmptranslate(["-On", "SNMPv2-MIB::sysDescr.0"])
    assert result == (".1.3.6.1.2.1.1.1.0",)


def test_translate_from_numeric():
    """Test translating a numeric OID to symbolic format."""
    result = snmptranslate([".1.3.6.1.2.1.1.1.0"])
    assert len(result) == 1
    assert "sysDescr.0" in result[0]


def test_translate_full_oid():
    """Test translating a numeric OID to full symbolic path with -Of."""
    result = snmptranslate(["-Of", ".1.3.6.1.2.1.1.1.0"])
    assert result == (".iso.org.dod.internet.mgmt.mib-2.system.sysDescr.0",)


def test_translate_short_oid():
    """Test translating a numeric OID to short name with -Os."""
    result = snmptranslate(["-Os", ".1.3.6.1.2.1.1.1.0"])
    assert result == ("sysDescr.0",)


def test_translate_multiple_oids():
    """Test translating multiple OIDs in a single call."""
    result = snmptranslate(["-On", "SNMPv2-MIB::sysDescr.0", "SNMPv2-MIB::sysUpTime.0"])
    assert result == (".1.3.6.1.2.1.1.1.0", ".1.3.6.1.2.1.1.3.0")


def test_random_access():
    """Test random-access OID lookup with -IR."""
    result = snmptranslate(["-IR", "-On", "sysDescr.0"])
    assert result == (".1.3.6.1.2.1.1.1.0",)


def test_find_all_regex():
    """Test regex MIB object search with -TB."""
    result = snmptranslate(["-TB", "sysDescr"])
    assert len(result) >= 1
    assert any("sysDescr" in item for item in result)


def test_print_description():
    """Test printing MIB object description with -Td includes actual DESCRIPTION text."""
    result = snmptranslate(["-Td", "SNMPv2-MIB::sysDescr.0"])
    assert len(result) == 1
    assert "sysDescr" in result[0]
    assert "DESCRIPTION" in result[0]
    assert "textual description of the entity" in result[0]


def test_print_description_after_other_api_init():
    """Test -Td retains DESCRIPTION text when another ezsnmp API initializes Net-SNMP first."""
    script = (
        "from ezsnmp import Session, snmptranslate; "
        "s = Session(hostname='127.0.0.1', community='public', version='2c'); "
        "s.close(); "
        "res = snmptranslate(['-Td', 'SNMPv2-MIB::sysDescr.0']); "
        "assert len(res) == 1 and 'DESCRIPTION' in res[0] "
        "and 'textual description of the entity' in res[0], res"
    )
    proc = subprocess.run(
        [sys.executable, "-c", script],
        capture_output=True,
        text=True,
        check=False,
    )
    assert proc.returncode == 0, f"stdout={proc.stdout!r} stderr={proc.stderr!r}"


def test_print_tree():
    """Test printing MIB subtree with -Tp."""
    result = snmptranslate(["-Tp", "SNMPv2-MIB::system"])
    assert len(result) == 1
    assert "system" in result[0]


def test_version_flag():
    """Test that -V returns the Net-SNMP version string."""
    result = snmptranslate(["-V"])
    assert len(result) == 1
    assert "NET-SNMP version:" in result[0]


def test_help_raises_parse_error():
    """Test that -h raises ParseError."""
    with pytest.raises(ParseError):
        snmptranslate(["-h"])


def test_invalid_option_raises_parse_error():
    """Test that an unknown option raises ParseError."""
    with pytest.raises(ParseError):
        snmptranslate(["-Z", "SNMPv2-MIB::sysDescr.0"])


def test_invalid_t_option_raises_parse_error():
    """Test that an unknown -T sub-option raises ParseError."""
    with pytest.raises(ParseError):
        snmptranslate(["-TX", "SNMPv2-MIB::sysDescr.0"])


def test_invalid_width_raises_parse_error():
    """Test that an invalid -w width raises ParseError."""
    with pytest.raises(ParseError):
        snmptranslate(["-w", "0", "SNMPv2-MIB::sysDescr.0"])


def test_missing_oid_raises_parse_error():
    """Test that empty arguments raise ParseError."""
    with pytest.raises(ParseError):
        snmptranslate([])


def test_stdin_dash_raises_parse_error():
    """Test that '-' stdin mode raises ParseError."""
    with pytest.raises(ParseError):
        snmptranslate(["-"])


def test_unknown_oid_raises_generic_error():
    """Test that an unknown MIB::OID raises GenericError."""
    with pytest.raises(GenericError):
        snmptranslate(["NONEXISTENT-MIB::doesNotExist.0"])


def test_unknown_random_access_oid_raises_unknown_object_id_error():
    """Test that an unknown -IR OID raises UnknownObjectIDError."""
    with pytest.raises(UnknownObjectIDError):
        snmptranslate(["-IR", "nonexistentObjectIdentifierXYZ"])


def test_version_then_help_resets_getopt():
    """Test that calling -V (early return) followed by -h properly resets getopt."""
    version_result = snmptranslate(["-V"])
    assert len(version_result) == 1
    assert "NET-SNMP version:" in version_result[0]
    with pytest.raises(ParseError):
        snmptranslate(["-h"])


def test_find_all_regex_with_description():
    """Test regex MIB object search with descriptions (-TB -Td)."""
    result = snmptranslate(["-TB", "-Td", "sysDescr"])
    assert len(result) >= 1
    assert any("sysDescr" in item and "DESCRIPTION" in item for item in result)


def test_find_all_regex_not_found():
    """Test that -TB with no match raises UnknownObjectIDError."""
    with pytest.raises(UnknownObjectIDError):
        snmptranslate(["-TB", "nonexistentObjectIdentifierXYZ"])


def test_regex_access():
    """Test regex OID lookup with -Ib and error on no match."""
    result = snmptranslate(["-Ib", "-On", "sysDescr"])
    assert len(result) == 1
    assert ".1.3.6.1.2.1.1.1" in result[0]

    with pytest.raises(UnknownObjectIDError):
        snmptranslate(["-Ib", "nonexistentRegexObjectXYZ"])


def test_width_and_parser_and_log_options():
    """Test -w, -P, -O, -I, and -L valid and invalid options."""
    result_w = snmptranslate(["-w", "80", "-Td", "SNMPv2-MIB::sysDescr.0"])
    assert len(result_w) == 1
    assert "sysDescr" in result_w[0]

    result_p = snmptranslate(["-Pc", "-On", "SNMPv2-MIB::sysDescr.0"])
    assert result_p == (".1.3.6.1.2.1.1.1.0",)

    result_l = snmptranslate(["-Ln", "-On", "SNMPv2-MIB::sysDescr.0"])
    assert result_l == (".1.3.6.1.2.1.1.1.0",)

    for bad_args in (
        ["-PX", "SNMPv2-MIB::sysDescr.0"],
        ["-O?", "SNMPv2-MIB::sysDescr.0"],
        ["-IX", "SNMPv2-MIB::sysDescr.0"],
        ["-LX", "SNMPv2-MIB::sysDescr.0"],
    ):
        with pytest.raises(ParseError):
            snmptranslate(bad_args)


def test_print_reports_without_oid():
    """Test -Tp, -Ta, -Tl, -To, -Ts, -Tt, and -Tz without an OID."""
    for flag in ("-Tp", "-Ta", "-Tl", "-To", "-Ts", "-Tt", "-Tz"):
        result = snmptranslate([flag])
        assert len(result) == 1
        assert len(result[0]) > 0


def test_print_tree_unknown_numeric_oid():
    """Test that -Tp with a numeric OID absent from MIB tree raises UnknownObjectIDError."""
    with pytest.raises(UnknownObjectIDError):
        snmptranslate(["-Tp", ".99.99.99"])


def test_sequential_oid_reports_do_not_leak_styles():
    """Test that sequential -Tl, -To, -Ts, -Tz, and -Tt calls return only the requested style."""
    # Net-SNMP MIB trees (especially with IETF/IANA MIBs loaded) can contain
    # synthetic/anonymous intermediate nodes (e.g. `#1(1)` or empty label), so
    # validate labeled-OID `.label(subid)` structure without assuming strict ASCII
    # alphanumeric labels while still rejecting -To/-Ts/-Tz/-Tt formats.
    tl_pattern = re.compile(r"^(\.[^().\s]*\(\d+\))+$")

    tl_lines = snmptranslate(["-Tl"])[0].splitlines()
    assert len(tl_lines) > 0
    assert any(line.startswith(".iso(1)") for line in tl_lines)
    bad_tl = [line for line in tl_lines if not tl_pattern.match(line)]
    assert not bad_tl, f"Unexpected -Tl lines: {bad_tl[:5]}"

    to_lines = snmptranslate(["-To"])[0].splitlines()
    assert len(to_lines) > 0
    assert all(re.match(r"^(\.\d+)+$", line) for line in to_lines)

    ts_lines = snmptranslate(["-Ts"])[0].splitlines()
    assert len(ts_lines) > 0
    assert all(
        "(" not in line and '"' not in line and line.startswith(".")
        for line in ts_lines
    )

    tz_lines = snmptranslate(["-Tz"])[0].splitlines()
    assert len(tz_lines) > 0
    assert all(line.startswith('"') and '\t\t\t"' in line for line in tz_lines)

    tt_lines = snmptranslate(["-Tt"])[0].splitlines()
    assert len(tt_lines) > 0
    # IETF/IANA MIBs may contain multi-line UNITS clauses whose continuation
    # lines omit "type="; verify -Tt entries are present and no -Tl/-To/-Ts/-Tz
    # style lines leaked into -Tt output.
    assert any("type=" in line for line in tt_lines)
    assert not any(line.startswith(".") for line in tt_lines)
    assert not any(line.startswith('"') and '\t\t\t"' in line for line in tt_lines)

    # Combined styles in one call still work, and do not leak into the next call
    combined_lines = snmptranslate(["-Tl", "-To"])[0].splitlines()
    assert any(tl_pattern.match(line) for line in combined_lines)
    assert any(re.match(r"^(\.\d+)+$", line) for line in combined_lines)

    to_after_combined = snmptranslate(["-To"])[0].splitlines()
    assert len(to_after_combined) > 0
    assert all(re.match(r"^(\.\d+)+$", line) for line in to_after_combined)


def test_custom_mib_dir_and_multi_module_list(tmp_path):
    """Test -M with custom MIB dir and -m with ENV_SEPARATOR list, + prefix, and either order."""
    alpha_mib = tmp_path / "EZSNMP-TEST-ALPHA-MIB.txt"
    alpha_mib.write_text(
        "EZSNMP-TEST-ALPHA-MIB DEFINITIONS ::= BEGIN\n"
        "IMPORTS\n"
        "    MODULE-IDENTITY, OBJECT-TYPE, enterprises FROM SNMPv2-SMI;\n"
        "ezsnmpTestAlpha MODULE-IDENTITY\n"
        '    LAST-UPDATED "202601010000Z"\n'
        '    ORGANIZATION "ezsnmp"\n'
        '    CONTACT-INFO "ezsnmp"\n'
        '    DESCRIPTION "Alpha test MIB"\n'
        "    ::= { enterprises 99991 }\n"
        "ezsnmpTestAlphaObj OBJECT-TYPE\n"
        "    SYNTAX INTEGER\n"
        "    MAX-ACCESS read-only\n"
        "    STATUS current\n"
        '    DESCRIPTION "Alpha test object description"\n'
        "    ::= { ezsnmpTestAlpha 1 }\n"
        "END\n",
        encoding="utf-8",
    )

    beta_mib = tmp_path / "EZSNMP-TEST-BETA-MIB.txt"
    beta_mib.write_text(
        "EZSNMP-TEST-BETA-MIB DEFINITIONS ::= BEGIN\n"
        "IMPORTS\n"
        "    MODULE-IDENTITY, OBJECT-TYPE, enterprises FROM SNMPv2-SMI;\n"
        "ezsnmpTestBeta MODULE-IDENTITY\n"
        '    LAST-UPDATED "202601010000Z"\n'
        '    ORGANIZATION "ezsnmp"\n'
        '    CONTACT-INFO "ezsnmp"\n'
        '    DESCRIPTION "Beta test MIB"\n'
        "    ::= { enterprises 99992 }\n"
        "ezsnmpTestBetaObj OBJECT-TYPE\n"
        "    SYNTAX INTEGER\n"
        "    MAX-ACCESS read-only\n"
        "    STATUS current\n"
        '    DESCRIPTION "Beta test object description"\n'
        "    ::= { ezsnmpTestBeta 1 }\n"
        "END\n",
        encoding="utf-8",
    )

    # -m before -M with leading '+' and ENV_SEPARATOR list
    mod_list = f"+EZSNMP-TEST-ALPHA-MIB{os.pathsep}EZSNMP-TEST-BETA-MIB"
    res_alpha = snmptranslate(
        ["-m", mod_list, "-M", str(tmp_path), "-IR", "-On", "ezsnmpTestAlphaObj"]
    )
    assert res_alpha == (".1.3.6.1.4.1.99991.1",)

    res_beta = snmptranslate(["-IR", "-On", "ezsnmpTestBetaObj"])
    assert res_beta == (".1.3.6.1.4.1.99992.1",)

    res_tb = snmptranslate(["-TB", "ezsnmpTestBetaObj"])
    assert any("ezsnmpTestBetaObj" in item for item in res_tb)

    res_td = snmptranslate(["-Td", "EZSNMP-TEST-ALPHA-MIB::ezsnmpTestAlphaObj"])
    assert len(res_td) == 1
    assert "Alpha test object description" in res_td[0]
