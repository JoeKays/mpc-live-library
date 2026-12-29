#!/bin/sh
# sh package.sh <version>: builds the add-in and makes the zip for the OpenMPC catalog in dist/.
# MPC_VST = a checkout of open-mpc/mpc-vst-plugins, MPC_PLUGIN_SDK = one of mpc-plugin-builder-sdk (or NO_BUILD=1).
set -e
cd "$(dirname "$0")"
V=${1:?version}; : "${MPC_VST:?a checkout of open-mpc/mpc-vst-plugins}"
grep -q "^ADDIN_VERSION=$V\$" addin.manifest || { echo "error: addin.manifest has another version than $V" >&2; exit 1; }
[ -n "$NO_BUILD" ] || python3 build.py
rm -rf dist package; mkdir package
cp addin.manifest LICENSE build/live-library.so package/
python3 "$MPC_VST/tools/release_addin.py" --dir package --version "$V" --repo JoeKays/mpc-live-library --license MIT -o dist \
    --about "For controller scripts: routing, meters, clips, Q-Link mode and files, which the script API of the MPC does not offer." \
    --requires "An MPC with 64-bit software (Gen2); tested on the MPC Live III with MPC OS 3.11"
python3 "$MPC_VST/tools/catalog_check.py" dist/*.zip --catalog --expect-id live-library --expect-repo JoeKays/mpc-live-library
