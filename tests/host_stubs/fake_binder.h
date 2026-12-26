// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Mario Behn
// Portions of the IServiceManager declarations follow AOSP:
// Copyright (C) 2005 The Android Open Source Project
// Original: platform/frameworks/native/libs/binder/include/binder/IServiceManager.h
// Tag: android-8.0.0_r36 (Apache-2.0).
// Modified and simplified as a host test stand-in; not an Android ABI header.
// Host-only stand-ins for the few Oreo Binder types the camera bridge uses.
// Host test code, not Android ABI compatible. No IPC or device access.
#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

const char* getprogname(); // Provided by the test.

namespace android {
using status_t = int32_t;
constexpr status_t NO_ERROR = 0, PERMISSION_DENIED = -1, BAD_VALUE = -22;

template<class T> struct sp : std::shared_ptr<T> {
    using std::shared_ptr<T>::shared_ptr;
    sp() = default;
    sp(const std::shared_ptr<T>& other) : std::shared_ptr<T>(other) {}
    sp& operator=(T* raw) { this->reset(raw); return *this; }
    void clear() { this->reset(); }
};
template<class T> using Vector = std::vector<T>;

struct String16 : std::u16string {
    using std::u16string::u16string;
    const char16_t* string() const { return c_str(); }
};
struct ProcessState {
    std::string driver = "/dev/binder";
    static ProcessState* self() { static ProcessState state; return &state; }
    std::string getDriverName() { return driver; }
};
struct IPCThreadState {
    static IPCThreadState* self() { static IPCThreadState state; return &state; }
    int32_t getStrictModePolicy() { return 5; }
};

struct IBinder;
struct Parcel {
    std::vector<uint8_t> v;
    mutable size_t pos = 0;
    sp<IBinder> object;
    void append(uint32_t n, unsigned count) {
        while (count--) { v.push_back(n & 255); n >>= 8; }
    }
    status_t writeInt32(int32_t x) { append(x, 4); return NO_ERROR; }
    status_t writeString16(const String16& s) {
        writeInt32(s.size());
        for (auto c : s) append(c, 2);
        append(0, 2);
        while (v.size() % 4) append(0, 1);
        return NO_ERROR;
    }
    // Marker stands for an opaque Binder object. No attempt to model kernel handles.
    status_t writeStrongBinder(const sp<IBinder>& b) { object = b; return writeInt32(42); }
    size_t dataAvail() const { return v.size() - pos; }
    status_t readInt32(int32_t* out) const {
        if (dataAvail() < 4) return BAD_VALUE;
        uint32_t n = 0;
        for (int i = 0; i < 4; i++) n |= uint32_t(v[pos++]) << (8 * i);
        *out = static_cast<int32_t>(n);
        return NO_ERROR;
    }
    status_t readNullableStrongBinder(sp<IBinder>* b) const {
        int32_t marker;
        if (readInt32(&marker) || marker != 42) return BAD_VALUE;
        *b = object;
        return NO_ERROR;
    }
};
struct IBinder {
    bool local = true;
    int calls = 0, transport = 0;
    uint32_t code = 0;
    Parcel incoming, response;
    IBinder* localBinder() { return local ? this : nullptr; }
    status_t transact(uint32_t c, const Parcel& data, Parcel* out) {
        ++calls; code = c; incoming = data; *out = response; return transport;
    }
};

struct IInterface {
    virtual ~IInterface() = default;
    virtual IBinder* onAsBinder() = 0;
    // Non-owning: an aliasing shared_ptr with an empty owner does not keep the
    // interface or its Binder alive. The test fixtures control their lifetime.
    // This does not model Android reference counting.
    static sp<IBinder> asBinder(IInterface* i) {
        return sp<IBinder>(std::shared_ptr<IBinder>(std::shared_ptr<IBinder>(), i->onAsBinder()));
    }
};
struct IServiceManager : IInterface {
    enum { CHECK_SERVICE_TRANSACTION = 2, ADD_SERVICE_TRANSACTION = 3 };
    static const String16 descriptor;
    virtual sp<IBinder> getService(const String16& name) const = 0;
    virtual sp<IBinder> checkService(const String16& name) const = 0;
    virtual status_t addService(const String16& name, const sp<IBinder>& service,
                                bool allowIsolated) = 0;
    virtual Vector<String16> listServices() = 0;
};
sp<IServiceManager> defaultServiceManager(); // Provided by the test.
}
