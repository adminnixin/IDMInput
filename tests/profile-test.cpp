#include "../native/common.h"
#include <fstream>
#include <iostream>

static bool Exists(HKEY root,const wchar_t* key){HKEY handle=nullptr;LONG error=RegOpenKeyExW(root,key,0,KEY_READ,&handle);if(handle)RegCloseKey(handle);return error==ERROR_SUCCESS;}
static bool Enumerated(ITfInputProcessorProfileMgr* profiles){ComPtr<IEnumTfInputProcessorProfiles> enumerator;if(FAILED(profiles->EnumProfiles(IDM_LANG,enumerator.put())))return false;TF_INPUTPROCESSORPROFILE item{};ULONG got=0;while(enumerator->Next(1,&item,&got)==S_OK&&got)if(item.clsid==IDM_CLSID&&item.guidProfile==IDM_PROFILE)return true;return false;}
int wmain(int argc,wchar_t** argv){
    if(argc!=3)return 2;
    constexpr wchar_t key[]=L"Software\\Classes\\CLSID\\{9DD61541-632B-4EE8-8327-84753FF6CD98}";
    HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(init))return 2;
    ComPtr<ITfInputProcessorProfileMgr> profiles;HRESULT hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_ITfInputProcessorProfileMgr,reinterpret_cast<void**>(profiles.put()));
    if(FAILED(hr)||Exists(HKEY_CURRENT_USER,key)||Exists(HKEY_LOCAL_MACHINE,key)||Enumerated(profiles.get())){std::cerr<<"Profile test aborted: product already registered or TSF unavailable\n";return 2;}
    wchar_t full[32768]{};GetFullPathNameW(argv[1],32768,full,nullptr);HMODULE module=LoadLibraryExW(full,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);if(!module)return 2;
    using InstallFn=HRESULT(__stdcall*)(BOOL,LPCWSTR);auto install=reinterpret_cast<InstallFn>(GetProcAddress(module,"DllInstall"));if(!install)return 2;
    HRESULT registration=install(TRUE,L"user-test");bool found=SUCCEEDED(registration)&&Enumerated(profiles.get());bool comCreated=false;
    if(SUCCEEDED(registration)){ComPtr<ITfTextInputProcessorEx> tip;HRESULT create=CoCreateInstance(IDM_CLSID,nullptr,CLSCTX_INPROC_SERVER,IID_ITfTextInputProcessorEx,reinterpret_cast<void**>(tip.put()));comCreated=SUCCEEDED(create);}
    // Never activate, enable, set-default, or InstallLayoutOrTip during this test.
    HRESULT removal=install(FALSE,L"user-test");bool clean=!Exists(HKEY_CURRENT_USER,key)&&!Enumerated(profiles.get());
    std::ofstream report(argv[2],std::ios::binary);report<<"{\n  \"kind\": \"temporary-current-user-COM-and-TSF-profile-registration\",\n  \"registerHresult\": "<<static_cast<unsigned>(registration)<<",\n  \"profileEnumerated\": "<<(found?"true":"false")<<",\n  \"comActivationSucceeded\": "<<(comCreated?"true":"false")<<",\n  \"unregisterHresult\": "<<static_cast<unsigned>(removal)<<",\n  \"registrationRemoved\": "<<(clean?"true":"false")<<",\n  \"inputMethodEnabled\": false,\n  \"defaultInputMethodChanged\": false\n}\n";
    std::cout<<"Profile register HRESULT "<<std::hex<<static_cast<unsigned>(registration)<<", unregister "<<static_cast<unsigned>(removal)<<std::dec<<", found "<<found<<", COM "<<comCreated<<", clean "<<clean<<"\n";
    profiles.reset();FreeLibrary(module);CoUninitialize();return SUCCEEDED(registration)&&found&&comCreated&&clean?0:1;
}
