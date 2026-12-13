#include <string>
static const std::wstring& modRoot(){
    static const std::wstring root=[](){
        wchar_t path[MAX_PATH]={};
        GetModuleFileNameW(nullptr,path,MAX_PATH);
        std::wstring game(path);
        return game.substr(0,game.find_last_of(L"\\"))+L"\\Remastered\\";
    }();
    return root;
}
#define SURFACE_PATH (modRoot()+L"surfaces.bin").c_str()
#define PREF_PATH (modRoot()+L"Session\\session.ini").c_str()
#define REPORT_PATH (modRoot()+L"render.log").c_str()
