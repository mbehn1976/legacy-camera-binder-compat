// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Mario Behn

#pragma once
#include <cstdint>
#include <memory>
#include <limits>
#include <utility>
#include <cstring>
#include <binder/IServiceManager.h>
namespace android { namespace p9 {
#ifdef P9_LOCAL_ONLY
__attribute__((visibility("default")))
void localManager(const sp<IBinder>& endpoint,sp<IServiceManager>& out);
#else
__attribute__((visibility("default")))
void cameraManager(sp<IServiceManager>& out);
#endif
}}
