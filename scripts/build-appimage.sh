#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${REPO_ROOT}/build-appimage"
APPDIR="${BUILD_DIR}/AppDir"
TOOLS_DIR="${BUILD_DIR}/tools"

# Extract version from CASTER_VERSION, git tag, or VERSION file fallback
FALLBACK_VER="$(cat "${REPO_ROOT}/VERSION" 2>/dev/null || echo "0.0.0")"
VERSION="${CASTER_VERSION:-}"
if [ -z "${VERSION}" ]; then
    if [ "${GITHUB_REF_TYPE:-}" = "tag" ] && [ -n "${GITHUB_REF_NAME:-}" ]; then
        VERSION="${GITHUB_REF_NAME#v}"
    else
        TAG_DESC="$(git describe --tags --always --dirty 2>/dev/null || echo "")"
        if [ -n "${TAG_DESC}" ]; then
            VERSION="${TAG_DESC#v}"
        else
            VERSION="${FALLBACK_VER}-dev"
        fi
    fi
fi
export VERSION

echo "Building CasterSoundboard AppImage version: ${VERSION}"

rm -rf "${APPDIR}" "${BUILD_DIR}/build"
mkdir -p "${BUILD_DIR}/build" "${APPDIR}" "${TOOLS_DIR}"

# 1. Configure, compile, and install into AppDir using CMake
pushd "${BUILD_DIR}/build" >/dev/null
cmake -B . -S "${REPO_ROOT}" \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_TESTING=OFF \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DCASTER_VERSION="${VERSION}"
cmake --build . -j"$(nproc)"
DESTDIR="${APPDIR}" cmake --install .
strip "${APPDIR}/usr/bin/CasterSoundboard" || true
popd >/dev/null

# 2. Download linuxdeploy and linuxdeploy-plugin-qt if not cached
LINUXDEPLOY="${TOOLS_DIR}/linuxdeploy-x86_64.AppImage"
LINUXDEPLOY_QT="${TOOLS_DIR}/linuxdeploy-plugin-qt-x86_64.AppImage"

if [ ! -x "${LINUXDEPLOY}" ]; then
    curl -fL -o "${LINUXDEPLOY}" \
        "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage"
    chmod +x "${LINUXDEPLOY}"
fi

if [ ! -x "${LINUXDEPLOY_QT}" ]; then
    curl -fL -o "${LINUXDEPLOY_QT}" \
        "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage"
    chmod +x "${LINUXDEPLOY_QT}"
fi

# 3. Optional: Bundle host ffmpeg CLI binary into AppDir for self-contained waveform extraction
if command -v ffmpeg >/dev/null 2>&1; then
    mkdir -p "${APPDIR}/usr/bin"
    cp -L "$(command -v ffmpeg)" "${APPDIR}/usr/bin/ffmpeg" 2>/dev/null || true
fi

# 4. Environment setup for linuxdeploy
QMAKE_BIN="$(command -v qmake6 || command -v qmake || true)"
QT_PLUGINS_DIR=""
QT_QML_DIR=""
if [ -n "${QMAKE_BIN}" ]; then
    export QMAKE="${QMAKE_BIN}"
    QT_PLUGINS_DIR="$("${QMAKE_BIN}" -query QT_INSTALL_PLUGINS 2>/dev/null || true)"
    QT_QML_DIR="$("${QMAKE_BIN}" -query QT_INSTALL_QML 2>/dev/null || true)"
fi

# Dynamically gather Wayland and offscreen platform plugins alongside default XCB
PLATFORM_PLUGINS=""
if [ -n "${QT_PLUGINS_DIR}" ] && [ -d "${QT_PLUGINS_DIR}/platforms" ]; then
    for plat in "${QT_PLUGINS_DIR}"/platforms/libqwayland*.so "${QT_PLUGINS_DIR}"/platforms/libqoffscreen.so; do
        if [ -f "${plat}" ]; then
            PLATFORM_PLUGINS="${PLATFORM_PLUGINS}${PLATFORM_PLUGINS:+;}$(basename "${plat}")"
        fi
    done
fi
if [ -n "${PLATFORM_PLUGINS}" ]; then
    export EXTRA_PLATFORM_PLUGINS="${PLATFORM_PLUGINS}"
fi

export PATH="${TOOLS_DIR}:${PATH}"
export APPIMAGE_EXTRACT_AND_RUN=1
export NO_STRIP=1
export LINUXDEPLOY_OUTPUT_VERSION="${VERSION}"
export QML_SOURCES_PATHS="${REPO_ROOT}/src/qml"
export EXTRA_QT_MODULES="wayland;multimedia;"

pushd "${REPO_ROOT}" >/dev/null
# Deploy Qt plugins, QML imports, and shared libraries
"${LINUXDEPLOY}" \
    --appdir "${APPDIR}" \
    --desktop-file "${APPDIR}/usr/share/applications/io.github.covarianttensor.CasterSoundboard.desktop" \
    --icon-file "${APPDIR}/usr/share/icons/hicolor/256x256/apps/io.github.covarianttensor.CasterSoundboard.png" \
    --plugin qt

# Ensure Wayland platform/integration plugins and critical QML modules are never omitted
DEPLOY_EXTRA_BINS=()

if [ -n "${QT_PLUGINS_DIR}" ]; then
    if [ -d "${QT_PLUGINS_DIR}/platforms" ]; then
        mkdir -p "${APPDIR}/usr/plugins/platforms"
        for plat in "${QT_PLUGINS_DIR}"/platforms/libqwayland*.so "${QT_PLUGINS_DIR}"/platforms/libqoffscreen.so; do
            if [ -f "${plat}" ]; then
                dst="${APPDIR}/usr/plugins/platforms/$(basename "${plat}")"
                if [ ! -f "${dst}" ]; then
                    echo "Backfilling Qt platform plugin: $(basename "${plat}")"
                    cp -L "${plat}" "${dst}"
                    DEPLOY_EXTRA_BINS+=(--deploy-deps-only "${dst}")
                fi
            fi
        done
    fi

    if [ -f "${QT_PLUGINS_DIR}/platformthemes/libqxdgdesktopportal.so" ]; then
        mkdir -p "${APPDIR}/usr/plugins/platformthemes"
        dst="${APPDIR}/usr/plugins/platformthemes/libqxdgdesktopportal.so"
        if [ ! -f "${dst}" ]; then
            echo "Backfilling Qt platform theme plugin: libqxdgdesktopportal.so"
            cp -L "${QT_PLUGINS_DIR}/platformthemes/libqxdgdesktopportal.so" "${dst}"
            DEPLOY_EXTRA_BINS+=(--deploy-deps-only "${dst}")
        fi
    fi

    for plugin_dir in \
        wayland-decoration-client \
        wayland-graphics-integration-client \
        wayland-shell-integration \
        multimedia \
        tls
    do
        if [ -d "${QT_PLUGINS_DIR}/${plugin_dir}" ]; then
            mkdir -p "${APPDIR}/usr/plugins/${plugin_dir}"
            for so in "${QT_PLUGINS_DIR}/${plugin_dir}"/*.so; do
                [ -f "${so}" ] || continue
                [ "$(basename "${so}")" = "libgstreamermediaplugin.so" ] && continue
                dst="${APPDIR}/usr/plugins/${plugin_dir}/$(basename "${so}")"
                if [ ! -f "${dst}" ]; then
                    echo "Backfilling Qt plugin: ${plugin_dir}/$(basename "${so}")"
                    cp -L "${so}" "${dst}"
                    DEPLOY_EXTRA_BINS+=(--deploy-deps-only "${dst}")
                fi
            done
        fi
    done
fi

if [ -n "${QT_QML_DIR}" ]; then
    for qml_mod in \
        QtQml \
        QtQml/WorkerScript \
        QtQml/Models \
        Qt/labs/folderlistmodel \
        QtCore \
        QtQuick \
        QtQuick/Window \
        QtQuick/Shapes \
        QtQuick/Controls \
        QtQuick/Layouts \
        QtQuick/Dialogs \
        QtQuick/Templates \
        QtMultimedia
    do
        src_mod="${QT_QML_DIR}/${qml_mod}"
        dst_mod="${APPDIR}/usr/qml/${qml_mod}"
        if [ -d "${src_mod}" ] && [ ! -e "${dst_mod}/qmldir" ]; then
            echo "Backfilling QML module: ${qml_mod}"
            mkdir -p "$(dirname "${dst_mod}")"
            cp -rL "${src_mod}" "${dst_mod}"
            while IFS= read -r -d '' qml_so; do
                DEPLOY_EXTRA_BINS+=(--deploy-deps-only "${qml_so}")
            done < <(find "${dst_mod}" -type f -name '*.so' -print0)
        fi
    done
fi

if [ ${#DEPLOY_EXTRA_BINS[@]} -gt 0 ]; then
    "${LINUXDEPLOY}" --appdir "${APPDIR}" "${DEPLOY_EXTRA_BINS[@]}"
fi

# Verify mandatory Qt plugins & QML modules exist in AppDir before packaging
if ! ls "${APPDIR}/usr/plugins/platforms"/libqwayland*.so >/dev/null 2>&1; then
    echo "Error: Wayland platform plugin (libqwayland*.so) missing from AppDir!" >&2
    exit 1
fi
if [ ! -e "${APPDIR}/usr/qml/QtQml/WorkerScript/qmldir" ]; then
    echo "Error: QtQml/WorkerScript QML module missing from AppDir!" >&2
    exit 1
fi
if [ ! -e "${APPDIR}/usr/qml/Qt/labs/folderlistmodel/qmldir" ]; then
    echo "Error: Qt/labs/folderlistmodel QML module missing from AppDir!" >&2
    exit 1
fi
if [ ! -e "${APPDIR}/usr/qml/QtQuick/Shapes/qmldir" ]; then
    echo "Error: QtQuick/Shapes QML module missing from AppDir!" >&2
    exit 1
fi

# Clean up broken GStreamer plugin so QtMultimedia reliably uses bundled FFmpeg
rm -f "${APPDIR}/usr/plugins/multimedia/libgstreamermediaplugin.so"
rm -f "${APPDIR}/usr/lib/libgst"*

# Ensure .DirIcon exists as a valid file/symlink to satisfy appimagetool
if [ -f "${APPDIR}/usr/share/icons/hicolor/256x256/apps/io.github.covarianttensor.CasterSoundboard.png" ]; then
    cp -fL "${APPDIR}/usr/share/icons/hicolor/256x256/apps/io.github.covarianttensor.CasterSoundboard.png" "${APPDIR}/.DirIcon"
fi

# Generate final AppImage inside BUILD_DIR so stale .AppImage files in REPO_ROOT cannot interfere
rm -f "${BUILD_DIR}"/*.AppImage
pushd "${BUILD_DIR}" >/dev/null
"${LINUXDEPLOY}" \
    --appdir "${APPDIR}" \
    --output appimage

# Normalize output filename safely without pipefail issues
shopt -s nullglob
appimages=( *Caster*Soundboard*.AppImage CasterSoundboard*.AppImage )
shopt -u nullglob

if [ ${#appimages[@]} -gt 0 ]; then
    GENERATED_APPIMAGE="${appimages[0]}"
    TARGET_APPIMAGE="${REPO_ROOT}/CasterSoundboard-${VERSION}-x86_64.AppImage"
    mv -f "${GENERATED_APPIMAGE}" "${TARGET_APPIMAGE}"
    chmod +x "${TARGET_APPIMAGE}"
    echo "AppImage created: CasterSoundboard-${VERSION}-x86_64.AppImage"
    popd >/dev/null

    # Headless smoke test to guarantee QML imports, dialogs, and Qt platform plugins load cleanly
    SMOKE_PNG="${BUILD_DIR}/appimage_smoke.png"
    SMOKE_DRAWER_PNG="${BUILD_DIR}/appimage_smoke_drawer.png"
    rm -f "${SMOKE_PNG}" "${SMOKE_DRAWER_PNG}"
    echo "Running AppImage headless smoke test..."
    QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software APPIMAGE_EXTRACT_AND_RUN=1 "${TARGET_APPIMAGE}" -s "${SMOKE_PNG}"
    QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software APPIMAGE_EXTRACT_AND_RUN=1 "${TARGET_APPIMAGE}" --open-drawer -s "${SMOKE_DRAWER_PNG}"
    if [ ! -s "${SMOKE_PNG}" ] || [ ! -s "${SMOKE_DRAWER_PNG}" ]; then
        echo "Error: AppImage smoke test did not produce non-empty screenshots!" >&2
        exit 1
    fi
    rm -f "${SMOKE_PNG}" "${SMOKE_DRAWER_PNG}"
    echo "AppImage smoke test passed!"
else
    popd >/dev/null
    echo "Error: AppImage file was not generated" >&2
    exit 1
fi
popd >/dev/null
