#include "tip.h"
#include <new>
HMODULE g_module=nullptr;
std::atomic<long> g_objects{0};
static std::atomic<long> locks{0};
class ClassFactory final:public IClassFactory {
    std::atomic<ULONG> refs_{1};
public:
    ClassFactory(){++g_objects;}~ClassFactory(){--g_objects;}
    STDMETHODIMP QueryInterface(REFIID iid,void** out)override{if(!out)return E_POINTER;*out=nullptr;if(iid==IID_IUnknown||iid==IID_IClassFactory)*out=this;if(!*out)return E_NOINTERFACE;AddRef();return S_OK;}
    STDMETHODIMP_(ULONG) AddRef()override{return ++refs_;}STDMETHODIMP_(ULONG) Release()override{ULONG n=--refs_;if(!n)delete this;return n;}
    STDMETHODIMP CreateInstance(IUnknown* outer,REFIID iid,void** out)override{if(!out)return E_POINTER;*out=nullptr;if(outer)return CLASS_E_NOAGGREGATION;try{auto service=new TextService;HRESULT hr=service->QueryInterface(iid,out);service->Release();return hr;}catch(...){return E_OUTOFMEMORY;}}
    STDMETHODIMP LockServer(BOOL lock)override{if(lock)++locks;else --locks;return S_OK;}
};
BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,void*){if(reason==DLL_PROCESS_ATTACH){g_module=instance;DisableThreadLibraryCalls(instance);}return TRUE;}
extern "C" HRESULT __stdcall DllGetClassObject(REFCLSID clsid,REFIID iid,void** out){if(!out)return E_POINTER;*out=nullptr;if(clsid!=IDM_CLSID)return CLASS_E_CLASSNOTAVAILABLE;auto factory=new(std::nothrow)ClassFactory;if(!factory)return E_OUTOFMEMORY;HRESULT hr=factory->QueryInterface(iid,out);factory->Release();return hr;}
extern "C" HRESULT __stdcall DllCanUnloadNow(){return g_objects==0&&locks==0?S_OK:S_FALSE;}

namespace {
constexpr wchar_t COM_KEY[]=L"Software\\Classes\\CLSID\\{9DD61541-632B-4EE8-8327-84753FF6CD98}";
const GUID* categories[]={&GUID_TFCAT_TIP_KEYBOARD,&GUID_TFCAT_DISPLAYATTRIBUTEPROVIDER,&GUID_TFCAT_TIPCAP_UIELEMENTENABLED};
HRESULT PutString(HKEY root,const std::wstring& path,const wchar_t* name,const std::wstring& value){HKEY key=nullptr;LONG error=RegCreateKeyExW(root,path.c_str(),0,nullptr,0,KEY_SET_VALUE,nullptr,&key,nullptr);if(error)return HRESULT_FROM_WIN32(error);error=RegSetValueExW(key,name,0,REG_SZ,reinterpret_cast<const BYTE*>(value.c_str()),static_cast<DWORD>((value.size()+1)*sizeof(wchar_t)));RegCloseKey(key);return HRESULT_FROM_WIN32(error);}
HRESULT Remove(HKEY root){
    ComPtr<ITfInputProcessorProfileMgr> profiles;HRESULT hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_ITfInputProcessorProfileMgr,reinterpret_cast<void**>(profiles.put()));
    HRESULT first=S_OK;
    if(SUCCEEDED(hr)){hr=profiles->UnregisterProfile(IDM_CLSID,IDM_LANG,IDM_PROFILE,0);if(FAILED(hr)&&hr!=E_INVALIDARG)first=hr;}else first=hr;
    ComPtr<ITfCategoryMgr> cats;hr=CoCreateInstance(CLSID_TF_CategoryMgr,nullptr,CLSCTX_INPROC_SERVER,IID_ITfCategoryMgr,reinterpret_cast<void**>(cats.put()));
    if(SUCCEEDED(hr)){for(auto cat:categories){hr=cats->UnregisterCategory(IDM_CLSID,*cat,IDM_CLSID);if(FAILED(hr)&&SUCCEEDED(first))first=hr;}}
    else if(SUCCEEDED(first))first=hr;
    LONG error=RegDeleteTreeW(root,COM_KEY);if(error!=ERROR_SUCCESS&&error!=ERROR_FILE_NOT_FOUND&&SUCCEEDED(first))first=HRESULT_FROM_WIN32(error);
    return first;
}
HRESULT Register(HKEY root){
    wchar_t module[32768]{};DWORD n=GetModuleFileNameW(g_module,module,32768);if(!n||n>=32768)return HRESULT_FROM_WIN32(GetLastError());
    HRESULT hr=PutString(root,COM_KEY,nullptr,IDM_NAME);if(SUCCEEDED(hr))hr=PutString(root,std::wstring(COM_KEY)+L"\\InprocServer32",nullptr,module);
    if(SUCCEEDED(hr))hr=PutString(root,std::wstring(COM_KEY)+L"\\InprocServer32",L"ThreadingModel",L"Apartment");
    if(FAILED(hr)){RegDeleteTreeW(root,COM_KEY);return hr;}
    ComPtr<ITfInputProcessorProfileMgr> profiles;hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_ITfInputProcessorProfileMgr,reinterpret_cast<void**>(profiles.put()));
    if(SUCCEEDED(hr))hr=profiles->RegisterProfile(IDM_CLSID,IDM_LANG,IDM_PROFILE,IDM_NAME,static_cast<ULONG>(wcslen(IDM_NAME)),module,n,0,nullptr,0,FALSE,0);
    ComPtr<ITfCategoryMgr> cats;if(SUCCEEDED(hr))hr=CoCreateInstance(CLSID_TF_CategoryMgr,nullptr,CLSCTX_INPROC_SERVER,IID_ITfCategoryMgr,reinterpret_cast<void**>(cats.put()));
    if(SUCCEEDED(hr))for(auto cat:categories){hr=cats->RegisterCategory(IDM_CLSID,*cat,IDM_CLSID);if(FAILED(hr))break;}
    if(FAILED(hr))Remove(root);return hr;
}
HRESULT WithCom(bool add,HKEY root){HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(init)&&init!=RPC_E_CHANGED_MODE)return init;HRESULT hr=add?Register(root):Remove(root);if(SUCCEEDED(init))CoUninitialize();return hr;}
}
extern "C" HRESULT __stdcall DllRegisterServer(){return WithCom(true,HKEY_LOCAL_MACHINE);}
extern "C" HRESULT __stdcall DllUnregisterServer(){return WithCom(false,HKEY_LOCAL_MACHINE);}
// Test registration is explicit and separate from the installer's machine registration.
extern "C" HRESULT __stdcall DllInstall(BOOL add,LPCWSTR command){if(!command||wcscmp(command,L"user-test")!=0)return E_INVALIDARG;return WithCom(add!=FALSE,HKEY_CURRENT_USER);}
