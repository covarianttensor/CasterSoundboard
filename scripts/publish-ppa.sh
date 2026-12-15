#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
DISTRO="${1:-noble}"
REVISION="${2:-1}"
GPG_KEY_ID="${GPG_KEY_ID:-94D7A09D038C770677F7610930187CC970FC46B8}"
PPA_TARGET="${PPA_TARGET:-ppa:covarianttensor/castersoundboard}"

# Extract version from VERSION file, git tag, or fallback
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
            VERSION="${FALLBACK_VER}"
        fi
    fi
fi
# Clean numeric version for debian upstream (e.g. 2.1.2)
DEB_UPSTREAM_VER="$(echo "${VERSION}" | sed -E 's/^([0-9]+\.[0-9]+\.[0-9]+).*/\1/')"
DEB_VERSION="${DEB_UPSTREAM_VER}-0ubuntu1~${DISTRO}${REVISION}"

echo "=========================================="
echo "Publishing to Ubuntu PPA: ${PPA_TARGET}"
echo "Upstream Version: ${DEB_UPSTREAM_VER}"
echo "Debian Version:   ${DEB_VERSION}"
echo "Target Suite:     ${DISTRO}"
echo "Revision:         ${REVISION}"
echo "GPG Key:          ${GPG_KEY_ID}"
echo "=========================================="

export DEBEMAIL="covarianttensor@gmail.com"
export DEBFULLNAME="Oscar Cerna-Mandujano"

cd "${REPO_ROOT}"

# Obtain upstream orig tarball:
# Reuse an existing orig.tar.gz if already staged (critical when publishing multiple Ubuntu suites
# in one run so Launchpad sees the exact same SHA256 across noble & resolute).
# For revisions > 1, download the exact orig.tar.gz from Launchpad to guarantee matching checksum.
# For revision 1, generate deterministically with gzip -n (no embedded timestamp).
ORIG_TARBALL="../castersoundboard_${DEB_UPSTREAM_VER}.orig.tar.gz"
PPA_ORIG_URL="https://launchpad.net/~covarianttensor/+archive/ubuntu/castersoundboard/+sourcefiles/castersoundboard/${DEB_UPSTREAM_VER}-0ubuntu1~${DISTRO}1/castersoundboard_${DEB_UPSTREAM_VER}.orig.tar.gz"
PPA_NOBLE_ORIG_URL="https://launchpad.net/~covarianttensor/+archive/ubuntu/castersoundboard/+sourcefiles/castersoundboard/${DEB_UPSTREAM_VER}-0ubuntu1~noble1/castersoundboard_${DEB_UPSTREAM_VER}.orig.tar.gz"

if [ -f "${ORIG_TARBALL}" ]; then
    echo "Reusing existing upstream orig tarball: ${ORIG_TARBALL}"
elif [ "${REVISION}" -gt 1 ] 2>/dev/null; then
    echo "Revision > 1 detected. Downloading matching orig tarball from Launchpad PPA..."
    if curl -sLf -o "${ORIG_TARBALL}" "${PPA_ORIG_URL}" || curl -sLf -o "${ORIG_TARBALL}" "${PPA_NOBLE_ORIG_URL}"; then
        echo "Successfully downloaded matching orig tarball from Launchpad."
        echo "Extracting orig tarball to guarantee identical upstream files..."
        tar --strip-components=1 -xzf "${ORIG_TARBALL}" --exclude="debian" --exclude="debian/*"
    else
        rm -f "${ORIG_TARBALL}"
        echo "Warning: Could not download orig tarball from Launchpad, falling back to git archive."
        TAG_REF="v${DEB_UPSTREAM_VER}"
        if ! git rev-parse -q --verify "${TAG_REF}" >/dev/null; then
            TAG_REF="HEAD"
        fi
        git archive --format=tar --prefix="castersoundboard-${DEB_UPSTREAM_VER}/" "${TAG_REF}" | gzip -n > "${ORIG_TARBALL}"
    fi
else
    # Check if another suite (e.g. noble) already uploaded this upstream version's orig tarball
    if curl -sLf -o "${ORIG_TARBALL}" "${PPA_NOBLE_ORIG_URL}"; then
        echo "Downloaded existing orig tarball from Launchpad PPA to match checksum across suites."
        echo "Extracting orig tarball to guarantee identical upstream files..."
        tar --strip-components=1 -xzf "${ORIG_TARBALL}" --exclude="debian" --exclude="debian/*"
    else
        rm -f "${ORIG_TARBALL}"
        echo "Creating deterministic upstream source tarball from tag v${DEB_UPSTREAM_VER}..."
        TAG_REF="v${DEB_UPSTREAM_VER}"
        if ! git rev-parse -q --verify "${TAG_REF}" >/dev/null; then
            TAG_REF="HEAD"
        fi
        git archive --format=tar --prefix="castersoundboard-${DEB_UPSTREAM_VER}/" "${TAG_REF}" | gzip -n > "${ORIG_TARBALL}"
    fi
fi

# Update changelog
cat <<EOF > debian/changelog
castersoundboard (${DEB_VERSION}) ${DISTRO}; urgency=medium

  * Release v${DEB_UPSTREAM_VER} for Ubuntu (${DISTRO}).

 -- ${DEBFULLNAME} <${DEBEMAIL}>  $(date -R)
EOF

# For revision 1, include orig tarball (-sa); for subsequent revisions, omit orig tarball (-sd)
SOURCE_FLAG="-sa"
if [ "${REVISION}" -gt 1 ] 2>/dev/null; then
    SOURCE_FLAG="-sd"
fi

# Build signed source package (-d skips build-deps check for source-only package)
echo "Building and signing source package..."
DEBUILD_FLAGS=("-S" "${SOURCE_FLAG}" "-d" "-k${GPG_KEY_ID}" "-i^(\.git|\.github|scripts|build.*)")
if [ -n "${GPG_PASSPHRASE:-}" ]; then
    debuild "${DEBUILD_FLAGS[@]}" -p"gpg --batch --no-tty --passphrase ${GPG_PASSPHRASE} --pinentry-mode loopback"
else
    debuild "${DEBUILD_FLAGS[@]}"
fi

# Upload to Launchpad (retry on transient FTP errors such as 550)
CHANGES_FILE="../castersoundboard_${DEB_VERSION}_source.changes"
echo "Uploading ${CHANGES_FILE} to ${PPA_TARGET}..."
MAX_ATTEMPTS=4
UPLOAD_OK=0
for attempt in $(seq 1 "${MAX_ATTEMPTS}"); do
    DPUT_ARGS=()
    if [ "${attempt}" -gt 1 ]; then
        DPUT_ARGS+=("-f")
    fi
    DPUT_ARGS+=("${PPA_TARGET}" "${CHANGES_FILE}")
    if dput "${DPUT_ARGS[@]}"; then
        UPLOAD_OK=1
        break
    fi
    if [ "${attempt}" -lt "${MAX_ATTEMPTS}" ]; then
        BACKOFF=$((15 * attempt))
        echo "dput attempt ${attempt}/${MAX_ATTEMPTS} failed; retrying in ${BACKOFF}s..." >&2
        sleep "${BACKOFF}"
    fi
done

if [ "${UPLOAD_OK}" -ne 1 ]; then
    echo "Error: dput upload failed after ${MAX_ATTEMPTS} attempts." >&2
    exit 1
fi

echo "Successfully submitted to Launchpad PPA: ${PPA_TARGET}"
