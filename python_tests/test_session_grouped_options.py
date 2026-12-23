"""Tests for Session.from_options() grouped options API and SessionOptions export."""

import pytest

from ezsnmp import Session, SessionOptions


def test_from_options_with_grouped_dicts_and_live_get():
    with Session.from_options(
        connection={"hostname": "localhost", "port_number": 11161, "version": 2},
        auth={"community": "public"},
        mib={"allow_underlines_in_mib_symbols": True},
        output={"print_oids_numerically": True, "dont_print_units": True},
        input_options={"do_random_access_to_oid_labels": True},
        app={"dont_fix_errors_and_retry": True, "set_max_repeaters_to_num": "15"},
    ) as session:
        assert session.hostname == "localhost"
        assert session.port_number == "11161"
        assert session.version == "2c"
        assert session.allow_underlines_in_mib_symbols is True
        assert session.print_oids_numerically is True
        assert session.dont_print_units is True
        assert session.do_random_access_to_oid_labels is True
        assert session.dont_fix_errors_and_retry is True

        res = session.get("sysDescr.0")
        assert len(res) == 1
        assert res[0].oid.startswith(".1.3.6.1.2.1.1.1")


def test_from_options_with_session_options_struct_and_overrides():
    opts = SessionOptions()
    opts.hostname = "localhost"
    opts.port_number = "11161"
    opts.version = "2c"
    opts.community = "public"
    opts.print_full_oids = True

    with Session.from_options(opts, print_oids_numerically=True) as session:
        assert session.hostname == "localhost"
        assert session.print_full_oids is True
        assert session.print_oids_numerically is True


def test_from_options_with_flat_dict():
    with Session.from_options(
        {"hostname": "localhost", "port_number": 11161, "version": 2}
    ) as session:
        assert session.hostname == "localhost"
        assert session.port_number == "11161"
        assert session.version == "2c"


def test_from_options_validation_errors():
    with pytest.raises(TypeError, match="options must be"):
        Session.from_options("invalid")  # type: ignore[arg-type]

    with pytest.raises(TypeError, match="connection must be a dict"):
        Session.from_options(connection=["localhost"])  # type: ignore[arg-type]

    with pytest.raises(
        TypeError, match="Unexpected option 'community' in 'connection' group"
    ):
        Session.from_options(connection={"community": "public"})

    with pytest.raises(TypeError, match="unexpected keyword argument"):
        Session.from_options(nonexistent_flag=True)
