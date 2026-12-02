import build_utils
from subprocess import CalledProcessError

import pytest


@pytest.mark.parametrize(
    ("product_version", "expected_target"),
    [
        ("10.15.7", "10.15"),
        ("11.7.10", "11.0"),
        ("15.6.1", "15.0"),
        ("26.0", "26.0"),
    ],
)
def test_resolve_macos_deployment_target(product_version, expected_target):
    assert (
        build_utils.resolve_macos_deployment_target(product_version) == expected_target
    )


def test_resolve_macos_deployment_target_rejects_invalid_values():
    with pytest.raises(ValueError, match="Unsupported macOS version string"):
        build_utils.resolve_macos_deployment_target("Tahoe")


@pytest.fixture
def homebrew_outputs(monkeypatch):
    for variable in (
        "EZSNMP_NETSNMP_CONFIG",
        "EZSNMP_OPENSSL_INCLUDE_DIR",
        "EZSNMP_OPENSSL_LIB_DIR",
        "OPENSSL_INCLUDE_DIR",
        "OPENSSL_LIB_DIR",
    ):
        monkeypatch.delenv(variable, raising=False)
    outputs = {
        "brew --version": "Homebrew 7.0.9\n",
        "brew list net-snmp": (
            "/opt/homebrew/Cellar/net-snmp/5.9.5.2_2/bin/net-snmp-config\n"
            "/opt/homebrew/Cellar/net-snmp/5.9.5.2_2/include/net-snmp/net-snmp-config.h\n"
            "/opt/homebrew/Cellar/net-snmp/5.9.5.2_2/lib/libnetsnmp.dylib\n"
        ),
        "brew info net-snmp": "Required: openssl@4 ✔, pcre2 ✔\n",
        "brew --prefix openssl@4": "/opt/homebrew/opt/openssl@4\n",
        "net-snmp-config --version": "5.9.5.2\n",
        "net-snmp-config --libs": (
            "-L/custom/lib -L/opt/homebrew/Cellar/net-snmp/5.9.5.2_2/lib "
            "-lnetsnmp -lcrypto -flat_namespace -framework CoreFoundation"
        ),
    }

    def check_output(command, **kwargs):
        result = outputs[command]
        if isinstance(result, Exception):
            raise result
        return result.encode()

    monkeypatch.setattr(build_utils, "platform", "darwin")
    monkeypatch.setattr(build_utils, "argv", ["setup.py"])
    monkeypatch.setattr(build_utils, "check_output", check_output)
    monkeypatch.setattr(build_utils.os.path, "isdir", lambda path: True)
    monkeypatch.setattr(build_utils.os.path, "isfile", lambda path: False)
    return outputs


@pytest.mark.parametrize("prefix", ["/opt/homebrew", "/usr/local", "/custom/homebrew"])
@pytest.mark.parametrize("version", ["5.9.4", "5.9.5.2_2"])
@pytest.mark.parametrize("openssl", ["openssl@3", "openssl@4"])
def test_homebrew_openssl_discovery(homebrew_outputs, prefix, version, openssl):
    netsnmp_prefix = f"{prefix}/Cellar/net-snmp/{version}"
    openssl_prefix = f"{prefix}/opt/{openssl}"
    homebrew_outputs["brew list net-snmp"] = (
        f"{netsnmp_prefix}/bin/net-snmp-config\n"
        f"{netsnmp_prefix}/include/net-snmp/net-snmp-config.h\n"
        f"{netsnmp_prefix}/lib/libnetsnmp.dylib\n"
    )
    homebrew_outputs["brew info net-snmp"] = f"Required: {openssl} ✔, pcre2 ✔\n"
    homebrew_outputs[f"brew --prefix {openssl}"] = openssl_prefix + "\n"

    assert build_utils.get_homebrew_net_snmp_info() == (
        "7.0.9",
        version.split("_")[0],
        openssl,
        [f"{netsnmp_prefix}/lib", f"{openssl_prefix}/lib"],
        [f"{netsnmp_prefix}/include", f"{openssl_prefix}/include"],
    )


def test_homebrew_openssl_prefix_fallback(homebrew_outputs):
    homebrew_outputs["brew --prefix openssl@4"] = CalledProcessError(1, "brew")
    homebrew_outputs["brew info openssl@4"] = (
        "openssl@4: stable\n/opt/homebrew/Cellar/openssl@4/4.0.0 (files)\n"
    )

    info = build_utils.get_homebrew_net_snmp_info()

    assert info[3][-1] == "/opt/homebrew/Cellar/openssl@4/4.0.0/lib"
    assert info[4][-1] == "/opt/homebrew/Cellar/openssl@4/4.0.0/include"


@pytest.mark.parametrize("command", ["brew list net-snmp", "brew info net-snmp"])
def test_homebrew_discovery_failure_preserves_netsnmp_config(homebrew_outputs, command):
    homebrew_outputs[command] = CalledProcessError(1, command)

    cfg = build_utils.gather_build_configuration()

    assert cfg["incdirs"] == [
        "ezsnmp/include/",
        "/opt/homebrew/Cellar/net-snmp/5.9.5.2_2/include",
    ]
    assert cfg["libdirs"] == [
        "/custom/lib",
        "/opt/homebrew/Cellar/net-snmp/5.9.5.2_2/lib",
    ]
    assert cfg["libs"] == ["netsnmp", "crypto"]
    assert cfg["system_netsnmp_version"] == "5.9.5.2"


def test_gather_macos_configuration_preserves_flags_and_adds_openssl(homebrew_outputs):
    cfg = build_utils.gather_build_configuration()

    assert cfg["incdirs"] == [
        "ezsnmp/include/",
        "/opt/homebrew/Cellar/net-snmp/5.9.5.2_2/include",
        "/opt/homebrew/opt/openssl@4/include",
    ]
    assert cfg["libdirs"][0] == "/custom/lib"
    assert "/opt/homebrew/opt/openssl@4/lib" in cfg["libdirs"]
    assert cfg["libs"] == ["netsnmp", "crypto"]
    assert cfg["compile_args"] == ["-std=c++17"]
    assert cfg["link_args"] == ["-flat_namespace", "-framework", "CoreFoundation"]
    assert cfg["system_netsnmp_version"] == "5.9.5.2"


def test_gather_macos_configuration_uses_explicit_netsnmp_config(
    homebrew_outputs, monkeypatch
):
    configured_path = "/opt/homebrew/Cellar/ezsnmp/2.5.0/bin/net-snmp-config"
    homebrew_outputs[f"{configured_path} --version"] = "5.10.rc1\n"
    homebrew_outputs[f"{configured_path} --libs"] = (
        "-L/opt/homebrew/Cellar/ezsnmp/2.5.0/lib -lnetsnmp -lcrypto"
    )
    homebrew_outputs["brew list net-snmp"] = CalledProcessError(1, "brew list net-snmp")
    monkeypatch.setenv("EZSNMP_NETSNMP_CONFIG", configured_path)
    monkeypatch.setenv("EZSNMP_OPENSSL_INCLUDE_DIR", "/custom/openssl/include")
    monkeypatch.setenv("EZSNMP_OPENSSL_LIB_DIR", "/custom/openssl/lib")

    cfg = build_utils.gather_build_configuration()

    assert cfg["incdirs"] == [
        "ezsnmp/include/",
        "/opt/homebrew/Cellar/ezsnmp/2.5.0/include",
        "/custom/openssl/include",
    ]
    assert cfg["libdirs"] == [
        "/custom/openssl/lib",
        "/opt/homebrew/Cellar/ezsnmp/2.5.0/lib",
    ]
    assert cfg["libs"] == ["netsnmp", "crypto"]
    assert cfg["extra_objects"] == []
    assert cfg["system_netsnmp_version"] == "5.10.rc1"
    assert cfg["homebrew_netsnmp_version"] is None


def test_gather_macos_configuration_without_homebrew(homebrew_outputs):
    homebrew_outputs["brew --version"] = CalledProcessError(127, "brew")
    homebrew_outputs["net-snmp-config --libs"] = "-L/custom/lib -lnetsnmp -lcrypto"

    cfg = build_utils.gather_build_configuration()

    assert cfg["incdirs"] == ["ezsnmp/include/"]
    assert cfg["libdirs"] == ["/custom/lib"]
    assert cfg["system_netsnmp_version"] == "5.9.5.2"


def test_gather_macos_in_tree_configuration_bypasses_homebrew(
    homebrew_outputs, monkeypatch
):
    monkeypatch.setattr(build_utils, "argv", ["setup.py", "--basedir=/custom"])
    homebrew_outputs.update(
        {
            "/custom/net-snmp-config --libs": "-lnetsnmp -lcrypto",
            "/custom/net-snmp-config --build-lib-dirs /custom": "-L/custom/lib",
            "/custom/net-snmp-config --build-includes /custom": "-I/custom/include",
            "brew --version": AssertionError("In-tree builds must not query Homebrew"),
        }
    )

    cfg = build_utils.gather_build_configuration()

    assert cfg["incdirs"] == ["/custom/include"]
    assert cfg["libdirs"] == ["/custom/lib"]
