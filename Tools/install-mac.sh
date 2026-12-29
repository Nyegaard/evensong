#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-or-later
# Puts Evensong where music programs look for it, for this user only, so no password is needed. macOS blocks what was downloaded and isn't
# signed with an Apple developer account: xattr takes that "downloaded" mark off these files, and off nothing else
set -e
cd "$(dirname "$0")"
if [ "$(id -u)" = 0 ]; then echo "Please run this without sudo: it puts Evensong in your own folder, and needs no password."; exit 1; fi
for x in Evensong.vst3 Evensong.component; do
    if [ ! -d "$x" ]; then echo "$x isn't next to this script. Unpack the whole zip, and run it from there. Nothing was changed."; exit 1; fi
done
P="$HOME/Library/Audio/Plug-Ins"; mkdir -p "$P/VST3" "$P/Components"
put() {
    rm -rf "$2/$1"; cp -R "$1" "$2/"; xattr -dr com.apple.quarantine "$2/$1" 2>/dev/null || true
    if xattr "$2/$1" | grep -q com.apple.quarantine; then echo "  $2/$1, but macOS may still block it"; else echo "  $2/$1"; fi
}
echo "Installed:"
put Evensong.vst3 "$P/VST3"
put Evensong.component "$P/Components"
xattr -dr com.apple.quarantine Evensong.app 2>/dev/null || true

# 0.1.0 went to the folder for everybody on this Mac. Two copies get in each other's way
old=""
for x in VST3/Evensong.vst3 Components/Evensong.component; do if [ -e "/Library/Audio/Plug-Ins/$x" ]; then old="$old /Library/Audio/Plug-Ins/$x"; fi; done
if [ -n "$old" ]; then
    echo; echo "There is an older Evensong in the folder for everybody on this Mac. Your music program may pick that one."
    echo "To remove it, copy this line into Terminal. It asks for your password:"
    echo "  sudo rm -r$old"; echo
fi

# macOS keeps a list of Audio Units, and only looks again once this small helper of its own has started anew. So: restart it, then ask until
# Evensong is on the list
printf "Waiting for macOS to notice the Audio Unit "; n=0
killall AudioComponentRegistrar 2>/dev/null || true
until auval -a 2>/dev/null | grep -q "Evsg Pmnc" || [ $n -ge 10 ]; do
    n=$((n + 1)); printf "."; sleep 2
    if [ $n = 5 ]; then killall AudioComponentRegistrar 2>/dev/null || true; fi
done
if [ $n -lt 10 ]; then echo " done"
else echo; echo "It hasn't yet. If Logic or GarageBand don't find Evensong, log out of your Mac and in again. The VST3 is there either way."; fi
echo; echo "Evensong.app in this folder plays by itself: it can be opened now."
echo "In your music program, look for new plugins, or start it again."
