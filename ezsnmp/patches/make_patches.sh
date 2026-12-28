#!/bin/bash

# --- Script to create patch files for Net-SNMP applications ---
# Usage:
#   ./make_patches.sh <version> [<version> ...]
# Example:
#   ./make_patches.sh 5.10
#   ./make_patches.sh 5.10 5.11
# ---------------------------------------------------------------

# 1. Validate that at least one version number was provided
if [[ $# -eq 0 ]]; then
    echo "Error: No version specified." >&2
    echo "Usage: $0 <net-snmp-version> [<net-snmp-version> ...]" >&2
    echo "Net-SNMP 5.10 or newer is supported." >&2
    exit 1
fi

for VERSION in "$@"; do
    if [[ ! "$VERSION" =~ ^([0-9]+)\.([0-9]+)(\.([0-9]+))?$ ]]; then
        echo "Error: Invalid Net-SNMP version '$VERSION'." >&2
        exit 1
    fi
    MAJOR=$((10#${BASH_REMATCH[1]}))
    MINOR=$((10#${BASH_REMATCH[2]}))
    if (( MAJOR < 5 || (MAJOR == 5 && MINOR < 10) )); then
        echo "Error: Net-SNMP 5.10 or newer is supported." >&2
        exit 1
    fi
done

# 2. Loop over all provided versions
for VERSION in "$@"; do
    # Assumes the original source code is in a folder like 'net-snmp-5.10'
    SOURCE_DIR="./net-snmp-${VERSION}"
    TARGET_DIR="./master_src" # The directory with your modified C++ files

    # Check if the source directory actually exists
    if [[ ! -d "$SOURCE_DIR" ]]; then
        echo "Error: Source directory not found: ${SOURCE_DIR}" >&2
        echo "Please ensure the Net-SNMP source code for version ${VERSION} is in that folder." >&2
        continue
    fi

    # 3. List of tools to create patches for
    tools=(
        "snmpwalk"
        "snmpget"
        "snmpset"
        "snmptrap"
        "snmpbulkwalk"
        "snmpbulkget"
        "snmpgetnext"
        "snmpdf"
        "snmpstatus"
        "snmptable"
        "snmptranslate"
        "snmpusm"
        "encode_keychange"
        "snmpvacm"
        "snmpping"
        "snmpps"
        "snmpdelta"
        "snmpnetstat"
    )

    # 4. Loop through the tools and generate a versioned patch file for each
    echo "Generating patches for Net-SNMP version ${VERSION}..."

    for tool in "${tools[@]}"; do
        if [[ -f "${SOURCE_DIR}/apps/${tool}.c" ]]; then
            source_file="${SOURCE_DIR}/apps/${tool}.c"
            source_label="apps/${tool}.c"
        elif [[ -f "${SOURCE_DIR}/apps/${tool}/main.c" ]]; then
            source_file="${SOURCE_DIR}/apps/${tool}/main.c"
            source_label="apps/${tool}/main.c"
        else
            source_file="${SOURCE_DIR}/apps/${tool}.c"
            source_label="apps/${tool}.c"
        fi
        target_file="${TARGET_DIR}/${tool}.cpp"
        patch_file="${tool}-${VERSION}.patch"
        echo "source_file: ${source_file} ..."
        echo "target_file: ${target_file} ..."
        echo "patch_file: ${patch_file} ..."

        # Check that both the original and your modified file exist before diffing
        if [[ -f "$source_file" && -f "$target_file" ]]; then
            echo "  -> Creating ${patch_file}"
            mkdir -p "net-snmp-${VERSION}-patches"
            # Use --label to create headers compatible with the apply_patches.sh script (-p2)
            diff -aurw \
                --label "a/net-snmp-${VERSION}/${source_label}" \
                --label "b/net-snmp-${VERSION}/apps/${tool}.cpp" \
                "${source_file}" \
                "${target_file}" > "net-snmp-${VERSION}-patches/${patch_file}"
        else
            echo "  -- Skipping ${tool}: One or both files not found." >&2
        fi
    done

    echo "Done for version ${VERSION}."
done

echo "All done."