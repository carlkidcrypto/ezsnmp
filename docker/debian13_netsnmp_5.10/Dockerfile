# syntax=docker/dockerfile:1
# Use Debian 13 (Trixie) as the base image
FROM debian:13-slim

# Define Python versions - the project supports 5 versions (latest + 4 older supported)
ARG PYTHON_MAX_VERSION=3.15.2
ARG PYTHON_MIN_2_VERSION=3.14.10
ARG PYTHON_MIN_1_VERSION=3.13.18  # Not built from source, provided by OS package manager
ARG PYTHON_MIN_0_VERSION=3.12.16
ARG PYTHON_MIN_VERSION=3.11.18

ENV DEBIAN_FRONTEND=noninteractive

# Update system and install dependencies in one layer to reduce image size
COPY docker/debian13_netsnmp_5.10/apt-requirements.txt /tmp/apt-requirements.txt
RUN apt-get update && \
    apt-get upgrade -y && \
    apt-get install -y --no-install-recommends findutils ca-certificates && \
    xargs apt-get install -y --no-install-recommends < /tmp/apt-requirements.txt && \
    apt-get clean && \
    rm -rf /var/lib/apt/lists/* /tmp/apt-requirements.txt

# Copy and build NetSNMP 5.10.rc1 from cache
RUN --mount=type=bind,source=docker/cache/net-snmp-5.10.rc1.tar.gz,target=/tmp/net-snmp-5.10.rc1.tar.gz \
    cd /tmp && \
    tar -xzf /tmp/net-snmp-5.10.rc1.tar.gz && \
    cd net-snmp-5.10.rc1 && \
    ./configure --prefix=/usr --enable-shared --disable-embedded-perl --without-perl-modules --disable-manuals --disable-scripts --with-mib-modules="mibII/system_mib mibII/sysORTable snmpv3mibs notification notification-log-mib" && \
    make -j$(nproc) && \
    make install && \
    ldconfig && \
    cd /tmp && \
    rm -rf net-snmp-5.10.rc1 && \
    net-snmp-config --version

# Create the pkg-config file for net-snmp (built from source above)
RUN LIBDIR=$(net-snmp-config --libdir | sed 's/^-L//') && \
    PREFIX=$(net-snmp-config --prefix) && \
    EXEC_PREFIX=$(net-snmp-config --exec-prefix) && \
    INCLUDEDIR=$(net-snmp-config --includedir | sed 's/^-I//') && \
    LIBS=$(net-snmp-config --libs | sed 's/[[:space:]]-lcrypto//g') && \
    CFLAGS=$(net-snmp-config --cflags | sed -e 's/[[:space:]]-Werror=declaration-after-statement//g' -e 's/[[:space:]]-Wstrict-prototypes//g') && \
    VERSION=$(net-snmp-config --version) && \
    mkdir -p "${LIBDIR}/pkgconfig" && \
    echo "prefix=${PREFIX}" > "${LIBDIR}/pkgconfig/netsnmp.pc" && \
    echo "exec_prefix=${EXEC_PREFIX}" >> "${LIBDIR}/pkgconfig/netsnmp.pc" && \
    echo "libdir=${LIBDIR}" >> "${LIBDIR}/pkgconfig/netsnmp.pc" && \
    echo "includedir=${INCLUDEDIR}" >> "${LIBDIR}/pkgconfig/netsnmp.pc" && \
    echo '' >> "${LIBDIR}/pkgconfig/netsnmp.pc" && \
    echo 'Name: netsnmp' >> "${LIBDIR}/pkgconfig/netsnmp.pc" && \
    echo 'Description: A collection of libraries for SNMP applications.' >> "${LIBDIR}/pkgconfig/netsnmp.pc" && \
    echo "Version: ${VERSION}" >> "${LIBDIR}/pkgconfig/netsnmp.pc" && \
    echo "Libs: ${LIBS}" >> "${LIBDIR}/pkgconfig/netsnmp.pc" && \
    echo "Cflags: ${CFLAGS}" >> "${LIBDIR}/pkgconfig/netsnmp.pc"

# Install uv and pre-built Python versions (replaces source builds for smaller images and faster builds)
COPY --from=ghcr.io/astral-sh/uv:0.13.10 /uv /usr/local/bin/uv
ENV UV_PYTHON_INSTALL_DIR=/opt/uv/python
RUN UV_CACHE_DIR=/tmp/uv-cache \
    uv python install "${PYTHON_MIN_VERSION}" "${PYTHON_MIN_0_VERSION}" "${PYTHON_MIN_2_VERSION}" "${PYTHON_MAX_VERSION}" && \
    for ver in "${PYTHON_MIN_VERSION}" "${PYTHON_MIN_0_VERSION}" "${PYTHON_MIN_2_VERSION}" "${PYTHON_MAX_VERSION}"; do \
        ln -sf "$(uv python find "${ver}")" "/usr/local/bin/python${ver%.*}"; \
    done && \
    rm -rf /tmp/uv-cache \
        /opt/uv/python/*/lib/python*/test \
        /opt/uv/python/*/lib/python*/idlelib \
        /opt/uv/python/*/lib/python*/tkinter \
        /opt/uv/python/*/lib/python*/turtledemo \
        /usr/share/doc/* /usr/share/man/* /usr/share/info/* \
        /usr/lib/libnetsnmp*.a /usr/lib/libnetsnmp*.la \
        /usr/lib64/libnetsnmp*.a /usr/lib64/libnetsnmp*.la

# Verify ssl and hashlib modules compiled cleanly for all Python versions
RUN for py in python3.11 python3.12 python3.13 python3.14 python3.15; do $py -c "import ssl, hashlib"; done

# Define the path for the virtual environment
ENV VENV_PATH=/opt/venv

# Create the virtual environment using Python 3.14
RUN python3.14 -m venv $VENV_PATH

# Activate the virtual environment by adding its bin directory to the PATH.
# All subsequent RUN, CMD, and ENTRYPOINT instructions will use this venv.
ENV PATH="$VENV_PATH/bin:$PATH"

# Install Python requirements for project and tests inside the virtualenv
COPY requirements.txt /tmp/requirements.txt
COPY python_tests/requirements.txt /tmp/python_tests_requirements.txt
RUN pip install --no-cache-dir --upgrade pip && \
    pip install --no-cache-dir -r /tmp/requirements.txt && \
    pip install --no-cache-dir -r /tmp/python_tests_requirements.txt && \
    rm -f /tmp/requirements.txt /tmp/python_tests_requirements.txt

# Copy common DockerEntry.sh script
COPY docker/DockerEntry.sh /usr/local/bin/DockerEntry.sh
RUN chmod +x /usr/local/bin/DockerEntry.sh
