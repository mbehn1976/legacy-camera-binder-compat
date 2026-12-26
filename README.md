<!-- SPDX-License-Identifier: Apache-2.0 -->
<!-- Copyright 2026 Mario Behn -->
# Legacy camera Binder compatibility for Android 11

A small source-only research prototype for interoperability between legacy Oreo
vendor Binder clients and the Android 11 system service manager. This is not a
ROM, installer, official LineageOS device build, or general-purpose Binder shim.
The source is prepared for maintainer review; it is not production-ready.

## Observed issue and tested setting

On one Huawei P9 Plus (VIE-L29 rebranded to VIE-AL10 B537, hi3650, Oreo VNDK 26)
running Andy Yan's unofficial LineageOS 18.1 Android 11 GSI, the vendor camera
daemon detected two sensors while Android enumerated zero cameras. Its service
registration encountered a legacy Binder interface-token format mismatch.
The Oreo request lacks the Android 11 work-source and `SYST` header fields;
Android 11 also expects stability metadata with flattened Binder objects.

A scoped ARM64 adapter restored CameraDaemon registration. Combined with the
ARM32 HAL adapter and VNDK namespace/logging adjustments, the system enumerated
two cameras. A separate private sensor compatibility client resolved camera
switching and shutdown failures. The device owner subsequently verified preview,
photos, switching, autofocus, flash and video with audio. With the persistent
integration installed, the owner also performed a successful cold boot with the
laptop and USB cable disconnected. The full tested payload was reproduced
byte-for-byte on the owner's laptop.

The repair and these physical tests concern that one Huawei P9 Plus only.
Independent third-party hardware validation has not been performed. This
repository is separate from the on-device repair: it holds host-side
compatibility research on the camera Binder component and its regression tests.
It is not an Android-ready implementation, a complete ROM, a flashable package or
an independently validated hardware fix. Other devices/versions are not
validated.

## Scope and implementation

The production adapter handles `huawei.camera.cfgsvr4hal` in `CameraDaemon` or
`cameraserver` on `/dev/binder`. Calls outside this scope delegate to the stock
service manager. `src/camera/camera.cpp` is the authoritative implementation;
`vie_bridge.cpp` includes it and provides the factory `p9CameraServiceClient()`.
These process and service checks are guards, not a security boundary. Binder
caller identity and service-manager permission checks remain applicable.

The original persistent experiment used modified vendor binary copies and RAM
bind mounts; it did not overwrite the underlying vendor partition. Its startup
used an existing permissive PHH domain while global SELinux was enforcing.
An enforcing dedicated integration, camera-service crash recovery, and a formal
security review remain outstanding. This repository neither performs nor
provides instructions for that activation.

## Host tests

Requires GNU Make and a C++14 compiler with its UBSan runtime. No Android,
proprietary firmware, or device access is required.

```sh
make test
make ubsan
make clean
# Optional alternate compiler (if installed):
make test CXX=clang++
make ubsan CXX=clang++
```

Tests exercise the actual camera source against lightweight stand-in Binder
types. They check scoped registration, service lookup, malformed replies,
transport errors, denials, and stock delegation. They do not model Android's
binary ABI, kernel Binder, SELinux policy, or camera hardware. No Android build
inputs, factory injection, sensor bridge or boot integration are included.

## References and attribution

- AOSP `platform/frameworks/native` [android-8.0.0_r36](https://android.googlesource.com/platform/frameworks/native/+/refs/tags/android-8.0.0_r36/) and [android-11.0.0_r48](https://android.googlesource.com/platform/frameworks/native/+/refs/tags/android-11.0.0_r48/): legacy and modern Binder Parcel and service-manager interfaces.
- The precise `frameworks/native` revision in the tested GSI has not been established.
- The host stand-in follows selected AOSP interface declarations, not the real implementation.

Contributor: Mario Behn (`mbehn1976`). This project was developed with substantial
assistance from ChatGPT and Claude Code. AI assistance is not independent human
review. No clean-room or universal compatibility claim is made.

Eligible original code and documentation are licensed under Apache-2.0. Existing
third-party attribution is preserved; see [LICENSE](LICENSE) and [NOTICE](NOTICE).
