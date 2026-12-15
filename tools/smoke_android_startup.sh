#!/usr/bin/env bash
# Runtime gate for the packaged APK. The caller must provide a booted emulator.
set -euo pipefail

APK="${1:-Game.apk}"
ADB="${ANDROID_HOME:?ANDROID_HOME is required}/platform-tools/adb"

"$ADB" install -r "$APK"
"$ADB" logcat -c
"$ADB" shell am force-stop com.cb4
"$ADB" shell am start -W -n com.cb4/.GameActivity

READY=0
for _attempt in $(seq 1 60); do
    if "$ADB" logcat -d -s CubicBattleStartup:I '*:S' | grep -Fq FIRST_GAME_FRAME_PRESENTED; then
        READY=1
        break
    fi
    if ! "$ADB" shell pidof com.cb4 >/dev/null; then
        echo "Cubic Battle process exited during startup" >&2
        break
    fi
    sleep 1
done

"$ADB" logcat -d > android-startup.log
grep -E 'CubicBattleStartup|CubicBattle|FATAL EXCEPTION|DEBUG' android-startup.log || true
if [[ "$READY" != 1 ]]; then
    SUMMARY="$( (grep -E 'CubicBattleStartup|CubicBattle|FATAL EXCEPTION|DEBUG' android-startup.log || true) \
        | tail -n 24 | tr '\n' ' ' | cut -c1-3500)"
    SUMMARY="${SUMMARY//'%'/'%25'}"
    SUMMARY="${SUMMARY//$'\r'/'%0D'}"
    echo "::error title=Android startup did not present a game frame::$SUMMARY"
    echo "No complete game frame was presented" >&2
    exit 1
fi

# Wait for the 220 ms Java loader fade before inspecting what the user sees.
sleep 1
"$ADB" exec-out screencap -p > android-startup.png
python3 tools/check_android_screenshot.py android-startup.png
"$ADB" shell dumpsys activity activities \
    | grep -E 'mResumedActivity.*com\.cb4|topResumedActivity.*com\.cb4'
if grep -Eq 'FATAL EXCEPTION|Fatal signal|FIRST_FRAME_TIMEOUT' android-startup.log; then
    echo "Android runtime failure found in startup log" >&2
    exit 1
fi
