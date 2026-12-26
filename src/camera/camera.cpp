// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Mario Behn

#include "camera.h"
#include <binder/IPCThreadState.h>
#include <binder/ProcessState.h>
#include <binder/Parcel.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

namespace android {
// Source experiment for a private Oreo camera build only. Inside namespace android.
// Do not install as system or shared VNDK libbinder.
#ifndef P9_PRIVATE_CAMERA_BUILD
#error Review only. Build exclusively for isolated camera components.
#endif
namespace {
namespace p9registry {
constexpr int32_t kVendorPrivate = 3;
constexpr int32_t kDumpDefault = 8;
constexpr int32_t kSystemManagerHeader = 0x53595354;

bool applies(const String16& name) {
    constexpr char16_t wanted[] = u"huawei.camera.cfgsvr4hal";
#ifndef P9_LOCAL_ONLY
    const char* exe = getprogname();
    if (!exe || (strcmp(exe, "CameraDaemon") && strcmp(exe, "cameraserver"))) return false;
#endif
    return name.size() == sizeof(wanted) / sizeof(wanted[0]) - 1 &&
           !memcmp(name.string(), wanted, sizeof(wanted) - sizeof(wanted[0]))
#ifndef P9_LOCAL_ONLY
           && !strcmp(ProcessState::self()->getDriverName().c_str(), "/dev/binder")
#endif
           ;
}

// This adapter only writes requests to the Android 11 system service manager.
// The work source is unset. Caller UID and PID still come from the Binder driver.
status_t begin(Parcel& data, const String16& name) {
    const auto policy = IPCThreadState::self()->getStrictModePolicy();
    status_t rc = data.writeInt32(policy | INT32_MIN);
    if (rc == NO_ERROR) rc = data.writeInt32(-1);
    if (rc == NO_ERROR) rc = data.writeInt32(kSystemManagerHeader);
    if (rc == NO_ERROR) rc = data.writeString16(IServiceManager::descriptor);
    if (rc == NO_ERROR) rc = data.writeString16(name);
    return rc;
}

// Accept only an ordinary successful AIDL reply. Never turn a denial into success.
status_t status(const Parcel& reply) {
    int32_t exception = 0;
    status_t rc = reply.readInt32(&exception);
    if (rc != NO_ERROR) return rc;
    if (exception == -1) return PERMISSION_DENIED;
    return exception == 0 ? NO_ERROR : BAD_VALUE;
}

sp<IBinder> lookup(IBinder* manager, const String16& name) {
    Parcel data, reply;
    sp<IBinder> found;
    int32_t stability = 0;
    if (!manager || !applies(name) || begin(data, name) != NO_ERROR ||
        manager->transact(IServiceManager::CHECK_SERVICE_TRANSACTION, data, &reply) != NO_ERROR ||
        status(reply) != NO_ERROR || reply.readNullableStrongBinder(&found) != NO_ERROR ||
        reply.readInt32(&stability) != NO_ERROR || reply.dataAvail() != 0 ||
        stability != (found.get() ? kVendorPrivate : 0)) return sp<IBinder>();
    return found;
}

status_t publish(IBinder* manager, const String16& name, const sp<IBinder>& service,
                 bool allowIsolated) {
    if (!manager || !applies(name) || !service.get() || !service->localBinder()) return BAD_VALUE;
    Parcel data, reply;
    status_t rc = begin(data, name);
    // Oreo writeStrongBinder writes only the object. Android 11 also expects stability.
    if (rc == NO_ERROR) rc = data.writeStrongBinder(service);
    if (rc == NO_ERROR) rc = data.writeInt32(kVendorPrivate);
    if (rc == NO_ERROR) rc = data.writeInt32(allowIsolated ? 1 : 0);
    if (rc == NO_ERROR) rc = data.writeInt32(kDumpDefault);
    if (rc == NO_ERROR)
        rc = manager->transact(IServiceManager::ADD_SERVICE_TRANSACTION, data, &reply);
    if (rc == NO_ERROR) rc = status(reply);
    if (rc == NO_ERROR && reply.dataAvail() != 0) return BAD_VALUE;
    return rc;
}
} // namespace p9registry
} // anonymous namespace


namespace {
class CameraManager final : public IServiceManager {
    const sp<IServiceManager> original;
    const sp<IBinder> endpoint;
public:
    CameraManager(const sp<IServiceManager>& base,const sp<IBinder>& server)
        : original(base), endpoint(server) {}
    IBinder* onAsBinder() override { return endpoint.get(); }
    sp<IBinder> checkService(const String16& name) const override {
        if (!p9registry::applies(name)) return original->checkService(name);
        return p9registry::lookup(endpoint.get(),name);
    }
    sp<IBinder> getService(const String16& name) const override {
        if (!p9registry::applies(name)) return original->getService(name);
        for(int i=0;i<5;++i){
            if(i) sleep(1);
            auto found=checkService(name);
            if(found.get()) return found;
        }
        return sp<IBinder>();
    }
    status_t addService(const String16& name,const sp<IBinder>& item,bool isolated) override {
        if (!p9registry::applies(name)) return original->addService(name,item,isolated);
        return p9registry::publish(endpoint.get(),name,item,isolated);
    }
    Vector<String16> listServices() override { return original->listServices(); }
};
}
namespace p9 {
#ifdef P9_LOCAL_ONLY
void localManager(const sp<IBinder>& endpoint,sp<IServiceManager>& out) {
    out.clear();
    if (!endpoint.get() || !endpoint->localBinder()) return;
    auto base=IServiceManager::asInterface(endpoint);
    if(base.get()) out=new CameraManager(base,endpoint);
}
#else
// Explicit source-level API. Link only into a reviewed camera component.
// The original manager, permission checks and other services remain untouched.
void cameraManager(sp<IServiceManager>& out) {
    out.clear();
    auto base=defaultServiceManager();
    if(!base.get()) return;
    const char* exe=getprogname();
    if(!exe || (strcmp(exe,"CameraDaemon") && strcmp(exe,"cameraserver")) ||
       strcmp(ProcessState::self()->getDriverName().c_str(),"/dev/binder")){
        out=base;
        return;
    }
    auto server=IInterface::asBinder(base.get());
    if(!server.get() || server->localBinder()) return;
    out=new CameraManager(base,server);
}
#endif
}
}
