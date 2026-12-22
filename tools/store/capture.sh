#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Takes the App Store pictures from the iOS Simulator (docs/app-store.md, Screenshots).
#
#   bash tools/store/capture.sh <snake.app> <output folder>
#
# The application is the `ios-simulator` preset's: it can start on a screen by name (SNAKE_STORE_SCENE,
# apps/snake/src/scene/store_scene.cpp), which no release can. For an iPhone and an iPad of the sizes Apple asks for, this
# makes a new simulator, sets a clean status bar, starts the application once for each scene and takes the picture when the
# application says that the scene is ready. The leaderboard has made-up names on real games that the title screen's player
# played. It fails when a scene does not come up or a picture has the wrong size. macOS with Xcode; no Apple account.
set -euo pipefail

app="${1:?usage: capture.sh <snake.app> <output folder>}"
out="${2:?usage: capture.sh <snake.app> <output folder>}"
bundle="com.iainchesworthlabs.snake"
scenes="title classic portals leaderboard achievements settings"
# A first start under Rosetta translates the whole program.
limit=600

udid=""
cleanup() {
    if [ -n "$udid" ]; then
        xcrun simctl shutdown "$udid" >/dev/null 2>&1 || true
        xcrun simctl delete "$udid" >/dev/null 2>&1 || true
    fi
}
trap cleanup EXIT

fail() {
    echo "::error title=Store pictures::$*"
    exit 1
}

[ -d "$app" ] || fail "no application at $app"
xcrun simctl list runtimes

# The newest runtime that runs x86_64 programs (Qt's Simulator libraries are x86_64 only) and a device with this size.
pick() {
    xcrun simctl list runtimes -j | python3 -I -c '
import json, sys
wanted = sys.argv[1:]
runtimes = [r for r in json.load(sys.stdin)["runtimes"] if r.get("name", "").startswith("iOS") and r.get("isAvailable")]
fit = [r for r in runtimes if "x86_64" in r.get("supportedArchitectures", ["x86_64"])]
fit.sort(key=lambda r: [int(part) for part in r["version"].split(".")], reverse=True)
for runtime in fit:
    names = {d["name"]: d["identifier"] for d in runtime.get("supportedDeviceTypes", [])}
    for name in wanted:
        if name in names:
            print(runtime["identifier"], names[name])
            sys.exit(0)
for runtime in runtimes:
    print(runtime["name"], runtime.get("supportedArchitectures"), file=sys.stderr)
sys.exit("no iOS runtime here runs x86_64 on one of: " + ", ".join(wanted))
' "$@"
}

take_device() {
    folder="$1"
    size="$2"
    shift 2
    choice="$(pick "$@")" || fail "$folder: no simulator"
    echo "== $folder: $choice"
    mkdir -p "$out/$folder"
    udid="$(xcrun simctl create "snake-store-$folder" "${choice##* }" "${choice%% *}")"
    if [ "$(uname -m)" = arm64 ] && xcrun simctl help boot 2>&1 | grep -q -- '--arch'; then
        xcrun simctl boot "$udid" --arch=x86_64
    else
        xcrun simctl boot "$udid"
    fi
    xcrun simctl bootstatus "$udid" -b
    xcrun simctl status_bar "$udid" override --time 9:41 --dataNetwork wifi --wifiMode active --wifiBars 3 \
        --cellularMode active --cellularBars 4 --operatorName "" --batteryState charged --batteryLevel 100

    number=0
    for scene in $scenes; do
        number=$((number + 1))
        name="$number-$scene"
        log="$out/$folder/$name.log"
        # Each scene fills the leaderboard itself, so each starts from nothing.
        xcrun simctl uninstall "$udid" "$bundle" >/dev/null 2>&1 || true
        xcrun simctl install "$udid" "$app"
        SIMCTL_CHILD_QT_FORCE_STDERR_LOGGING=1 SIMCTL_CHILD_SNAKE_STORE_SCENE="$scene" \
            xcrun simctl launch --console-pty "$udid" "$bundle" -AppleLanguages "(en-AU)" -AppleLocale en_AU \
            >"$log" 2>&1 &
        pid=$!
        waited=0
        until grep -q "store scene $scene ready" "$log"; do
            if ! kill -0 "$pid" 2>/dev/null || [ "$waited" -ge "$limit" ]; then
                xcrun simctl io "$udid" screenshot "$out/$folder/$name-failed.png" || true
                cat "$log"
                fail "$folder $scene: the scene was not ready after ${waited}s"
            fi
            sleep 1
            waited=$((waited + 1))
        done
        xcrun simctl io "$udid" screenshot --type=png "$out/$folder/$name.png"
        xcrun simctl terminate "$udid" "$bundle" || true
        wait "$pid" || true
        got="$(sips -g pixelWidth -g pixelHeight "$out/$folder/$name.png" | awk '/pixel/ {printf "%s%s", sep, $2; sep="x"}')"
        echo "$folder $name: $got after ${waited}s"
        [ "$got" = "$size" ] || fail "$folder $scene: the picture is $got, not $size"
    done
    cleanup
    udid=""
}

take_device iphone 1320x2868 "iPhone 17 Pro Max" "iPhone 16 Pro Max"
take_device ipad 2064x2752 "iPad Pro 13-inch (M5)" "iPad Pro 13-inch (M4)"
