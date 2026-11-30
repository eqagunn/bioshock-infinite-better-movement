// BioShock Infinite Better Movement
// by eqagunn - v1.0.0 (2026-11-30)
// Windows x86 ASI; no CRT dependency.
#if defined(_MSC_VER)
#define WIN __stdcall
#define FAST __fastcall
#define THIS __thiscall
#define IMPORT __declspec(dllimport)
#else
#error Build with MSVC or clang targeting 32-bit MSVC ABI
#endif
using U8 = unsigned char;
using U16 = unsigned short;
using U32 = unsigned long;
using I32 = long;
using Handle = void*;
extern "C" { int _fltused=0; }
extern "C" {
IMPORT Handle WIN GetModuleHandleA(const char*);
IMPORT int WIN VirtualProtect(void*, U32, U32, U32*);
IMPORT void* WIN VirtualAlloc(void*, U32, U32, U32);
IMPORT int WIN VirtualFree(void*, U32, U32);
IMPORT int WIN FlushInstructionCache(Handle, const void*, U32);
IMPORT Handle WIN GetCurrentProcess();
IMPORT int WIN ReadProcessMemory(Handle,const void*,void*,U32,U32*);
IMPORT U32 WIN GetCurrentProcessId();
IMPORT U32 WIN GetTickCount();
IMPORT U32 WIN GetPrivateProfileStringA(const char*,const char*,const char*,char*,U32,const char*);
IMPORT U32 WIN GetModuleFileNameA(Handle, char*, U32);
IMPORT Handle WIN CreateFileA(const char*, U32, U32, void*, U32, U32, Handle);
IMPORT Handle WIN FindResourceA(Handle,const char*,const char*);
IMPORT Handle WIN LoadResource(Handle,Handle);
IMPORT void* WIN LockResource(Handle);
IMPORT U32 WIN SizeofResource(Handle,Handle);
IMPORT int WIN DeleteFileA(const char*);
IMPORT int WIN WriteFile(Handle, const void*, U32, U32*, void*);
IMPORT int WIN CloseHandle(Handle);
IMPORT int WIN DisableThreadLibraryCalls(Handle);
IMPORT short WIN GetAsyncKeyState(int);
IMPORT Handle WIN GetForegroundWindow();
IMPORT U32 WIN GetWindowThreadProcessId(Handle, U32*);
}
static_assert(sizeof(void*) == 4, "x86 only");
static Handle logFile = (Handle)-1;
static U32 processId;
static Handle processHandle;
struct Track { void* controller; void* pawn; unsigned keys; };
static Track sprint, walk, zoom, crouch;
static bool sprintRetry, sprintWasActive;
static U32 lastRetry, crouchCleanSince;
static bool crouchReleased, crouchCleanGrounded, crouchStandAttempted;
static U32 lastCrouchRetry;
static bool enableAirSpeed=true, enableSensitivity=true;
static bool disableCameraBobbing=true, disableWeaponSway=false, diagonalSprint=true, noCustomSprintFOV=true;
static float diagonalMinimum=50.0f;
static U8* diagonalContinue;
static U8* sprintAnimContinue;

using CameraOffsetFn=void (THIS *)(void*,void*);
static CameraOffsetFn originalCameraOffset;
static void* currentController;
static void* currentPawn;
static U32 contextGeneration;
static unsigned contextLogs, staleViewLogs;
static void* jumpPawn;
static float launchSpeed;
static U8* mouseContinue;
static bool enableSprint=true, enableWalk=true, enableCrouch=true, enableZoom=true;
static const int sprintKeys[4]={0xA0,0,0,0}, walkKeys[4]={0xA4,0,0,0};
static const int crouchKeys[4]={0xA2,0x43,0,0}, zoomKeys[4]={0x04,0x5A,0x05,0x02};
using SprintFn = U32 (THIS *)(void*);
using UpdateFn = U32 (THIS *)(void*, U32);
static SprintFn originalStart, originalStop, originalStartWalk, nativeStopWalk;
static SprintFn originalToggleZoom, nativeStartZoom, nativeStopZoom;
using CrouchFn = void (THIS *)(void*, U32);
static CrouchFn nativeCrouchStand, nativeShouldCrouch;
using JumpFn=U32 (THIS *)(void*,U32);
static JumpFn originalJump;
extern "C" void* _ReturnAddress();
#pragma intrinsic(_ReturnAddress)
static UpdateFn originalUpdate;

static U32 read32(const void* p) { return *reinterpret_cast<const U32*>(p); }
static U16 read16(const void* p) { return *reinterpret_cast<const U16*>(p); }
static U32 field(void* p, U32 off) { return read32((U8*)p+off); }
// Never dereference a cached controller/pawn directly from a camera or input
// callback. Check the live caller's association, then read linked objects via
// the OS so a decommitted allocation fails closed during world teardown.
static bool checkedField(void* p,U32 offset,U32& value) {
    if(!p || (U32)p>0xffffffffu-offset-3u) return false;
    U32 bytes=0;
    return ReadProcessMemory(processHandle,(const void*)((U32)p+offset),&value,4,&bytes) && bytes==4;
}
static bool checkedLocalPawn(void* owner,void*& pawn) {
    if(!owner || owner!=currentController || !currentPawn) return false;
    U32 linked=0, back=0;
    if(!checkedField(owner,0x1fc,linked) || linked!=(U32)currentPawn ||
       !checkedField((void*)linked,0x218,back) || back!=(U32)owner) return false;
    pawn=(void*)linked;
    return true;
}
static char* append(char* p, const char* s) { while (*s) *p++=*s++; return p; }
static char* hex(char* p, U32 x) {
    p=append(p,"0x"); for (int i=28;i>=0;i-=4) *p++="0123456789ABCDEF"[(x>>i)&15]; return p;
}
static void writeLine(char* b, char* e) {
    if (logFile==(Handle)-1) return;
    *e++='\r'; *e++='\n'; U32 written; WriteFile(logFile,b,(U32)(e-b),&written,0);
}
static void log(const char* message) { char b[256]; writeLine(b,append(b,message)); }
static void logAddr(const char* s, U32 a, U32 count) {
    char b[256]; char* p=append(b,s); p=append(p," address="); p=hex(p,a); p=append(p," matches="); p=hex(p,count); writeLine(b,p);
}
static bool equalsIgnoreCase(const char* a,const char* b) {
    while(*a && *b) {
        char x=*a++, y=*b++;
        if(x>='A' && x<='Z') x+=('a'-'A');
        if(y>='A' && y<='Z') y+=('a'-'A');
        if(x!=y) return false;
    }
    return *a==*b;
}
static bool readBool(const char* path,const char* section,const char* name,bool fallback) {
    char value[32];
    GetPrivateProfileStringA(section,name,"",value,sizeof(value),path);
    char* begin=value; while(*begin==' ' || *begin=='\t') ++begin;
    char* end=begin; while(*end) ++end;
    while(end>begin && (end[-1]==' ' || end[-1]=='\t')) --end;
    *end=0;
    if(equalsIgnoreCase(begin,"true") || equalsIgnoreCase(begin,"1")) return true;
    if(equalsIgnoreCase(begin,"false") || equalsIgnoreCase(begin,"0")) return false;
    return fallback;
}
// The INI template is embedded as RCDATA resource 101. CREATE_NEW never
// overwrites an existing configuration, including one created by another process.
static void createDefaultIni(Handle module,const char* path) {
    Handle resource=FindResourceA(module,(const char*)101,(const char*)10);
    if(!resource) return;
    U32 size=SizeofResource(module,resource);
    Handle loaded=LoadResource(module,resource);
    const void* data=loaded?LockResource(loaded):0;
    if(!data || !size) return;
    Handle file=CreateFileA(path,0x40000000,0,0,1,0x80,0);
    if(file==(Handle)-1) return;
    U32 written=0;
    bool ok=WriteFile(file,data,size,&written,0) && written==size;
    CloseHandle(file);
    if(!ok) DeleteFileA(path);
}
struct PatchOption { const char* name; bool* enabled; bool fallback; bool applied; };
static PatchOption patches[]={
    {"HoldToSprint",&enableSprint,true,false},
    {"HoldToWalk",&enableWalk,true,false},
    {"HoldToCrouch",&enableCrouch,true,false},
    {"HoldToZoom",&enableZoom,true,false},
    {"NoCustomSprintMouseSensitivity",&enableSensitivity,true,false},
    {"ForwardDiagonalSprintAlwaysAllowed",&diagonalSprint,true,false},
    {"LimitHorizontalJumpDistance",&enableAirSpeed,true,false},
    {"NoCameraBobbing",&disableCameraBobbing,true,false},
    {"NoCustomSprintFOV",&noCustomSprintFOV,true,false},
    {"NoCustomSprintAnimations",&disableWeaponSway,false,false}
};
static void reportPatches() {
    for(const auto& patch:patches) {
        char b[256]; char* p=append(b,patch.name);
        p=append(p,*patch.enabled?"=true: ":"=false: ");
        p=append(p,patch.applied?"applied":(*patch.enabled?"not applied":"disabled"));
        writeLine(b,p);
    }
}
static void loadConfiguration(Handle module) {
    char path[1024]; U32 n=GetModuleFileNameA(module,path,1024);
    if (!n || n>=1000) return;
    while(n && path[n-1]!='\\' && path[n-1]!='/') --n;
    *append(path+n,"BioShockInfiniteBetterMovement.ini")=0;
    createDefaultIni(module,path);
    for(auto& patch:patches) *patch.enabled=readBool(path,"Patches",patch.name,patch.fallback);
    if(!readBool(path,"Misc","LogFile",false)) return;
    *append(path+n,"BioShockInfiniteBetterMovement.log")=0;
    logFile=CreateFileA(path,0x40000000,3,0,2,0x80,0);
}
static bool focused() {
    U32 pid=0; Handle w=GetForegroundWindow();
    return w && GetWindowThreadProcessId(w,&pid) && pid==processId;
}
static unsigned downKeys(const int* keys) {
    if(!focused()) return 0;
    unsigned mask=0;
    for(unsigned i=0;i<4;i++) if(keys[i] && (GetAsyncKeyState(keys[i])&0x8000)) mask|=1u<<i;
    return mask;
}
static void clear(Track& t) { t.controller=0; t.pawn=0; t.keys=0; }
static void updateContext(void* self,void* pawn) {
    if(self==currentController && pawn==currentPawn) return;
    Track* tracks[]={&sprint,&walk,&zoom,&crouch};
    for(auto* t:tracks) if(t->controller!=self || t->pawn!=pawn || !pawn) clear(*t);
    if(!sprint.pawn) { sprintRetry=false; sprintWasActive=false; }
    if(!crouch.pawn) { crouchReleased=false; crouchCleanGrounded=false; crouchStandAttempted=false; }
    jumpPawn=0; launchSpeed=0;
    currentController=self; currentPawn=pawn; ++contextGeneration;
    if(contextLogs<64) { logAddr("Gameplay context: controller",(U32)self,contextGeneration); logAddr("Gameplay context: pawn",(U32)pawn,contextGeneration); ++contextLogs; }
}
static bool same(const Track& t,void* self,void* pawn) { return t.controller==self && t.pawn==pawn && pawn; }
static void arm(Track& t,void* self,void* pawn,unsigned keys) { t.controller=self; t.pawn=pawn; t.keys=keys; }
static bool moving(void* pawn) {
    // IEEE-754 magnitude comparison: horizontal velocity > 10 Unreal units/s on either axis.
    // Both builds' own velocity-based cancellation reads the same three fields at E8/EC/F0.
    U32 x=field(pawn,0xe8)&0x7fffffff, y=field(pawn,0xec)&0x7fffffff;
    return (x>0x41200000 && x<0x7f800000) || (y>0x41200000 && y<0x7f800000);
}
static U8 physics(void* pawn) { return *((U8*)pawn+0x84); }
static float flt(void* p,U32 off) { return *(float*)((U8*)p+off); }
static float horizontal(void* pawn) {
    float x=flt(pawn,0xe8),y=flt(pawn,0xec),v=x*x+y*y,r;
    __asm {
        movss xmm0,v
        sqrtss xmm0,xmm0
        movss r,xmm0
    }
    return r;
}
// Physical movement input follows the existing keyboard-only hold-control design.
static U32 movementKeys() {
    if(!focused()) return 0;
    return ((GetAsyncKeyState(0x57)&0x8000)?1u:0u)| // W
           ((GetAsyncKeyState(0x53)&0x8000)?2u:0u)| // S
           ((GetAsyncKeyState(0x41)&0x8000)?4u:0u)| // A
           ((GetAsyncKeyState(0x44)&0x8000)?8u:0u);  // D
}
static bool forwardInput(U32 keys) { return (keys&3u)==1u; }
static bool crouchBlocksSprint(U32 pawnFlags,bool held) { return held || (pawnFlags&0x0cu)!=0; }
static bool canRetrySprint(U32 keys,U32 pawnFlags,bool crouchHeld,bool walking,bool zoomDown,bool movementAllowed,bool isMoving,bool retryReady) {
    return forwardInput(keys) && !crouchBlocksSprint(pawnFlags,crouchHeld) && !walking && !zoomDown && movementAllowed && isMoving && retryReady;
}
static bool crouched(void* pawn) { return (field(pawn,0x22c)&8)!=0; }
static bool sprinting(void* pawn) { return (field(pawn,0x824)&0x20000)!=0; }
static U32 FAST startHook(void* self, void*) {
    unsigned keys=enableSprint?downKeys(sprintKeys):0;
    void* pawn=(void*)field(self,0x1fc);
    if (keys && pawn) {
        arm(sprint,self,pawn,keys); sprintRetry=true; sprintWasActive=false;
        lastRetry=GetTickCount();
        // Keep the held request armed, but do not start sprinting while crouching
        // or with incompatible movement input. A stationary Shift press is unchanged.
        U32 direction=movementKeys();
        if(crouchBlocksSprint(field(pawn,0x22c),downKeys(crouchKeys)!=0) || (direction && !forwardInput(direction))) {

            return 0;
        }

        U32 r=originalStart(self);

        return r;
    }
    return originalStart(self);
}
static U32 FAST stopHook(void* self, void*) {
    if (same(sprint,self,(void*)field(self,0x1fc))) {
        sprintRetry=true;
    }
    return originalStop(self);
}
static U32 FAST walkHook(void* self,void*) {
    unsigned keys=enableWalk?downKeys(walkKeys):0;
    void* pawn=(void*)field(self,0x1fc);
    if(keys && pawn) { arm(walk,self,pawn,keys); }
    return originalStartWalk(self);
}
static U32 FAST zoomHook(void* self,void*) {
    // Only translate a native script exec wrapper call; other native callers can cancel zoom normally.
    const U8* ret=(const U8*)_ReturnAddress();
    const U8 tail[]={0x8b,0x4c,0x24,0x0c,0x89,0x01,0x5e,0xc2,0x08,0x00};
    bool exec=true; for(unsigned i=0;i<sizeof(tail);i++) if(ret[i]!=tail[i]) { exec=false; break; }
    unsigned keys=(enableZoom && exec)?downKeys(zoomKeys):0;
    void* pawn=(void*)field(self,0x1fc);
    if(keys && pawn) {
        arm(zoom,self,pawn,keys);

        return nativeStartZoom(self);
    }
    return originalToggleZoom(self);
}
// A released hold must remain tracked until landing and a continuously clean
// grounded interval. Native movement can reassert a queued crouch request.
static void cancelReleasedCrouch(void* self,void* pawn,U32 now,bool afterUpdate) {
    if(!same(crouch,self,pawn) || !crouchReleased || downKeys(crouchKeys)) return;
    bool grounded=physics(pawn)==1;
    if(field(pawn,0x22c)&4) {
        crouchCleanGrounded=false;
        nativeShouldCrouch(pawn,0);
    }
    if(!grounded) { crouchCleanGrounded=false; crouchStandAttempted=false; return; }
    if(crouched(pawn)) {
        crouchCleanGrounded=false;
        if(!crouchStandAttempted || now-lastCrouchRetry>=250) {
            crouchStandAttempted=true; lastCrouchRetry=now;
            nativeCrouchStand(self,0);
            if(field(pawn,0x22c)&4) nativeShouldCrouch(pawn,0);
        }
    }
    if(field(pawn,0x22c)&0x0c) { crouchCleanGrounded=false; return; }
    if(!crouchCleanGrounded) { crouchCleanGrounded=true; crouchCleanSince=now; }
    if(afterUpdate && now-crouchCleanSince>=180) clear(crouch);
}
// Keep the native intent consistent with a held key even when a fresh
// ToggleCrouch was ignored during a standing animation. Never force collision
// height or the actual crouched bit; native movement owns that transition.
static void maintainHeldCrouch(void* self,void* pawn) {
    if(!same(crouch,self,pawn) || crouchReleased || !downKeys(crouchKeys) || physics(pawn)!=1) return;
    if(!(field(pawn,0x22c)&4)) {
        nativeShouldCrouch(pawn,1);
    }
}
static void tickCrouch(void* self,void* pawn,U32 now) {
    if(!enableCrouch) return;
    unsigned keys=downKeys(crouchKeys);
    if(keys) {
        if(!same(crouch,self,pawn) || crouchReleased) {
            arm(crouch,self,pawn,keys);
        } else crouch.keys|=keys;
        crouchReleased=false;
        crouchCleanGrounded=false; crouchStandAttempted=false;
        maintainHeldCrouch(self,pawn);
        return;
    }
    if(!same(crouch,self,pawn)) return;
    if(!crouchReleased) {
        crouchReleased=true;
        crouchCleanGrounded=false; crouchStandAttempted=false;
    }
    cancelReleasedCrouch(self,pawn,now,false);
}
static U32 FAST jumpHook(void* pawn,void*,U32 arg) {
    bool local=pawn==currentPawn && currentController && field(pawn,0x218)==(U32)currentController;
    bool ground=local && physics(pawn)==1;

    U32 r=originalJump(pawn,arg);
    if(ground && r && physics(pawn)==2) {
        jumpPawn=pawn; launchSpeed=horizontal(pawn);
    }
    return r;
}
static void WIN applyMouseAxes(void* input,float* axes) {
    float x=flt(input,0x294), y=flt(input,0x298);
    void* self=(void*)field(input,0x14);
    void* pawn=0; U32 flags=0, controllerFlags=0;
    if(enableSensitivity && checkedLocalPawn(self,pawn) &&
       checkedField(pawn,0x824,flags) && (flags&0x20000) &&
       checkedField(self,0x690,controllerFlags) && !(controllerFlags&0x30000) && !downKeys(zoomKeys)) {
        // Only compensate for the verified stock sprint multipliers, not zoom or other modes.
        if(x>0.49f && x<0.51f && y>0.69f && y<0.71f) {
            const float applied=1.0f;
            x=applied; y=applied;
        }
    }
    axes[0]*=x; axes[1]*=y;
}
static __declspec(naked) void mouseScaleStub() {
    __asm {
        pushfd
        pushad
        push esi
        push edi
        call applyMouseAxes
        popad
        popfd
        movss xmm0,dword ptr [esi+4]
        jmp dword ptr [mouseContinue]
    }
}
static void capJump(void* pawn) {
    if(!enableAirSpeed || !pawn || pawn!=jumpPawn || pawn!=currentPawn || physics(pawn)!=2 || !(launchSpeed>10 && launchSpeed<3000)) return;
    float h=horizontal(pawn);
    if(h>launchSpeed+1 && h<5000) {
        float k=launchSpeed/h;
        *(float*)((U8*)pawn+0xe8)*=k;
        *(float*)((U8*)pawn+0xec)*=k;
    }
}
// UXPFSprinting::Evaluate: report normal locomotion to the animation graph
// for the tracked player pawn only. Never write to the pawn's gameplay flags.
// The next native instruction masks EAX with 0x20000 and sets EFLAGS.
static __declspec(naked) void sprintAnimStub() {
    __asm {
        mov eax,dword ptr [ecx+824h]
        cmp ecx,dword ptr [currentPawn]
        jne passthrough
        test eax,20000h
        jz passthrough
        and eax,0FFFDFFFFh
    passthrough:
        jmp dword ptr [sprintAnimContinue]
    }
}
static __declspec(naked) void diagonalAngleStub() {
    __asm {
        movss xmm0,dword ptr [eax+3090h]
        maxss xmm0,dword ptr [diagonalMinimum]
        jmp dword ptr [diagonalContinue]
    }
}
static U32 FAST updateHook(void* self, void*, U32 dt) {
    void* pawn=(void*)field(self,0x1fc);
    updateContext(self,pawn);
    if(jumpPawn && (jumpPawn!=pawn || physics(pawn)!=2)) {
        jumpPawn=0; launchSpeed=0;
    }
    if(!pawn) return originalUpdate(self,dt);
    U32 now=GetTickCount();
    if(same(sprint,self,pawn) && !(downKeys(sprintKeys)&sprint.keys)) {
        clear(sprint); sprintRetry=false; sprintWasActive=false;
        originalStop(self);
    }
    if(same(walk,self,pawn) && !(downKeys(walkKeys)&walk.keys)) {
        clear(walk); nativeStopWalk(self);
    }
    if(same(zoom,self,pawn) && !(downKeys(zoomKeys)&zoom.keys)) {
        clear(zoom); nativeStopZoom(self);
    }
    tickCrouch(self,pawn,now);
    bool walking=same(walk,self,pawn);
    bool crouchDown=enableCrouch && downKeys(crouchKeys);
    bool zoomDown=enableZoom && downKeys(zoomKeys);
    // Walk mode can time out while stationary, so restore its native request when moving again.
    if(walking && (field(self,0x68c)&0x10) && moving(pawn) && !crouchDown && !crouched(pawn)) {
        originalStartWalk(self);
        if(same(sprint,self,pawn)) sprintRetry=true;
    }
    if(same(sprint,self,pawn)) {
        bool active=sprinting(pawn);
        if(sprintWasActive && !active) sprintRetry=true;
        if(active) sprintRetry=false;
        sprintWasActive=active;
        // Only retry on grounded forward input, including W+A/W+D. Pending
        // crouch (bit 4) and actual crouch (bit 8) both prevent resumption.
        // Read the physical crouch key even when HoldToCrouch is disabled.
        if(sprintRetry && physics(pawn)==1 && canRetrySprint(movementKeys(),field(pawn,0x22c),
           downKeys(crouchKeys)!=0,walking,zoomDown,(field(self,0x68c)&2)!=0,moving(pawn),now-lastRetry>=150)) {
            lastRetry=now;
            originalStart(self);
        }
    }
    capJump(pawn);
    U32 result=originalUpdate(self,dt);
    // A native update may unpossess or destroy the old gameplay objects.
    // Verify the live link before touching the old pawn again.
    void* afterPawn=0;
    if(currentController==self && checkedLocalPawn(self,afterPawn) && afterPawn==pawn) {
        capJump(pawn);
        if(enableCrouch) {
            maintainHeldCrouch(self,pawn);
            cancelReleasedCrouch(self,pawn,GetTickCount(),true);
        }
    } else if(currentController==self && currentPawn==pawn) {
        updateContext(0,0);
    }
    return result;
}
// Native AXCamera::ApplyCameraAnimOffset adds skeletal animation translation and
// rotation to the POV. Restrict suppression to the current grounded moving pawn.
static void FAST cameraOffsetHook(void* camera,void*,void* pov) {
    void* owner=(void*)field(camera,0x1fc), *pawn=0;
    U32 phys=0,x=0,y=0;
    if(disableCameraBobbing && checkedLocalPawn(owner,pawn) &&
       checkedField(pawn,0x84,phys) && (phys&0xff)==1 &&
       checkedField(pawn,0xe8,x) && checkedField(pawn,0xec,y) &&
       (((x&0x7fffffff)>0x41200000 && (x&0x7fffffff)<0x7f800000) ||
        ((y&0x7fffffff)>0x41200000 && (y&0x7fffffff)<0x7f800000))) {
        return;
    }
    originalCameraOffset(camera,pov);
}
// ACamera::AdvanceFOV commits the final FOV into +0x214 (read by GetFOVAngle).
// Only change the local gameplay camera, never explicit camera FOV overrides or ADS.
using FOVFn=void (THIS *)(void*);
static FOVFn originalFOV;
static void* fovCamera;
static void* fovPawn;
static U32 fovGeneration;
static float normalFOV;
// Keep the pre-sprint baseline through the native exit interpolation.
struct FOVRecovery {
    bool wasSprint=false, recovering=false, near=false;
    U32 exitTime=0, nearTime=0;
    bool update(bool sprint, bool bypass, bool close, U32 now) {
        if(wasSprint && !sprint) { recovering=true; exitTime=now; near=false; }
        wasSprint=sprint;
        if(sprint || bypass) { recovering=false; near=false; return sprint && !bypass; }
        if(!recovering) return false;
        if(close) { if(!near) { near=true; nearTime=now; } }
        else near=false;
        // Require a stable return; bound the override if some other effect changes FOV.
        if((near && now-nearTime>=100 && now-exitTime>=250) || now-exitTime>=3000) {
            recovering=false; near=false; return false;
        }
        return true;
    }
};
static FOVRecovery fovRecovery;
static bool validFOV(float v) { return v>10.0f && v<170.0f; }
static void resetFOV() {
    fovCamera=0; fovPawn=0; normalFOV=0; fovRecovery=FOVRecovery{};
}
static void FAST fovHook(void* self,void*) {
    originalFOV(self);
    // Start from the live camera, not a controller cached in a previous world.
    void* owner=(void*)field(self,0x1fc), *pawn=0;
    U32 camera=0, flags=0, controllerFlags=0;
    if(!checkedLocalPawn(owner,pawn) || !checkedField(owner,0x240,camera) || camera!=(U32)self ||
       !checkedField(pawn,0x824,flags) || !checkedField(owner,0x690,controllerFlags)) {
        if(fovCamera==self) {
            resetFOV();
            if(staleViewLogs<32) { log("Sprint FOV: camera/player association lost; native FOV retained"); ++staleViewLogs; }
        }
        return;
    }
    if(fovCamera!=self || fovPawn!=pawn || fovGeneration!=contextGeneration) {
        resetFOV(); fovCamera=self; fovPawn=pawn; fovGeneration=contextGeneration;
    }
    float native=flt(self,0x214);
    bool sprintActive=(flags&0x20000)!=0;
    bool bypass=(field(self,0x20c)&1)!=0 || (controllerFlags&0x30000)!=0 || downKeys(zoomKeys)!=0;
    U32 now=GetTickCount();
    bool close=validFOV(normalFOV) && validFOV(native) &&
               native-normalFOV<0.05f && normalFOV-native<0.05f;
    bool hold=fovRecovery.update(sprintActive,bypass,close,now);
    if(!bypass && validFOV(native)) {
        if(hold) {
            if(validFOV(normalFOV)) {
                *(float*)((U8*)self+0x214)=normalFOV;
            }
        } else normalFOV=native;
    }
}
struct Sig { const char* name; const char* pattern; U8* address; U32 count; };
static Sig sigs[] = {
    {"StartSprint", "F3 0F 10 05 ?? ?? ?? ?? 56 8B F1 8B 86 8C 06 00 00 83 E0 FB 83 C8 10 89 86 8C 06 00 00 F3 0F 11 86 44 07 00 00",0,0},
    {"StopSprint", "83 A1 8C 06 00 00 FB F3 0F 10 05 ?? ?? ?? ?? 81 A1 90 06 00 00 FF FF FB FF F3 0F 11 81 40 07 00 00 F3 0F 11 81 3C 07 00 00",0,0},
    {"MovementUpdate", "51 56 8B F1 57 8B BE FC 01 00 00 85 FF 0F 84 ?? ?? ?? ?? A1 ?? ?? ?? ?? F3 0F 10 50 58 8B 87 24 08 00 00",0,0},
    {"StartWalk", "F3 0F 10 05 ?? ?? ?? ?? 56 8B F1 83 A6 8C 06 00 00 EF 8B 0D ?? ?? ?? ?? D9 41 58 8B 86 8C 06 00 00",0,0},
    {"StopWalk", "F3 0F 10 05 ?? ?? ?? ?? 83 89 8C 06 00 00 10 F3 0F 11 81 44 07 00 00 E9 ?? ?? ?? ?? CC",0,0},
    {"CrouchStand", "56 8B F1 80 BE 6F 02 00 00 00 74 0A 8B 44 24 08 50 E8 ?? ?? ?? ?? 83 BE FC 01 00 00 00 74 19",0,0},
    {"ToggleZoom", "56 8B F1 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 85 C0 0F 85 9F 00 00 00 8B 8E FC 01 00 00 85 C9 0F 84 91 00 00 00",0,0},
    {"StartZoom", "56 8B F1 80 BE 86 00 00 00 03 73 05 E8 ?? ?? ?? ?? 8B 8E FC 01 00 00 81 8E 90 06 00 00 00 00 02 00 5E 85 C9 74 07 6A 00 E8 ?? ?? ?? ?? B8 01 00 00 00 C3",0,0},
    {"StopZoom", "56 8B F1 80 BE 86 00 00 00 03 73 05 E8 ?? ?? ?? ?? 81 A6 90 06 00 00 FF FF F8 FF B8 01 00 00 00 5E C3",0,0},
    {"ShouldCrouch", "80 B9 86 00 00 00 01 76 1A 8B 44 24 04 8D 14 85 00 00 00 00 33 91 2C 02 00 00 83 E2 04 31 91 2C 02 00 00 C2 04 00",0,0},
    {"DoJump", "83 EC 14 53 56 8B F1 57 8B BE 18 02 00 00 85 FF 74 50 8B 0D ?? ?? ?? ?? 0F B7 91 C0 00 00 00 8B 47 20",0,0},
    {"MouseAxes", "F3 0F 10 87 94 02 00 00 F3 0F 59 06 F3 0F 11 06 F3 0F 10 87 98 02 00 00 F3 0F 59 46 04 F3 0F 11 46 04 F6 87 C4 00 00 00 02",0,0},
    {"AdvanceFOV", "F6 81 0C 02 00 00 01 74 0D D9 81 10 02 00 00 D9 99 14 02 00 00 C3 D9 81 D0 03 00 00 D9 99 14 02 00 00 C3",0,0},
    {"DoJump2014", "A1 ?? ?? ?? ?? 83 EC 10 53 56 57 8B F1 3B 05 ?? ?? ?? ?? 75 0E 8B 0D ?? ?? ?? ?? 3B 0D ?? ?? ?? ?? 74 05 E8 ?? ?? ?? ?? 8B 8E 18 02 00 00",0,0},
    {"CameraAnimOffset", "55 8B EC 83 E4 F0 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 81 EC D8 00 00 00 A1 ?? ?? ?? ?? 33 C4 89 84 24 D0 00 00 00 53 56 57 A1 ?? ?? ?? ?? 33 C4 50 8D 84 24 E8 00 00 00 64 A3 00 00 00 00 8B 75 08 8B F9 F6 87 1C 05 00 00 01 0F 85 31 02 00 00",0,0},
    {"SprintStartAngle", "F3 0F 10 80 90 30 00 00 EB 23 8B 56 14 8B 82 FC 01 00 00 F3 0F 10 80 94 30 00 00 F3 0F 59 C0 F3 0F 11 44 24 0C F3 0F 10 80 98 30 00 00",0,0},
    {"SprintAnimationFilter", "8B 81 24 08 00 00 25 00 00 02 00 33 D2 0B C2 74 2A 80 B9 84 00 00 00 01 75 21 8B 81 18 02 00 00 50 E8 ?? ?? ?? ?? 83 C4 04 85 C0 74 0E F6 80 8C 06 00 00 20 75 05 D9 E8 C2 08 00 D9 EE C2 08 00",0,0}
};
static unsigned digit(char c) { return c<='9'?c-'0':c-'A'+10; }
static bool scan(U8* base, Sig& s) {
    if (!base || read16(base)!=0x5a4d) return false;
    U8* pe=base+read32(base+0x3c);
    if (read32(pe)!=0x4550 || read16(pe+4)!=0x14c || read16(pe+24)!=0x10b) return false;
    U32 imageSize=read32(pe+24+56); U16 sections=read16(pe+6);
    U8* sec=pe+24+read16(pe+20);
    U8 bytes[128], masks[128]; unsigned len=0;
    for(const char* p=s.pattern; *p; p+=2) {
        if (*p==' ') ++p;
        if (!*p || len==128) return false;
        masks[len]=*p=='?'?0:255; bytes[len]=*p=='?'?0:(U8)((digit(p[0])<<4)|digit(p[1])); ++len;
    }
    for(unsigned j=0;j<sections;j++,sec+=40) {
        if ((read32(sec+36)&0x20000000)==0) continue;
        U32 va=read32(sec+12), size=read32(sec+8);
        if (va>=imageSize || size>imageSize-va || size<len) continue;
        U8* begin=base+va;
        for(U32 i=0;i<=size-len;i++) {
            if(begin[i]!=bytes[0]) continue;
            unsigned k=1;
            for(;k<len;k++) if(masks[k] && begin[i+k]!=bytes[k]) break;
            if(k==len) { s.address=begin+i; ++s.count; }
        }
    }
    logAddr(s.name,(U32)s.address,s.count); return s.count==1;
}
struct Hook { U8* site; U8* target; unsigned len; U8 saved[40]; U8* trampoline; U32 oldProtect; bool writable; };
static Hook hooks[7];
static void jump(U8* from, const void* to) { from[0]=0xE9; *reinterpret_cast<U32*>(from+1)=(U32)to-(U32)(from+5); }
static bool prepare(Hook& h,U8* site,void* target,unsigned len) {
    h.site=site; h.target=(U8*)target; h.len=len;
    h.trampoline=(U8*)VirtualAlloc(0,64,0x3000,0x04);
    if(!h.trampoline) return false;
    for(unsigned i=0;i<len;i++) h.trampoline[i]=h.saved[i]=site[i];
    jump(h.trampoline+len,site+len);
    U32 old; if(!VirtualProtect(h.trampoline,64,0x20,&old)) return false;
    return FlushInstructionCache(GetCurrentProcess(),h.trampoline,len+5)!=0;
}
static void discard() {
    for(auto& h:hooks) {
        if(h.writable) { U32 old; VirtualProtect(h.site,h.len,h.oldProtect,&old); h.writable=false; }
        if(h.trampoline) VirtualFree(h.trampoline,0,0x8000);
    }
}
// Optional patches are isolated from the seven established control hooks.
static void installViewPatches() {
    if(disableCameraBobbing && sigs[14].count==1) {
        Hook h={};
        if(prepare(h,sigs[14].address,(void*)cameraOffsetHook,6)) {
            U32 old;
            if(VirtualProtect(h.site,h.len,0x40,&old)) {
                originalCameraOffset=(CameraOffsetFn)h.trampoline;
                jump(h.site,h.target); for(unsigned i=5;i<h.len;i++) h.site[i]=0x90;
                if(!FlushInstructionCache(GetCurrentProcess(),h.site,h.len)) log("WARNING: instruction cache flush failed");
                U32 ignored; if(!VirtualProtect(h.site,h.len,old,&ignored)) log("WARNING: could not restore code protection");
                patches[7].applied=true;
            } else { VirtualFree(h.trampoline,0,0x8000); log("Camera bob: code protection failed"); }
        } else { if(h.trampoline) VirtualFree(h.trampoline,0,0x8000); log("Camera bob: trampoline failed"); }
    } else log(disableCameraBobbing?"Camera bob: signature unavailable, skipped":"Camera bob: disabled in INI");
    if(diagonalSprint && sigs[15].count==1) {
        U8* site=sigs[15].address; U32 old;
        if(VirtualProtect(site,8,0x40,&old)) {
            diagonalContinue=site+8;
            jump(site,(void*)diagonalAngleStub);
            for(unsigned i=5;i<8;i++) site[i]=0x90;
            if(!FlushInstructionCache(GetCurrentProcess(),site,8)) log("WARNING: instruction cache flush failed");
            U32 ignored; if(!VirtualProtect(site,8,old,&ignored)) log("WARNING: could not restore code protection");
            patches[5].applied=true;
        } else log("Diagonal sprint: code protection failed");
    } else log(diagonalSprint?"Diagonal sprint: signature unavailable, skipped":"Diagonal sprint: disabled in INI");
    if(disableWeaponSway && sigs[16].count==1) {
        U8* site=sigs[16].address; U32 old;
        if(VirtualProtect(site,6,0x40,&old)) {
            sprintAnimContinue=site+6;
            jump(site,(void*)sprintAnimStub); site[5]=0x90;
            if(!FlushInstructionCache(GetCurrentProcess(),site,6)) log("WARNING: instruction cache flush failed");
            U32 ignored; if(!VirtualProtect(site,6,old,&ignored)) log("WARNING: could not restore code protection");
            patches[9].applied=true;
        } else log("Sprint animation: code protection failed");
    } else log(disableWeaponSway?"Sprint animation: signature unavailable, skipped":"Sprint animation: disabled in INI");
    if(noCustomSprintFOV && sigs[12].count==1) {
        Hook h={};
        if(prepare(h,sigs[12].address,(void*)fovHook,7)) {
            U32 old;
            if(VirtualProtect(h.site,h.len,0x40,&old)) {
                originalFOV=(FOVFn)h.trampoline;
                jump(h.site,h.target); for(unsigned i=5;i<h.len;i++) h.site[i]=0x90;
                if(!FlushInstructionCache(GetCurrentProcess(),h.site,h.len)) log("WARNING: instruction cache flush failed");
                U32 ignored; if(!VirtualProtect(h.site,h.len,old,&ignored)) log("WARNING: could not restore code protection");
                patches[8].applied=true;
            } else { VirtualFree(h.trampoline,0,0x8000); log("Sprint FOV: code protection failed"); }
        } else { if(h.trampoline) VirtualFree(h.trampoline,0,0x8000); log("Sprint FOV: trampoline failed"); }
    } else log(noCustomSprintFOV?"Sprint FOV: signature unavailable, skipped":"Sprint FOV: disabled in INI");
}
static void install(Handle module) {
    loadConfiguration(module); log("BioShock Infinite Better Movement - by eqagunn - v1.0.0 (2026-11-30)");
    processId=GetCurrentProcessId(); processHandle=GetCurrentProcess();
    logAddr("ASI load base",(U32)module,1); U8* base=(U8*)GetModuleHandleA(0);
    bool valid=true;
    for(unsigned i=0;i<sizeof(sigs)/sizeof(sigs[0]);++i) {
        bool found=scan(base,sigs[i]);
        if(i<14 && i!=10 && i!=12 && i!=13 && !found) valid=false;
    }
    if(sigs[10].count+sigs[13].count!=1) valid=false;
    U8* jumpSite=sigs[10].count==1?sigs[10].address:sigs[13].address;
    unsigned jumpLen=sigs[10].count==1?7:5;
    if(!valid) { log("ABORT: missing or ambiguous signature; no patches"); reportPatches(); return; }
    // Whole instruction lengths, identical in both tested builds. No stolen relative branches.
    if(!prepare(hooks[0],sigs[0].address,(void*)startHook,8) ||
       !prepare(hooks[1],sigs[1].address,(void*)stopHook,7) ||
       !prepare(hooks[2],sigs[2].address,(void*)updateHook,5) ||
       !prepare(hooks[3],sigs[3].address,(void*)walkHook,8) ||
       !prepare(hooks[4],sigs[6].address,(void*)zoomHook,9) ||
       !prepare(hooks[5],jumpSite,(void*)jumpHook,jumpLen) ||
       !prepare(hooks[6],sigs[11].address,(void*)mouseScaleStub,34)) {
        discard(); log("ABORT: trampoline allocation/protection failure; no patches"); reportPatches(); return;
    }
    originalStart=(SprintFn)hooks[0].trampoline;
    originalStop=(SprintFn)hooks[1].trampoline;
    originalUpdate=(UpdateFn)hooks[2].trampoline;
    originalStartWalk=(SprintFn)hooks[3].trampoline;
    nativeStopWalk=(SprintFn)sigs[4].address;
    nativeCrouchStand=(CrouchFn)sigs[5].address;
    originalToggleZoom=(SprintFn)hooks[4].trampoline;
    nativeStartZoom=(SprintFn)sigs[7].address;
    nativeStopZoom=(SprintFn)sigs[8].address;
    nativeShouldCrouch=(CrouchFn)sigs[9].address;
    originalJump=(JumpFn)hooks[5].trampoline;
    mouseContinue=sigs[11].address+34;
    // Prepare all protections before writing any jump. Loader must initialize before gameplay.
    for(auto& h:hooks) {
        if(!VirtualProtect(h.site,h.len,0x40,&h.oldProtect)) { discard(); log("ABORT: code protection failure; no patches"); reportPatches(); return; }
        h.writable=true;
    }
    for(auto& h:hooks) { jump(h.site,h.target); for(unsigned i=5;i<h.len;i++) h.site[i]=0x90; }
    for(auto& h:hooks) {
        if(!FlushInstructionCache(GetCurrentProcess(),h.site,h.len)) log("WARNING: instruction cache flush failed");
        U32 old; if(!VirtualProtect(h.site,h.len,h.oldProtect,&old)) log("WARNING: could not restore code protection");
        h.writable=false;
    }
    for(unsigned i=0;i<7;++i) if(i!=5) patches[i].applied=*patches[i].enabled;
    installViewPatches();
    reportPatches();
}
extern "C" int WIN DllMain(Handle module,U32 reason,void*) {
    if(reason==1) { DisableThreadLibraryCalls(module); install(module); }
    if(reason==0 && logFile!=(Handle)-1) { CloseHandle(logFile); logFile=(Handle)-1; }
    return 1;
}
