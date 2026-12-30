"""Run the z3s framebuffer and scheduler methods with simulated hardware and time."""
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
fb = (root / "xnu/files/iokit/Kernel/MiniIOMobileFramebuffer.cpp").read_text(encoding="utf-8")
gov = (root / "xnu/files/bsd/dev/redwood_exynos_acpm.c").read_text(encoding="utf-8")


def extract(source, name):
    start = source.index("\n" + name + "(") + 1
    end = source.index("\n}", start) + 2
    return source[source.rindex("\n", 0, start - 1) + 1:end] + "\n"


fixture = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#ifndef __unused
#define __unused __attribute__((unused))
#endif
#include "redwood_interactive.h"
using thread_call_param_t = void *;
constexpr unsigned NSEC_PER_SEC=1000000000, NSEC_PER_MSEC=1000000, NSEC_PER_USEC=1000, kMicrosecondScale=1000;
constexpr unsigned DECON_FRAME_COUNT=0, DECON_TRIG_CONTROL=1, DECON_TRIG_MASK=4;
constexpr int THREAD_CALL_PRIORITY_KERNEL=0, THREAD_CALL_OPTIONS_ONCE=0;
static uint64_t now=100000000000ull;
static uint64_t mach_absolute_time() { return now; }
static void nanoseconds_to_absolutetime(uint64_t n, uint64_t *v) { *v=n; }
static void clock_interval_to_deadline(unsigned n,unsigned scale,uint64_t *v) { *v=now+(uint64_t)n*scale; }
static void thread_call_enter(void*) {}
static bool cancel=true;
static bool thread_call_cancel(void*) { return cancel; }
static void thread_call_enter_delayed(void*,uint64_t at) { assert(at>now); }
static void *thread_call_allocate_with_options(void(*)(void*,void*),void*,int,int) { return (void*)1; }
static unsigned refreshHz() { return 60; }
struct Lock { bool held=false; };
static Lock ds,bl,clientLock,scroff_lock;
static void IOLockLock(Lock *l) { assert(!l->held); l->held=true; }
static void IOLockUnlock(Lock *l) { assert(l->held); l->held=false; }
static void fbSay(const char*,...) {}
static uint32_t dpuRead(uint32_t *p, unsigned reg) { return p[reg]; }
static void dpuWrite(uint32_t *p, unsigned reg, uint32_t v) { p[reg]=v; }
static bool gPanelStandby=true,gBL=true,gOffMask=true,gFade=true,gDim=false,gOffHold=false;
static unsigned gAODDim,redwood_wake_boost_ms=100;
static void redwood_gov_boost(unsigned) {}

#define lck_mtx_lock IOLockLock
#define lck_mtx_unlock IOLockUnlock
#define dlog(...) ((void)0)
using event_t = void *;
static void thread_wakeup(event_t) {}
static int redwood_gov_wake,redwood_screen_on=1,redwood_display_is_on=1;
static int scroff_little=1,scroff_little_on,prof_sleep=1,bigpark_on,bigoff_on,external;
static unsigned real_ncpus=8,scroff_idle_ms,scroff_little_switches,mask=0xffffffffu;
static uint64_t redwood_audio_active_at;
static int redwood_battery_external() { return external; }
static void sched_perfcontrol_update_recommended_cores(uint32_t m) { assert(scroff_lock.held); mask=m; }
''' + "".join(extract(gov, name) for name in (
    "cores_apply", "scroff_little_set", "redwood_dvfs_display", "scroff_allowed",
    "scroff_little_check", "scroff_consolidate")) + r'''
struct IOService {
    IOService *subscriber=nullptr;
    void applyToClients(void (*fn)(IOService*,void*),void *arg) {
        assert(!ds.held);
        if(subscriber) fn(subscriber,arg);
    }
};
#define OSDynamicCast(type, object) static_cast<type*>(object)
struct IOMobileFramebuffer: IOService {
    Lock *fDsimLock=&ds,*fBLLock=&bl;
    uint32_t regs[2]={0,0x80},*fDecon=regs;
    void *fDsim=this,*fOffCall=nullptr,*fCheckCall=this,*fBLCall=this;
    bool fDisplayOff=false,fFramesMasked=false,fOffPending=false,fCheckOn=false;
    bool fCheckRetried=false,fPowerUncertain=false;
    uint64_t fCheckAt=0,fFadeStart=0,fFadeLen=0,fAlphaStart=0,fAlphaLen=0,fBLSentAt=0,fLatchTime=0;
    uint32_t fStandby=0,fCheckFrames=0,fBLCurrent=0,fBLTarget=0;
    int response=0x98,reads=0,n=0,failAt=-1,packets[64]={};
    bool fAlphaUp=false,fAlphaOn=false,fBLValid=false;
    unsigned fBLFailStreak=0;
    void alphaFadeIn() { fAlphaLen=0; }
    void alphaRestore() { fAlphaOn=false; }
    bool dsimWrite(const uint8_t *cmd,unsigned len) {
        assert(ds.held && n<64);
        if(len==3) assert(cmd[0]==0x9f && cmd[1]==cmd[2]);
        packets[n]=len==3 ? cmd[1] : cmd[0];
        return n++!=failAt;
    }
    int dsimRead(uint8_t command,uint8_t *ptr,unsigned len) {
        assert(ds.held && command==0x0a && len==1);
        reads++;
        if(response<0) return -1;
        *ptr=(uint8_t)response;
        return 1;
    }
    void offFrames(bool);
    bool writeDisplay(bool);
    void enterStandby();
    void setDisplay(bool);
    void displayPower(bool);
    void resumeRefresh();
    static void offWork(void*,void*);
    static void checkPower(void*,void*);
    void check(int value) {
        assert(fCheckAt>now);
        now=fCheckAt; response=value; checkPower(this,nullptr);
    }
};
struct IOMobileFramebufferUserClient: IOService {
    IOMobileFramebuffer *fOwner=nullptr;
    Lock *fLock=&clientLock;
    bool fVSyncRunning=true,fClosed=false,fSlowRefresh=false;
    void *fVSyncCall=this;
    uint64_t fVSyncTime=0;
    void armVSync();
    static void resumeClient(IOService*,void*);
};
''' + "".join(extract(fb, "IOMobileFramebuffer::" + name) for name in (
    "offFrames", "writeDisplay", "enterStandby", "setDisplay", "offWork", "checkPower",
    "displayPower", "resumeRefresh")) + "".join(extract(fb, "IOMobileFramebufferUserClient::" + name)
                                               for name in ("armVSync", "resumeClient")) + r'''
int main() {
    IOMobileFramebuffer f;
    IOMobileFramebufferUserClient client;
    f.subscriber=&client; client.fOwner=&f;
    f.displayPower(false);
    assert(f.n==3 && f.packets[0]==0xa5 && f.packets[1]==0x28 && f.packets[2]==0x5a);
    assert(!redwood_screen_on && f.fStandby && f.regs[1]==0x84);
    f.check(0x98);
    assert(!f.fCheckAt && !f.fPowerUncertain && f.n==3);
    client.armVSync();
    assert(client.fSlowRefresh && client.fVSyncTime==now+250*NSEC_PER_MSEC);
    gAODDim=1; client.armVSync(); assert(!client.fSlowRefresh); gAODDim=0; client.armVSync();
    scroff_little_check();
    assert(mask==15);
    for(int i=0;i<10;i++) scroff_consolidate(500,1,0);
    assert(mask==3);
    scroff_consolidate(500,60,0); assert(mask==15);
    external=1;
    for(int i=0;i<10;i++) scroff_consolidate(500,1,0);
    assert(mask==15);
    external=0; redwood_audio_active_at=now; scroff_little_check(); assert(mask==0xffffffffu);
    now+=11ull*NSEC_PER_SEC; scroff_little_check();
    for(int i=0;i<10;i++) scroff_consolidate(500,1,0);
    assert(mask==3);
    bigoff_on=1;
    f.displayPower(true);
    assert(mask==63 && !scroff_idle_ms && redwood_screen_on && f.regs[1]==0x80);
    assert(f.packets[4]==0x29 && !f.fStandby && !client.fSlowRefresh && client.fVSyncTime-now<17000000);
    f.check(0x9c);
    assert(f.n==6 && !f.fCheckAt);

    // A masked trigger lost by a concurrent frame must be repaired.
    f.displayPower(false); f.regs[1]=0x80; f.check(0x98);
    assert(f.regs[1]==0x84 && f.n==9);
    f.check(0x98); assert(!f.fCheckAt);
    // Never retry forever when the panel contradicts the request.
    f.displayPower(true); f.check(0x98); f.check(0x98);
    assert(f.fPowerUncertain && !f.fCheckAt && f.n==15);
    f.displayPower(true); f.check(0x9c); assert(!f.fPowerUncertain && f.n==18);
    // A failed command still closes the command sequence. Recover on retry.
    f.failAt=f.n+1; f.displayPower(false); assert(f.packets[f.n-1]==0x5a && !f.fStandby);
    f.check(0x9c); f.check(0x98); assert(f.fStandby && !f.fPowerUncertain);
    f.displayPower(true); f.check(-1); assert(!f.fCheckAt && !f.fStandby);
    // An old off callback arriving after unlock cannot switch the panel off.
    f.displayPower(false); uint64_t stale=f.fCheckAt;
    now+=1000000; f.displayPower(true); int before=f.n,reads=f.reads;
    now=stale; f.checkPower(&f,nullptr); assert(f.n==before && f.reads==reads);
    f.check(0x9c);
    f.fAlphaStart=now; f.fAlphaLen=50000000;
    f.displayPower(false); assert(f.fOffPending); f.displayPower(true); f.offWork(&f,nullptr);
    assert(!f.fOffPending && !f.fDisplayOff && f.n==before);
    f.fAlphaStart=now; f.fAlphaLen=50000000; f.displayPower(false);
    now+=200000000; f.offWork(&f,nullptr);
    assert(f.fDisplayOff && !f.fOffPending); f.check(0x98);
    f.displayPower(true); f.check(0x9c);
    gPanelStandby=false; f.fCheckCall=nullptr; before=f.n;
    f.displayPower(false); assert(f.n==before+1 && !f.fStandby && !f.fCheckAt);
    f.displayPower(true); assert(f.n==before+2 && !f.fDisplayOff);
    assert(!ds.held && !bl.held && !clientLock.held && !scroff_lock.held);
    puts("PASS: z3s panel commands, power readback, retries, wake races, refresh timers and CPU recommendations");
}
'''

with tempfile.TemporaryDirectory() as work:
    src = Path(work) / "standby.cpp"
    exe = Path(work) / ("standby.exe" if os.name == "nt" else "standby")
    src.write_text(fixture, encoding="utf-8")
    cxx = [os.environ.get("CXX", "c++")]
    if Path(cxx[0]).stem == "zig":
        cxx += ["cc", "-x", "c++"]
    subprocess.run([*cxx, "-std=c++17", "-Wall", "-Wextra", "-Werror",
                    "-iquote", str(root / "xnu/files/bsd/sys"), str(src), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
