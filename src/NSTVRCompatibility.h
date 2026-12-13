// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "NSTVRCallPatch.h"

namespace NSTVR {
struct Vrik {
    virtual unsigned getBuildNumber()=0;
    virtual double getSettingDouble(const char*)=0;
};
inline Vrik* API() {
    if(!REL::Module::IsVR()) return nullptr;
    static Vrik* api=[] {
        struct Message {void*(*getAPI)(unsigned)=nullptr;} message;
        if(const auto* messaging=SKSE::GetMessagingInterface())
            messaging->Dispatch(0xF2AFAEE6,&message,sizeof(Message*),"VRIK");
        return message.getAPI?static_cast<Vrik*>(message.getAPI(1)):nullptr;
    }();
    return api && api->getBuildNumber()>=80123?api:nullptr;
}
inline bool ExactVrik(HMODULE module) {
    wchar_t path[32768]{};if(!GetModuleFileNameW(module,path,32768))return false;
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    std::uint64_t hash=14695981039346656037ull;unsigned char buf[4096];DWORD n=0;bool ok=true;
    for(;;) {if(!ReadFile(f,buf,sizeof(buf),&n,nullptr)){ok=false;break;}if(!n)break;for(DWORD i=0;i<n;++i)hash=(hash^buf[i])*1099511628211ull;}
    CloseHandle(f);
    if(!ok || hash!=6410323341883604371ull)return false;
    auto* base=reinterpret_cast<const unsigned char*>(module);
    IMAGE_DOS_HEADER dos{};SIZE_T read=0;
    if(!ReadProcessMemory(GetCurrentProcess(),base,&dos,sizeof(dos),&read) || dos.e_magic!=IMAGE_DOS_SIGNATURE || dos.e_lfanew<=0 || dos.e_lfanew>4096)return false;
    IMAGE_NT_HEADERS64 nt{};
    if(!ReadProcessMemory(GetCurrentProcess(),base+dos.e_lfanew,&nt,sizeof(nt),&read) || nt.Signature!=IMAGE_NT_SIGNATURE || nt.OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC || nt.FileHeader.TimeDateStamp!=1791933149 || nt.OptionalHeader.SizeOfImage!=1183744)return false;
    const auto& dir=nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
    if(dir.VirtualAddress>=1183744 || dir.Size>1183744-dir.VirtualAddress || dir.Size>4096)return false;
    constexpr unsigned char identity[]={0x52,0x53,0x44,0x53,0xd2,0x5f,0xc5,0xc1,0x7d,0xe8,0x52,0x4f,0xb3,0xca,0xae,0x1f,0x06,0x1b,0xcb,0xb3,1,0,0,0};
    for(unsigned i=0;i<dir.Size/sizeof(IMAGE_DEBUG_DIRECTORY);++i) {
        IMAGE_DEBUG_DIRECTORY entry{};
        if(!ReadProcessMemory(GetCurrentProcess(),base+dir.VirtualAddress+i*sizeof(entry),&entry,sizeof(entry),&read))return false;
        if(entry.Type!=IMAGE_DEBUG_TYPE_CODEVIEW || entry.SizeOfData<sizeof(identity) || entry.AddressOfRawData>1183744-sizeof(identity))continue;
        unsigned char bytes[sizeof(identity)]{};
        if(ReadProcessMemory(GetCurrentProcess(),base+entry.AddressOfRawData,bytes,sizeof(bytes),&read) && std::memcmp(bytes,identity,sizeof(bytes))==0)return true;
    }
    return false;
}
} // namespace NSTVR
