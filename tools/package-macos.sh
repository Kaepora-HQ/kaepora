#!/usr/bin/env bash
# Packages the kaepora window for macOS as one zip: the app Kaepora.app, with THIRD_PARTY_NOTICES.txt and the licenses
# beside it. The install rules lay out the app and the licenses, and Qt's macdeployqt adds Qt's frameworks and plugins
# to the app and signs it ad hoc as its last step. A Mac with Apple silicon runs no code without a signature, and a
# signature holds only while nothing in the app changes, so the notices are written beside the app.
#
# Usage: tools/package-macos.sh <build folder> <zip>
# Needs QT_ROOT_DIR, the Qt the build used, without its OpenSSL plugin. Qt prefers that plugin, which would use whatever
# OpenSSL the player's Mac has. Without it, the window's HTTPS request uses macOS's own TLS through Secure Transport.
set -euo pipefail

build=$1
zip=$2
qt=${QT_ROOT_DIR:?the Qt the build used}
if [ -e "$qt/plugins/tls/libqopensslbackend.dylib" ]; then
    echo "$qt holds Qt's OpenSSL plugin, which macdeployqt would put in the app" >&2
    exit 1
fi
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
app=$work/Kaepora.app

cmake --install "$build" --prefix "$work"
"$qt/bin/macdeployqt" "$app"
python3 -I "$(dirname "${BASH_SOURCE[0]}")/third_party_notices.py" --macos "$work" "$qt"
codesign --verify --deep --strict "$app"

(cd "$work" && find . -type f | sort)
# ditto keeps the symbolic links inside Qt's frameworks, and puts what the folder holds at the top of the zip.
ditto -c -k "$work" "$zip"
ls -la "$zip"
