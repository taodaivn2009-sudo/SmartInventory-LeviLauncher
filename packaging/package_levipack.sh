#!/usr/bin/env bash
set -euo pipefail

BUILD_DIR="${1:-build-android}"
DIST_DIR="${2:-dist}"
VERSION="${3:-1.0.0}"
MC_VERSION="1.26.71.1"
ARCH="arm64"

SO_PATH="${BUILD_DIR}/smart_inventory/libSmartInventory.so"
STAGE_DIR="${BUILD_DIR}/smart_inventory"

if [[ ! -f "${SO_PATH}" ]]; then
    echo "ERROR: Native library not found at ${SO_PATH}" >&2
    exit 1
fi

echo "==> Verifying ELF architecture (AArch64) and libpreloader.so dependency..."
if command -v readelf >/dev/null 2>&1; then
    readelf -h "${SO_PATH}" | grep -E "AArch64|ARM aarch64" >/dev/null
    readelf -d "${SO_PATH}" | grep -F "[libpreloader.so]" >/dev/null
    echo "    ELF AArch64 and libpreloader.so verified."
else
    echo "    WARNING: readelf not found; skipping ELF verification."
fi

echo "==> Validating manifest.json and config.json..."
python3 -m json.tool "${STAGE_DIR}/manifest.json" >/dev/null
python3 -m json.tool "${STAGE_DIR}/config/config.json" >/dev/null

mkdir -p "${DIST_DIR}"

PACK_NAME="SmartInventory.levipack"
VERSIONED_PACK="SmartInventory-v${VERSION}-MC${MC_VERSION}-${ARCH}.levipack"

echo "==> Creating LeviPack archive..."
(cd "${BUILD_DIR}" && rm -f "${PACK_NAME}" && zip -rq "${PACK_NAME}" smart_inventory)

cp "${SO_PATH}" "${DIST_DIR}/libSmartInventory.so"
cp "${BUILD_DIR}/${PACK_NAME}" "${DIST_DIR}/${PACK_NAME}"
cp "${BUILD_DIR}/${PACK_NAME}" "${DIST_DIR}/${VERSIONED_PACK}"

echo "==> Verifying archive integrity..."
unzip -t "${DIST_DIR}/${PACK_NAME}" >/dev/null

echo "==> Generating SHA256 checksums..."
(cd "${DIST_DIR}" && sha256sum "${PACK_NAME}" "${VERSIONED_PACK}" libSmartInventory.so > "${PACK_NAME}.sha256")

COMMIT_SHA="$(git rev-parse --short HEAD 2>/dev/null || echo 'unknown')"
BUILD_TIME="$(date -u +%Y-%m-%dT%H:%M:%SZ)"
SO_SHA256="$(sha256sum "${DIST_DIR}/libSmartInventory.so" | awk '{print $1}')"
PACK_SHA256="$(sha256sum "${DIST_DIR}/${PACK_NAME}" | awk '{print $1}')"

cat > "${DIST_DIR}/build-info.json" <<EOF
{
  "name": "Smart Inventory",
  "version": "${VERSION}",
  "minecraft_version": "${MC_VERSION}",
  "architecture": "arm64-v8a",
  "library": "libSmartInventory.so",
  "package": "${PACK_NAME}",
  "versioned_package": "${VERSIONED_PACK}",
  "git_commit": "${COMMIT_SHA}",
  "built_at_utc": "${BUILD_TIME}",
  "sha256": {
    "libSmartInventory.so": "${SO_SHA256}",
    "SmartInventory.levipack": "${PACK_SHA256}"
  }
}
EOF

echo "==> Packaging complete:"
ls -lh "${DIST_DIR}"
