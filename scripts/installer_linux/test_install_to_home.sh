#!/usr/bin/env bash

# usage: test_install_to_home.sh path/to/b-step-Linux.zip

set -euo pipefail

ZIP="$1"
WORK="$(mktemp -d)"
trap 'rm -rf "${WORK}"' EXIT

fail() {
    echo "FAIL: $*" >&2
    exit 1
}

unzip -q "${ZIP}" -d "${WORK}/un zipped"
SCRIPT="$(find "${WORK}/un zipped" -name install-to-home.sh)"
[[ -x ${SCRIPT} ]] || fail "no executable install-to-home.sh in the zip"
PRODUCTS="$(dirname "${SCRIPT}")"

same() {
    diff -r "$1" "$2" || fail "$2 does not match the zip"
}

check_installed() {
    same "${PRODUCTS}/B-Step.vst3" "${HOME}/.vst3/B-Step.vst3"
    same "${PRODUCTS}/B-Step.clap" "${HOME}/.clap/B-Step.clap"
    same "${PRODUCTS}/B-Step.lv2" "${HOME}/.lv2/B-Step.lv2"
    same "${PRODUCTS}/B-Step" "${HOME}/.local/bin/B-Step"
    [[ -x "${HOME}/.local/bin/B-Step" ]] || fail "standalone is not executable"
    [[ -z "$(find "${WORK}" -name '.b-step-install-*')" ]] || fail "temporary files left behind"
}

new_home() {
    export HOME="${WORK}/homes/$1"
    mkdir -p "${HOME}/Documents/Surge Synth Team/B-Step/projects"
    touch "${HOME}/Documents/Surge Synth Team/B-Step/projects/mine.b2proj"
}

echo "== install, upgrade, uninstall"
new_home "a user"
"${SCRIPT}"
check_installed
touch "${HOME}/.vst3/B-Step.vst3/stale"
"${SCRIPT}"
check_installed
"${SCRIPT}" --uninstall
left="$(find "${WORK}/homes" ! -type d ! -name mine.b2proj)"
[[ -z ${left} ]] || fail "uninstall left ${left}"
[[ -e "${HOME}/Documents/Surge Synth Team/B-Step/projects/mine.b2proj" ]] || fail "user project was removed"

echo "== an incomplete zip changes nothing"
new_home incomplete
mv "${PRODUCTS}/B-Step.lv2" "${WORK}/aside"
if "${SCRIPT}"; then
    fail "installed from an incomplete zip"
fi
[[ ! -e "${HOME}/.vst3" ]] || fail "a failed install changed the home directory"

echo "PASS"
