# Angry Birds loader for Miyoo Mini (experimental)

Runs the native library from your own Android APK. **Not playable yet.**
No game files are included, and none should be committed.

## Build
    sudo apt install gcc-arm-linux-gnueabihf libc6-dev-armhf-cross
    ./build.sh

## Run
Put `abloader`, `libAngryBirdsClassic.so` (from `lib/armeabi-v7a/`) and the
`assets` folder from your APK in one folder on the SD card, then:

    ./abloader > run.log 2>&1
