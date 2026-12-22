#!/bin/bash
# Installs (or updates) CNTNT on this Mac: VST3, AU and the CNTNT app, with no Apple warning.
# Usage:  curl -fsSL https://raw.githubusercontent.com/armyzennbeats-sys/cntnt/main/install.sh | bash
set -e
VST3="$HOME/Library/Audio/Plug-Ins/VST3"
AU="$HOME/Library/Audio/Plug-Ins/Components"
APPS="/Applications"; [ -w "$APPS" ] || APPS="$HOME/Applications"
mkdir -p "$VST3" "$AU" "$APPS"
TMP="$(mktemp -d)"; trap 'rm -rf "$TMP"' EXIT
echo "Downloading CNTNT..."
curl -fsSL -o "$TMP/CNTNT.zip" "https://github.com/armyzennbeats-sys/cntnt/releases/latest/download/CNTNT-macOS.zip"
ditto -x -k "$TMP/CNTNT.zip" "$TMP/x"
rm -rf "$VST3/CNTNT.vst3" "$AU/CNTNT.component" "$APPS/CNTNT.app"
cp -R "$TMP/x/CNTNT/CNTNT.vst3" "$VST3/"
cp -R "$TMP/x/CNTNT/CNTNT.component" "$AU/"
cp -R "$TMP/x/CNTNT/CNTNT.app" "$APPS/"
xattr -cr "$VST3/CNTNT.vst3" "$AU/CNTNT.component" "$APPS/CNTNT.app"
echo "CNTNT installed: plug-ins in ~/Library/Audio/Plug-Ins, the app in $APPS."
echo "Restart your DAW (FL Studio: Options > Manage plugins > Find more plugins)."
