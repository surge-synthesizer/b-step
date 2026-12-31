#!/usr/bin/env bash

set -euo pipefail

SRC="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

usage() {
    cat <<EOT
Usage: bash install-to-home.sh [--uninstall]

Installs the B-Step plugins and standalone into your home directory.
Do not run it with sudo.

  --uninstall   remove what this script installs; your projects are kept
EOT
}

die() {
    echo "ERROR: $*" >&2
    exit 1
}

warn() {
    echo
    echo "WARNING: $*"
}

UNINSTALL=0
for arg in "$@"; do
    case "${arg}" in
    --uninstall) UNINSTALL=1 ;;
    -h | --help)
        usage
        exit 0
        ;;
    *)
        usage >&2
        exit 1
        ;;
    esac
done

[[ ${EUID} -ne 0 ]] || die "run this as yourself, not as root or with sudo"
[[ ${HOME:-} == /* && -d ${HOME} ]] || die "HOME is not set to your home directory"

ITEMS=("B-Step.vst3" "B-Step.clap" "B-Step.lv2" "B-Step")
DESTS=(
    "${HOME}/.vst3/B-Step.vst3"
    "${HOME}/.clap/B-Step.clap"
    "${HOME}/.lv2/B-Step.lv2"
    "${HOME}/.local/bin/B-Step"
)

if [[ ${UNINSTALL} -eq 1 ]]; then
    for dest in "${DESTS[@]}"; do
        if [[ -e ${dest} || -L ${dest} ]]; then
            rm -rf "${dest}"
            echo "Removed ${dest}"
        fi
    done
    echo
    echo "B-Step is uninstalled. Your own projects and settings were not touched."
    exit 0
fi

for item in "${ITEMS[@]}"; do
    [[ -e "${SRC}/${item}" ]] || die "'${item}' is not beside this script. Unzip the whole archive and run it from there."
done

ARCH="$(uname -m)"
[[ -d "${SRC}/B-Step.vst3/Contents/${ARCH}-linux" ]] ||
    die "this download is not for your CPU (${ARCH}): it has $(ls "${SRC}/B-Step.vst3/Contents")"

TEMPS=()
cleanup() {
    [[ ${#TEMPS[@]} -eq 0 ]] || rm -rf "${TEMPS[@]}"
}
trap cleanup EXIT

# stage everything first, so a full disk leaves the old install alone
STAGED=()
for i in "${!ITEMS[@]}"; do
    dir="$(dirname "${DESTS[i]}")"
    mkdir -p "${dir}"
    tmp="$(mktemp -d "${dir}/.b-step-install-XXXXXX")"
    TEMPS+=("${tmp}")
    cp -R "${SRC}/${ITEMS[i]}" "${tmp}/new"
    STAGED+=("${tmp}")
done

# some unzip tools drop the executable bit
chmod 0755 "${STAGED[3]}/new"

echo "Installing B-Step to your home directory"
for i in "${!DESTS[@]}"; do
    dest="${DESTS[i]}"
    tmp="${STAGED[i]}"
    # rename, never overwrite: a running host may have the old one mapped
    if [[ -e ${dest} || -L ${dest} ]]; then
        mv "${dest}" "${tmp}/old"
    fi
    if ! mv "${tmp}/new" "${dest}"; then
        [[ ! -e "${tmp}/old" && ! -L "${tmp}/old" ]] || mv "${tmp}/old" "${dest}"
        die "could not install ${dest}"
    fi
    echo "  ${dest}"
done

if command -v ldd >/dev/null; then
    MISSING="$(
        for f in "${HOME}/.local/bin/B-Step" "${HOME}/.clap/B-Step.clap" \
            "${HOME}/.vst3/B-Step.vst3/Contents/${ARCH}-linux/B-Step.so" \
            "${HOME}/.lv2/B-Step.lv2/libB-Step.so"; do
            ldd "${f}" 2>&1 | sed -n '/not found/s/^[[:space:]]*//p' || true
        done | sort -u
    )"
    if [[ -n ${MISSING} ]]; then
        warn "B-Step needs libraries your system does not have. Install them with your package manager:
${MISSING}"
    fi
fi

if [[ ":${PATH}:" != *":${HOME}/.local/bin:"* ]]; then
    warn "${HOME}/.local/bin is not on your PATH.
Start the standalone with its full path: ${HOME}/.local/bin/B-Step"
fi

echo
echo "Done. Rescan plugins in your DAW to pick up B-Step."
