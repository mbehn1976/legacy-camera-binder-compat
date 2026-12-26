// SPDX-License-Identifier: Apache-2.0
// Copyright 2026 Mario Behn
// Host-only test of the real camera bridge source, built against stand-in Binder
// headers in host_stubs/. No system libraries, Android IPC or device access.
#define P9_PRIVATE_CAMERA_BUILD
#include "../src/camera/vie_bridge.cpp" // Factory wrapper; includes the core, camera.cpp.
#include <cstdlib>
#include <iostream>

#define REQUIRE(x) do { if (!(x)) { std::cerr << "Failed at " << __LINE__ << ": " #x "\n"; std::exit(1); } } while(false)
using namespace android;
static const char* program = "CameraDaemon";
const char* getprogname() { return program; }

const String16 IServiceManager::descriptor = u"android.os.IServiceManager";

// Stands for the stock proxy. Records which calls the bridge passes through.
struct StockManager : IServiceManager {
    IBinder binder;
    mutable int gets=0, checks=0;
    int adds=0, lists=0;
    IBinder* onAsBinder() override { return &binder; }
    sp<IBinder> getService(const String16&) const override { ++gets; return sp<IBinder>(); }
    sp<IBinder> checkService(const String16&) const override { ++checks; return sp<IBinder>(); }
    status_t addService(const String16&, const sp<IBinder>&, bool) override { ++adds; return NO_ERROR; }
    Vector<String16> listServices() override { ++lists; return {}; }
};
static sp<StockManager> stock = std::make_shared<StockManager>();
namespace android { sp<IServiceManager> defaultServiceManager() { return stock; } }

int main() {
    using namespace p9registry;
    const String16 name=u"huawei.camera.cfgsvr4hal";
    Parcel old;
    old.writeInt32(0x400005);
    old.writeString16(IServiceManager::descriptor);
    old.writeString16(name);
    old.pos=8;
    int32_t observed;
    REQUIRE(!old.readInt32(&observed) && observed==0x006e0061);
    std::cout << "Oreo header at offset 8 = 0x006e0061 (matches log)\n";
    REQUIRE(applies(name));
    REQUIRE(!applies(u"permission") && !applies(u"huawei.camera.cfgsvr4halx"));
    String16 wrong=name; wrong[2]=0;
    REQUIRE(!applies(wrong));
    program="other"; REQUIRE(!applies(name)); program="CameraDaemon";
    ProcessState::self()->driver="/dev/vndbinder"; REQUIRE(!applies(name));
    ProcessState::self()->driver="/dev/binder";
    IBinder manager;
    auto obj=std::make_shared<IBinder>();
    REQUIRE(publish(&manager,name,nullptr,false)==BAD_VALUE);
    obj->local=false; REQUIRE(publish(&manager,name,obj,false)==BAD_VALUE);
    obj->local=true;
    REQUIRE(!lookup(&manager,u"permission") && !manager.calls);
    Parcel prefix;
    prefix.writeInt32(INT32_MIN+5); prefix.writeInt32(-1); prefix.writeInt32(0x53595354);
    prefix.writeString16(u"android.os.IServiceManager"); prefix.writeString16(name);
    manager.response.writeInt32(0);
    for (bool isolated:{false,true}) {
        REQUIRE(publish(&manager,name,obj,isolated)==0 && manager.code==3);
        Parcel expected=prefix; expected.writeStrongBinder(obj);
        expected.writeInt32(3); expected.writeInt32(isolated); expected.writeInt32(8);
        REQUIRE(manager.incoming.v==expected.v && manager.incoming.object==obj);
    }
    manager.transport=-32; REQUIRE(publish(&manager,name,obj,false)==-32);
    manager.transport=0; manager.response=Parcel();
    REQUIRE(publish(&manager,name,obj,false)!=0);
    manager.response.writeInt32(-1);
    REQUIRE(publish(&manager,name,obj,false)==PERMISSION_DENIED);
    manager.response=Parcel(); manager.response.writeInt32(0); manager.response.writeInt32(99);
    REQUIRE(publish(&manager,name,obj,false)!=0);
    std::cout << "PASS scope, registration fields, transport errors and denial\n";
    program="cameraserver";
    auto reply=[&](int status, sp<IBinder> binder, int stability) {
        manager.response=Parcel(); manager.response.writeInt32(status);
        manager.response.writeStrongBinder(binder); manager.response.writeInt32(stability);
    };
    reply(0,obj,3); REQUIRE(lookup(&manager,name)==obj && manager.code==2);
    REQUIRE(manager.incoming.v==prefix.v);
    manager.transport=-32; REQUIRE(!lookup(&manager,name)); manager.transport=0;
    manager.response.writeInt32(20); REQUIRE(!lookup(&manager,name));
    reply(0,obj,3); manager.response.v.pop_back(); REQUIRE(!lookup(&manager,name));
    reply(-1,obj,3); REQUIRE(!lookup(&manager,name));
    reply(0,obj,12); REQUIRE(!lookup(&manager,name));
    reply(0,nullptr,0); REQUIRE(!lookup(&manager,name));
    std::cout << "PASS lookup fields, null, denied, malformed and unexpected replies\n";
    // Factory and manager wrapper: scope, delegation and the adapted paths.
    program="other";
    REQUIRE(p9CameraServiceClient()==sp<IServiceManager>(stock));
    program="CameraDaemon";
    ProcessState::self()->driver="/dev/vndbinder";
    REQUIRE(p9CameraServiceClient()==sp<IServiceManager>(stock));
    ProcessState::self()->driver="/dev/binder";
    stock->binder.local=true;
    REQUIRE(!p9CameraServiceClient());
    stock->binder.local=false;
    auto client=p9CameraServiceClient();
    REQUIRE(client && client!=sp<IServiceManager>(stock) && client->onAsBinder()==&stock->binder);
    client->getService(u"permission"); client->checkService(u"permission");
    REQUIRE(client->addService(u"permission",obj,false)==0);
    client->listServices();
    REQUIRE(stock->gets==1 && stock->checks==1 && stock->adds==1 && stock->lists==1);
    REQUIRE(!stock->binder.calls);
    stock->binder.response.writeInt32(0);
    REQUIRE(client->addService(name,obj,false)==0 && stock->binder.code==3 && stock->adds==1);
    stock->binder.response=Parcel(); stock->binder.response.writeInt32(0);
    stock->binder.response.writeStrongBinder(obj); stock->binder.response.writeInt32(3);
    REQUIRE(client->checkService(name)==obj && client->getService(name)==obj);
    REQUIRE(stock->gets==1 && stock->checks==1);
    std::cout << "PASS client factory scope, delegation and adapted calls\n"
              << "Host simulation only. No Android build or device test.\n";
}
