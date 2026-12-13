// SPDX-License-Identifier: GPL-3.0-only
#pragma once
namespace NSTVR {
inline void* Relay(std::uintptr_t site,void* destination) {
    SYSTEM_INFO si{};GetSystemInfo(&si);
    const auto gran=static_cast<std::uintptr_t>(si.dwAllocationGranularity);
    const auto center=site&~(gran-1);
    for(std::uintptr_t delta=gran;delta<0x70000000;delta+=gran) {
        for(unsigned side=0;side<2;++side) {
            const auto address=side ? center+delta : (center>delta ? center-delta : 0);
            if(!address)continue;
            auto* p=static_cast<unsigned char*>(VirtualAlloc(reinterpret_cast<void*>(address),4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
            if(!p)continue;
            const std::int64_t distance=reinterpret_cast<std::uintptr_t>(p)-(site+5);
            if(distance<INT32_MIN || distance>INT32_MAX){VirtualFree(p,0,MEM_RELEASE);continue;}
            unsigned char code[14]={0xff,0x25,0,0,0,0};std::memcpy(code+6,&destination,sizeof(destination));std::memcpy(p,code,sizeof(code));
            DWORD old=0;
            if(!VirtualProtect(p,4096,PAGE_EXECUTE_READ,&old) || !FlushInstructionCache(GetCurrentProcess(),p,sizeof(code))){VirtualFree(p,0,MEM_RELEASE);return nullptr;}
            return p;
        }
    }
    return nullptr;
}
inline bool PatchCall(std::uintptr_t base,unsigned rva,const unsigned char (&expected)[5],void* thunk) {
    auto* site=reinterpret_cast<unsigned char*>(base+rva);unsigned char current[5]{};SIZE_T n=0;
    if(!ReadProcessMemory(GetCurrentProcess(),site,current,5,&n) || n!=5 || std::memcmp(current,expected,5))return false;
    auto* relay=Relay(reinterpret_cast<std::uintptr_t>(site),thunk);if(!relay)return false;
    DWORD old=0;if(!VirtualProtect(site,5,PAGE_EXECUTE_READWRITE,&old)){VirtualFree(relay,0,MEM_RELEASE);return false;}
    if(std::memcmp(site,expected,5)) {DWORD ignored=0;VirtualProtect(site,5,old,&ignored);VirtualFree(relay,0,MEM_RELEASE);return false;}
    unsigned char patch[5]={0xe8};const auto displacement=static_cast<std::int32_t>(reinterpret_cast<std::uintptr_t>(relay)-(reinterpret_cast<std::uintptr_t>(site)+5));std::memcpy(patch+1,&displacement,4);
    std::memcpy(site,patch,5);
    const bool flushed=FlushInstructionCache(GetCurrentProcess(),site,5)!=0;
    DWORD ignored=0;const bool protectedAgain=VirtualProtect(site,5,old,&ignored)!=0;
    if(!flushed || !protectedAgain) {
        DWORD rollbackOld=0;
        if(VirtualProtect(site,5,PAGE_EXECUTE_READWRITE,&rollbackOld)) {
            std::memcpy(site,expected,5);FlushInstructionCache(GetCurrentProcess(),site,5);VirtualProtect(site,5,old,&ignored);
        }
        // Keep relay valid even if an instruction was fetched before rollback.
        spdlog::error("[VR] callsite=+{:X} installation failed rollback requested flush={} protection={}",rva,flushed,protectedAgain);return false;
    }
    spdlog::debug("[VR] callsite=+{:X} installed=true chainedOriginal=true noSKSETrampoline=true",rva);return true;
}
}
