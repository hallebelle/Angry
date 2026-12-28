# Changelog

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [Unreleased]

## [0.1.0] - 2026-12-28

First experimental milestone. **Not playable.**

### Added
- ARMv7 ELF loader for `libAngryBirdsClassic.so` (game version 4.0.0).
- Wrappers for Android libc, `softfp` math, threads and `setjmp`/`longjmp`.
- Logging stubs for OpenGL ES 2.0 and other unimplemented imports.
- Minimal fake JNI layer, including asset reading through `FileReader.readFile`.
- Crash handler that reports library-relative addresses.
- GitHub Actions build, smoke test and tagged pre-releases.

### Fixed
- Crashes caused by missing Java object, string and array functions.

### Known issues
- Crashes inside `nativeInit` under `qemu-arm`; cause unknown.
- No graphics, audio or input.
- Not yet tested on a Miyoo Mini.
