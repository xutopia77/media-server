#!/bin/bash

set -e

SCRIPT_DIR=$(cd $(dirname $0); pwd)
THIRD_DIR=${SCRIPT_DIR}
TMP_DIR=${THIRD_DIR}/tmp_3rd
GIT_REPO="http://localhost:13000/xutopia/media_server_3rd.git"

REQUIRED_FILES=(
    "ffmpeg-4.1.11.tar.gz"
    "libflv.tar.gz"
    "libsdptransform.tar.gz"
    "zlib-1.3.tar.gz"
    "bzip2-1.0.8.tar.gz"
    "googletest-1.17.0.tar.gz"
    "libmpeg.tar.gz"
    "libsrtp.tar.gz"
    "openssl-1.1.1.tar.gz"
    "fdk-aac-0.1.6.tar.gz"
    "libuv.tar.gz"
    "opus-1.3.1.tar.gz"
    "x264-master.tar.gz"
)

echo "=========================================="
echo "Pull Third-Party Libraries"
echo "=========================================="
echo "Script directory: ${THIRD_DIR}"
echo "Temp directory: ${TMP_DIR}"
echo "Git repository: ${GIT_REPO}"
echo "=========================================="

cleanup() {
    if [ -d "${TMP_DIR}" ]; then
        echo "Cleaning up temp directory..."
        rm -rf "${TMP_DIR}"
    fi
}

trap cleanup EXIT

if [ -d "${TMP_DIR}" ]; then
    echo "Removing existing tmp_3rd directory..."
    rm -rf "${TMP_DIR}"
fi

echo "Creating tmp_3rd directory..."
mkdir -p "${TMP_DIR}"

echo "Cloning repository..."
cd "${TMP_DIR}"
git clone "${GIT_REPO}" .

CLONED_DIR="${TMP_DIR}"
if [ -d "${CLONED_DIR}/media_server_3rd" ]; then
    CLONED_DIR="${CLONED_DIR}/media_server_3rd"
fi

echo "Checking and copying required files..."
echo "=========================================="

MISSING_FILES=()
FOUND_FILES=()
NOT_FOUND_FILES=()

for file in "${REQUIRED_FILES[@]}"; do
    target_path="${THIRD_DIR}/${file}"
    
    if [ -f "${target_path}" ]; then
        echo "[EXISTS] ${file}"
        FOUND_FILES+=("${file}")
    else
        echo "[MISSING] ${file}"
        MISSING_FILES+=("${file}")
        
        found_in_clone=""
        for search_dir in "${CLONED_DIR}" "${CLONED_DIR}"/*; do
            if [ -d "${search_dir}" ]; then
                found_file=$(find "${search_dir}" -name "${file}" -type f 2>/dev/null | head -n 1)
                if [ -n "${found_file}" ]; then
                    found_in_clone="${found_file}"
                    break
                fi
            fi
        done
        
        if [ -n "${found_in_clone}" ]; then
            echo "  -> Found in clone: ${found_in_clone}"
            echo "  -> Moving to: ${target_path}"
            mv "${found_in_clone}" "${target_path}"
            FOUND_FILES+=("${file}")
        else
            echo "  -> NOT FOUND in clone repository"
            NOT_FOUND_FILES+=("${file}")
        fi
    fi
done

echo "=========================================="
echo "Summary"
echo "=========================================="
echo "Files already present: $((${#FOUND_FILES[@]} - ${#MISSING_FILES[@]} + ${#NOT_FOUND_FILES[@]}))"
echo "Files copied from clone: $((${#MISSING_FILES[@]} - ${#NOT_FOUND_FILES[@]}))"
echo "Files not found: ${#NOT_FOUND_FILES[@]}"

if [ ${#NOT_FOUND_FILES[@]} -gt 0 ]; then
    echo ""
    echo "Warning: The following files were not found:"
    for file in "${NOT_FOUND_FILES[@]}"; do
        echo "  - ${file}"
    done
fi

echo ""
echo "Done!"
