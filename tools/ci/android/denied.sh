adb root; sleep 4; adb wait-for-device
adb shell dmesg | grep -E "type=1326|avc: " | tail -60
adb logcat -d | grep -E "avc: |SIGSYS|seccomp" | tail -40
true
