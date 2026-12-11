# syntax=docker/dockerfile:1
# Use Rocky Linux 9 as the base image
FROM rockylinux:9

# Define Python versions - the project supports 5 versions (latest + 4 older supported)
ARG PYTHON_MAX_VERSION=3.15.2
ARG PYTHON_MIN_2_VERSION=3.14.10
ARG PYTHON_MIN_1_VERSION=3.13.18
ARG PYTHON_MIN_0_VERSION=3.12.16
ARG PYTHON_MIN_VERSION=3.11.18

# Update system, install essential tools, and configure repositories in one layer
RUN dnf update -y && \
    dnf install -y findutils dnf-plugins-core epel-release && \
    dnf config-manager --set-enabled crb

# Install gcc-toolset-13 (GCC 13.x, g++ 13.x) and dependencies from requirements file
COPY docker/rockylinux9_netsnmp_5.10/dnf-requirements.txt /tmp/dnf-requirements.txt
RUN dnf install -y gcc-toolset-13-gcc gcc-toolset-13-gcc-c++ gcc-toolset-13-binutils && \
    xargs dnf install -y < /tmp/dnf-requirements.txt && \
    dnf debuginfo-install -y python3 && \
    dnf clean all && \
    rm -rf /var/cache/dnf /tmp/dnf-requirements.txt

# Set gcc-toolset-13 PATH persistently for non-login shells
ENV PATH="/opt/rh/gcc-toolset-13/root/usr/bin:$PATH"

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

# Install uv and pre-built Python versions (replaces source builds for smaller images and faster builds)
COPY --from=ghcr.io/astral-sh/uv:0.13.10 /uv /usr/local/bin/uv
ENV UV_PYTHON_INSTALL_DIR=/opt/uv/python
RUN UV_CACHE_DIR=/tmp/uv-cache \
    uv python install "${PYTHON_MIN_VERSION}" "${PYTHON_MIN_0_VERSION}" "${PYTHON_MIN_1_VERSION}" "${PYTHON_MIN_2_VERSION}" "${PYTHON_MAX_VERSION}" && \
    for ver in "${PYTHON_MIN_VERSION}" "${PYTHON_MIN_0_VERSION}" "${PYTHON_MIN_1_VERSION}" "${PYTHON_MIN_2_VERSION}" "${PYTHON_MAX_VERSION}"; do \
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

# Create the pkg-config file for net-snmp (built from source above)
RUN LIBS=$(net-snmp-config --libs | sed 's/[[:space:]]-lcrypto//g') && \
    CFLAGS=$(net-snmp-config --cflags | sed -e 's/[[:space:]]-Werror=declaration-after-statement//g' -e 's/[[:space:]]-Wstrict-prototypes//g') && \
    VERSION=$(net-snmp-config --version) && \
    mkdir -p /usr/lib64/pkgconfig && \
    echo 'prefix=/usr' > /usr/lib64/pkgconfig/netsnmp.pc && \
    echo 'exec_prefix=${prefix}' >> /usr/lib64/pkgconfig/netsnmp.pc && \
    echo 'libdir=${exec_prefix}/lib64' >> /usr/lib64/pkgconfig/netsnmp.pc && \
    echo 'includedir=${prefix}/include' >> /usr/lib64/pkgconfig/netsnmp.pc && \
    echo '' >> /usr/lib64/pkgconfig/netsnmp.pc && \
    echo 'Name: netsnmp' >> /usr/lib64/pkgconfig/netsnmp.pc && \
    echo 'Description: A collection of libraries for SNMP applications.' >> /usr/lib64/pkgconfig/netsnmp.pc && \
    echo "Version: ${VERSION}" >> /usr/lib64/pkgconfig/netsnmp.pc && \
    echo "Libs: ${LIBS}" >> /usr/lib64/pkgconfig/netsnmp.pc && \
    echo "Cflags: ${CFLAGS}" >> /usr/lib64/pkgconfig/netsnmp.pc

# Define the path for the virtual environment
ENV VENV_PATH=/opt/venv

# Create the virtual environment using Python 3.14
RUN python3.14 -m venv $VENV_PATH

# Activate the virtual environment by adding its bin directory to the PATH.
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
