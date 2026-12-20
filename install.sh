#!/usr/bin/env bash
set -euo pipefail

REPO="abiiranathan/hmis"
INSTALL_DIR="${1:-${INSTALL_DIR:-/usr/local/bin}}"
COMMAND_NAME="hmis"

info() {
    printf '%s\n' "$*"
}

fail() {
    printf 'Error: %s\n' "$*" >&2
    exit 1
}

command -v curl >/dev/null 2>&1 || fail "curl is required but was not found."
command -v tar >/dev/null 2>&1 || fail "tar is required but was not found."

latest_url="$(curl -fsSIL -o /dev/null -w '%{url_effective}' \
    "https://github.com/${REPO}/releases/latest")" ||
    fail "Unable to determine the latest HMIS release."

tag="${latest_url##*/}"
version="${tag#v}"
if [ -z "$tag" ] || [ -z "$version" ] || [ "$tag" = "$latest_url" ]; then
    fail "Unable to determine the latest HMIS release tag."
fi

archive="HMIS_${version}_Linux_x64.tar.gz"
download_url="https://github.com/${REPO}/releases/download/${tag}/${archive}"

tmp_dir="$(mktemp -d)"
trap 'rm -rf "${tmp_dir}"' EXIT

info "Downloading HMIS ${version} from ${download_url}"
curl -fL --retry 3 --retry-delay 2 -o "${tmp_dir}/${archive}" "${download_url}" ||
    fail "Failed to download ${archive}."

tar -xzf "${tmp_dir}/${archive}" -C "${tmp_dir}" ||
    fail "Failed to extract ${archive}."

appimage="$(find "${tmp_dir}" -maxdepth 2 -type f -name '*.AppImage' -print -quit)"
[ -n "$appimage" ] || fail "No AppImage found in ${archive}."
chmod 0755 "$appimage"

target="${INSTALL_DIR%/}/${COMMAND_NAME}"
if [ -d "$INSTALL_DIR" ] && [ -w "$INSTALL_DIR" ]; then
    install -m 0755 "$appimage" "$target"
elif [ ! -e "$INSTALL_DIR" ] && [ -w "$(dirname "$INSTALL_DIR")" ]; then
    install -d "$INSTALL_DIR"
    install -m 0755 "$appimage" "$target"
else
    command -v sudo >/dev/null 2>&1 || fail "sudo is required to install into ${INSTALL_DIR}."
    sudo install -d "$INSTALL_DIR"
    sudo install -m 0755 "$appimage" "$target"
fi

info "Installed HMIS ${version} to ${target}"
case ":${PATH}:" in
    *":${INSTALL_DIR}:"* | *":${INSTALL_DIR%/}:"*) ;;
    *) info "Note: ${INSTALL_DIR} is not currently in your PATH; add it to run '${COMMAND_NAME}'." ;;
esac
