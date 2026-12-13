// Experimental x86 DXVK bridge. Never load a user-selected path or a system-wide override.
#include <wincrypt.h>
#include <memory>
#pragma comment(lib, "crypt32.lib")

static HMODULE loadDxvk(){
    const auto path=modRoot()+L"Session\\DXVK32.dll";
    HANDLE file=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(file==INVALID_HANDLE_VALUE){report("DXVK unavailable: runtime missing");return nullptr;}
    // Keep the read lock until LoadLibrary returns. Pin the exact upstream x32 image.
    constexpr DWORD length=8101888;
    const BYTE expected[]={
        0xa5,0x5b,0x39,0x77,0xbe,0x2d,0x07,0x72,0xac,0xde,0xca,0xb9,0xc8,0xdd,0x77,0x73,
        0x7c,0xa7,0x96,0x48,0x2c,0xc9,0x15,0x3e,0xbd,0x98,0xe4,0xa9,0x15,0xbc,0xfa,0x99};
    BYTE digest[32]={};
    DWORD size=sizeof(digest),count=0;
    LARGE_INTEGER bytes={};
    std::unique_ptr<BYTE[]> blob(new(std::nothrow) BYTE[length]);
    bool valid=blob&&GetFileSizeEx(file,&bytes)&&bytes.QuadPart==length&&
        ReadFile(file,blob.get(),length,&count,nullptr)&&count==length&&
        CryptHashCertificate2(L"SHA256",0,nullptr,blob.get(),length,digest,&size)&&
        size==sizeof(expected)&&!memcmp(digest,expected,size);
    blob.reset();
    HMODULE module=nullptr;
    if(!valid)report("DXVK unavailable: runtime integrity check failed");
    else if(!LoadLibraryExW(L"vulkan-1.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32))
        report("DXVK unavailable: no system Vulkan loader (%lu)",GetLastError());
    else {
        // Only affects the game process. Keep DXVK's own log out of the game directory.
        SetEnvironmentVariableW(L"DXVK_LOG_PATH",L"none");
        module=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!module)report("DXVK unavailable: load error %lu",GetLastError());
    }
    CloseHandle(file);
    return module;
}

static IDirect3D9* tryVulkan(UINT version){
    static HMODULE runtime=loadDxvk();
    if(!runtime)return nullptr;
    using Factory=IDirect3D9* (WINAPI*)(UINT);
    auto create=reinterpret_cast<Factory>(GetProcAddress(runtime,"Direct3DCreate9"));
    auto* api=create?create(version):nullptr;
    if(!api||!api->GetAdapterCount()){
        if(api)api->Release();
        report("DXVK unavailable: no compatible adapter");
        return nullptr;
    }
    D3DADAPTER_IDENTIFIER9 gpu={};
    api->GetAdapterIdentifier(0,0,&gpu);
    report("Backend=Vulkan DXVK=3.2.1 adapter0=%s",gpu.Description);
    return api;
}
