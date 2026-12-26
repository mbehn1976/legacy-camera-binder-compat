// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Mario Behn
#include "camera.cpp"

// ABI for both VIE clients: return a constructed sp<> by value.
#include <type_traits>
namespace android {
__attribute__((visibility("default")))
sp<IServiceManager> p9CameraServiceClient() {
    sp<IServiceManager> value;
    p9::cameraManager(value);
    return value;
}
static_assert(std::is_same<decltype(&p9CameraServiceClient),
                           decltype(&defaultServiceManager)>::value, "Oreo factory ABI changed");
}
