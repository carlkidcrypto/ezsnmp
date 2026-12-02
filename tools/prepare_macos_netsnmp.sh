#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

NETSNMP_VERSION="${NETSNMP_VERSION:-5.10.rc1}"
EXPECTED_SHA256="${EXPECTED_SHA256:-009cbda7879b1c75cee01df9f4eab2797df47c6c5f90b70aed3e51dce89d8e76}"
PREFIX="${PREFIX:-/usr/local}"
MACPORTS_PREFIX="/opt/local"
VENDORED_SRC="${EZSNMP_NETSNMP_SOURCE_DIR:-${REPO_ROOT}/third_party/net-snmp}"

if [[ -z "${OPENSSL_PREFIX:-}" ]]; then
    if [[ -d "${MACPORTS_PREFIX}/include/openssl" ]]; then
        OPENSSL_PREFIX="${MACPORTS_PREFIX}"
    elif [[ -d "/opt/homebrew/opt/openssl@3" ]]; then
        OPENSSL_PREFIX="/opt/homebrew/opt/openssl@3"
    elif [[ -d "/usr/local/opt/openssl@3" ]]; then
        OPENSSL_PREFIX="/usr/local/opt/openssl@3"
    else
        OPENSSL_PREFIX="${MACPORTS_PREFIX}"
    fi
fi

if [[ -x "${PREFIX}/bin/net-snmp-config" ]] && [[ -f "${PREFIX}/lib/pkgconfig/netsnmp.pc" ]]; then
    INSTALLED_VER=$("${PREFIX}/bin/net-snmp-config" --version || true)
    if [[ "${INSTALLED_VER}" == *"5.10"* ]]; then
        if [[ "${EZSNMP_NETSNMP_STATIC:-0}" == "1" ]]; then
            if [[ -f "${PREFIX}/lib/libnetsnmp.a" ]] && [[ ! -f "${PREFIX}/lib/libnetsnmp.dylib" ]]; then
                echo "Net-SNMP ${INSTALLED_VER} (static) already installed at ${PREFIX}. Skipping build."
                exit 0
            fi
        else
            if [[ -f "${PREFIX}/lib/libnetsnmp.dylib" ]]; then
                echo "Net-SNMP ${INSTALLED_VER} already installed at ${PREFIX}. Skipping build."
                exit 0
            fi
        fi
    fi
fi

# Populate shallow sub-repo third_party/net-snmp if not already present
if [[ ! -f "${VENDORED_SRC}/configure" ]]; then
    if command -v python3 >/dev/null 2>&1 && [[ -f "${SCRIPT_DIR}/prepare_netsnmp_source.py" ]]; then
        echo "Provisioning shallow Net-SNMP ${NETSNMP_VERSION} sub-repo via prepare_netsnmp_source.py..."
        EZSNMP_NETSNMP_SOURCE_DIR="${VENDORED_SRC}" python3 "${SCRIPT_DIR}/prepare_netsnmp_source.py" --tag "v${NETSNMP_VERSION}" || true
    elif command -v git >/dev/null 2>&1; then
        echo "Shallow-cloning Net-SNMP v${NETSNMP_VERSION} into ${VENDORED_SRC}..."
        mkdir -p "$(dirname "${VENDORED_SRC}")"
        rm -rf "${VENDORED_SRC}"
        git clone --depth 1 --branch "v${NETSNMP_VERSION}" https://github.com/net-snmp/net-snmp.git "${VENDORED_SRC}" || true
    fi
fi

WORK_DIR=$(mktemp -d "${TMPDIR:-/tmp}/netsnmp-build.XXXXXX")
trap 'rm -rf "${WORK_DIR}"' EXIT

if [[ -f "${VENDORED_SRC}/configure" ]]; then
    echo "Using shallow Net-SNMP sub-repo from ${VENDORED_SRC}..."
    SOURCE_DIR="${WORK_DIR}/net-snmp-${NETSNMP_VERSION}"
    mkdir -p "${SOURCE_DIR}"
    cp -a "${VENDORED_SRC}/." "${SOURCE_DIR}/"
else
    ARCHIVE_PATH="${WORK_DIR}/v${NETSNMP_VERSION}.tar.gz"
    DOWNLOAD_URL="https://github.com/net-snmp/net-snmp/archive/refs/tags/v${NETSNMP_VERSION}.tar.gz"

    echo "Downloading Net-SNMP from ${DOWNLOAD_URL}..."
    curl --proto '=https' --proto-redir '=https' -sSL -o "${ARCHIVE_PATH}" "${DOWNLOAD_URL}"

    echo "Verifying SHA256 checksum..."
    ACTUAL_SHA256=$(shasum -a 256 "${ARCHIVE_PATH}" | awk '{print $1}')
    if [[ "${ACTUAL_SHA256}" != "${EXPECTED_SHA256}" ]]; then
        echo "ERROR: SHA256 mismatch! Expected ${EXPECTED_SHA256}, got ${ACTUAL_SHA256}" >&2
        exit 1
    fi

    tar -xzf "${ARCHIVE_PATH}" -C "${WORK_DIR}"
    SOURCE_DIR="${WORK_DIR}/net-snmp-${NETSNMP_VERSION}"
fi

cd "${SOURCE_DIR}"

NPROCS=$(sysctl -n hw.ncpu 2>/dev/null || echo 2)
DEFAULT_MIBS="IP-MIB:IF-MIB:TCP-MIB:UDP-MIB:SNMPv2-MIB:RFC1213-MIB:NOTIFICATION-LOG-MIB:DISMAN-EVENT-MIB:DISMAN-SCHEDULE-MIB:HOST-RESOURCES-MIB:HOST-RESOURCES-TYPES:UCD-SNMP-MIB:UCD-DEMO-MIB:SNMP-TARGET-MIB:NET-SNMP-AGENT-MIB:NET-SNMP-EXTEND-MIB:SNMP-FRAMEWORK-MIB:SNMP-MPD-MIB:SNMP-USER-BASED-SM-MIB:SNMP-VIEW-BASED-ACM-MIB:SNMP-COMMUNITY-MIB:NET-SNMP-VACM-MIB"
DEFAULT_MIBDIRS="\$HOME/.snmp/mibs:/opt/homebrew/share/snmp/mibs:/opt/homebrew/opt/net-snmp/share/snmp/mibs:/usr/local/opt/net-snmp/share/snmp/mibs:${MACPORTS_PREFIX}/share/snmp/mibs:${PREFIX}/share/snmp/mibs"

if [[ "${EZSNMP_NETSNMP_STATIC:-0}" == "1" ]]; then
    CFLAGS="${CFLAGS:--O2} -fPIC" \
    CPPFLAGS="-I${OPENSSL_PREFIX}/include ${CPPFLAGS:-}" \
    LDFLAGS="-L${OPENSSL_PREFIX}/lib ${LDFLAGS:-}" \
    ./configure \
        --prefix="${PREFIX}" \
        --with-defaults \
        --with-mibs="${DEFAULT_MIBS}" \
        --with-mibdirs="${DEFAULT_MIBDIRS}" \
        --disable-shared \
        --enable-static \
        --with-pic \
        --disable-agent \
        --disable-applications \
        --disable-manuals \
        --disable-scripts \
        --without-perl-modules \
        --disable-embedded-perl \
        --with-openssl="${OPENSSL_PREFIX}" \
        --enable-blumenthal-aes
else
    CPPFLAGS="-I${OPENSSL_PREFIX}/include ${CPPFLAGS:-}" \
    LDFLAGS="-L${OPENSSL_PREFIX}/lib ${LDFLAGS:-}" \
    ./configure \
        --prefix="${PREFIX}" \
        --with-defaults \
        --with-mibs="${DEFAULT_MIBS}" \
        --with-mibdirs="${DEFAULT_MIBDIRS}" \
        --enable-shared \
        --disable-static \
        --disable-agent \
        --disable-applications \
        --disable-manuals \
        --disable-scripts \
        --without-perl-modules \
        --disable-embedded-perl \
        --with-openssl="${OPENSSL_PREFIX}" \
        --enable-blumenthal-aes
fi

make -j"${NPROCS}"
if [[ "${EZSNMP_NETSNMP_STATIC:-0}" == "1" ]]; then
    rm -f "${PREFIX}/lib/libnetsnmp.dylib" "${PREFIX}/lib/libnetsnmp."*.dylib
fi
make install

LIBDIR=$("${PREFIX}/bin/net-snmp-config" --libdir | sed 's/^-L//')
INCLUDEDIR=$("${PREFIX}/bin/net-snmp-config" --includedir | sed 's/^-I//')
EXEC_PREFIX=$("${PREFIX}/bin/net-snmp-config" --exec-prefix)
LIBS=$("${PREFIX}/bin/net-snmp-config" --libs)
CFLAGS=$("${PREFIX}/bin/net-snmp-config" --cflags | sed -e 's/[[:space:]]-Werror=declaration-after-statement//g' -e 's/[[:space:]]-Wstrict-prototypes//g')
VERSION=$("${PREFIX}/bin/net-snmp-config" --version)
if [[ "${EZSNMP_NETSNMP_STATIC:-0}" == "1" ]]; then
    PC_LIBS="${LIBS}"
else
    PC_LIBS="-Wl,-rpath,${LIBDIR} ${LIBS}"
fi
mkdir -p "${LIBDIR}/pkgconfig"
cat > "${LIBDIR}/pkgconfig/netsnmp.pc" <<EOF
prefix=${PREFIX}
exec_prefix=${EXEC_PREFIX}
libdir=${LIBDIR}
includedir=${INCLUDEDIR}

Name: netsnmp
Description: A collection of libraries for SNMP applications.
Version: ${VERSION}
Libs: ${PC_LIBS}
Cflags: ${CFLAGS}
EOF

echo "Net-SNMP ${NETSNMP_VERSION} installed at ${PREFIX}."
"${PREFIX}/bin/net-snmp-config" --version
