#!/usr/bin/env bash
# Runtime gate for the packaged APK. The caller must provide a booted emulator.
set -euo pipefail

APK="${1:-Game.apk}"
ADB="${ANDROID_HOME:?ANDROID_HOME is required}/platform-tools/adb"
STAGE_FILE="android-startup-stage.txt"
stage() { printf '%s\n' "$1" > "$STAGE_FILE"; }

stage "installing APK"
"$ADB" install -r "$APK"
stage "launching activity"
"$ADB" logcat -c
"$ADB" shell am force-stop com.cb4
"$ADB" shell am start -W -n com.cb4/.GameActivity

stage "waiting for FIRST_GAME_FRAME_PRESENTED"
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
    stage "no game frame after 60 seconds"
    SUMMARY="$( (grep -E 'CubicBattleStartup|CubicBattle|FATAL EXCEPTION|DEBUG' android-startup.log || true) \
        | tail -n 24 | tr '\n' ' ' | cut -c1-3500)"
    SUMMARY="${SUMMARY//'%'/'%25'}"
    SUMMARY="${SUMMARY//$'\r'/'%0D'}"
    echo "::error title=Android startup did not present a game frame::$SUMMARY"
    echo "No complete game frame was presented" >&2
    exit 1
fi

# A queued frame is not enough: ensure the native surface is visibly non-black
# and the Java loader really completed its fade before inspecting the screen.
stage "waiting for visible surface and loader handoff"
HIDDEN=0
for _attempt in $(seq 1 30); do
    if "$ADB" logcat -d -s CubicBattleStartup:I '*:S' | grep -Fq LOADER_HIDDEN_AFTER_PRESENT; then
        HIDDEN=1
        break
    fi
    sleep 1
done
"$ADB" logcat -d > android-startup.log
if [[ "$HIDDEN" != 1 ]] || ! grep -Fq VISIBLE_GAME_SURFACE_CONFIRMED android-startup.log; then
    echo "Startup loader did not confirm a visible native surface" >&2
    exit 1
fi
stage "capturing presented screenshot"
sleep 1
"$ADB" exec-out screencap -p > android-startup.png
stage "checking screenshot pixels"
python3 tools/check_android_screenshot.py android-startup.png 2>&1 | tee android-startup-screenshot.txt
stage "checking game process"
"$ADB" shell pidof com.cb4 >/dev/null
stage "checking fatal startup log entries"
if grep -Eq 'FATAL EXCEPTION|Fatal signal|FIRST_FRAME_TIMEOUT' android-startup.log; then
    stage "fatal startup error in logcat"
    echo "Android runtime failure found in startup log" >&2
    exit 1
fi
stage "passed"
