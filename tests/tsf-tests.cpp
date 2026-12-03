#include "text-store.h"
#include "isolated-thread.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <chrono>

class UIHost final:public ITfUIElementSink {
    ULONG refs_=1;
public:
    unsigned shown=0,updates=0,ended=0;DWORD last=0;
    STDMETHODIMP QueryInterface(REFIID iid,void** out)override{if(!out)return E_POINTER;*out=nullptr;if(iid==IID_IUnknown||iid==IID_ITfUIElementSink)*out=this;if(!*out)return E_NOINTERFACE;AddRef();return S_OK;}
    STDMETHODIMP_(ULONG) AddRef()override{return ++refs_;}STDMETHODIMP_(ULONG) Release()override{ULONG n=--refs_;if(!n)delete this;return n;}
    STDMETHODIMP BeginUIElement(DWORD id,BOOL* show)override{if(!show)return E_POINTER;*show=FALSE;last=id;++shown;return S_OK;}
    STDMETHODIMP UpdateUIElement(DWORD)override{++updates;return S_OK;}
    STDMETHODIMP EndUIElement(DWORD)override{++ended;return S_OK;}
};
static void Pump(){for(int i=0;i<20;++i){MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}Sleep(1);}}
static int passed=0,failed=0;
static TextStore* diagnosticStore=nullptr;
static void Check(bool condition,const char* label){if(condition)++passed;else{++failed;std::cerr<<"FAIL "<<label;if(diagnosticStore)std::cerr<<" synthetic text="<<Utf8(diagnosticStore->text)<<" selection="<<diagnosticStore->start<<","<<diagnosticStore->end;std::cerr<<"\n";}}
static void HR(HRESULT result,const char* label){if(FAILED(result)){std::cerr<<label<<" HRESULT "<<std::hex<<static_cast<unsigned>(result)<<std::dec<<"\n";throw label;}}
int wmain(int argc,wchar_t** argv){
    if(argc<3)return 2;HR(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED),"COM");
    wchar_t fullPath[32768]{};GetFullPathNameW(argv[1],32768,fullPath,nullptr);HMODULE dll=LoadLibraryExW(fullPath,nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!dll){std::cerr<<"DLL load error "<<GetLastError()<<"\n";return 2;}
    using FactoryFn=HRESULT(__stdcall*)(REFCLSID,REFIID,void**);using UnloadFn=HRESULT(__stdcall*)();
    auto factoryFn=reinterpret_cast<FactoryFn>(GetProcAddress(dll,"DllGetClassObject"));auto unloadFn=reinterpret_cast<UnloadFn>(GetProcAddress(dll,"DllCanUnloadNow"));
    HRESULT fatal=S_OK;unsigned scopes=0,uiShown=0,uiEnded=0;
    try{
        ComPtr<IClassFactory> factory;HR(factoryFn(IDM_CLSID,IID_IClassFactory,reinterpret_cast<void**>(factory.put())),"factory");
        ComPtr<ITfTextInputProcessorEx> service;HR(factory->CreateInstance(nullptr,IID_ITfTextInputProcessorEx,reinterpret_cast<void**>(service.put())),"service");
        ComPtr<ITfKeyEventSink> keys;HR(service->QueryInterface(IID_ITfKeyEventSink,reinterpret_cast<void**>(keys.put())),"keys");
        ComPtr<ITfThreadMgr> manager;HR(CoCreateInstance(CLSID_TF_ThreadMgr,nullptr,CLSCTX_INPROC_SERVER,IID_ITfThreadMgr,reinterpret_cast<void**>(manager.put())),"thread manager");
        ComPtr<ITfThreadMgrEx> managerEx;HR(manager->QueryInterface(IID_ITfThreadMgrEx,reinterpret_cast<void**>(managerEx.put())),"extended manager");
        TfClientId client=0;HR(managerEx->ActivateEx(&client,TF_TMAE_NOACTIVATETIP),"isolated thread activate");
        ComPtr<ITfSource> source;HR(manager->QueryInterface(IID_ITfSource,reinterpret_cast<void**>(source.put())),"thread source");ComPtr<UIHost> ui;ui.attach(new UIHost);DWORD cookie=0;HR(source->AdviseSink(IID_ITfUIElementSink,ui.get(),&cookie),"UI-less sink");
        ComPtr<TextStore> store;store.attach(new TextStore);diagnosticStore=store.get();ComPtr<TextStore> other;other.attach(new TextStore);
        store->window=CreateWindowExW(0,L"STATIC",L"IDM isolated TSF test",WS_OVERLAPPED,0,0,800,600,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);other->window=store->window;
        ComPtr<ITfDocumentMgr> doc,doc2;HR(manager->CreateDocumentMgr(doc.put()),"document");HR(manager->CreateDocumentMgr(doc2.put()),"second document");ComPtr<ITfContext> context,context2;TfEditCookie initial=0;
        HR(doc->CreateContext(client,0,static_cast<ITextStoreACP*>(store.get()),context.put(),&initial),"context");HR(doc->Push(context.get()),"context push");
        HR(doc2->CreateContext(client,0,static_cast<ITextStoreACP*>(other.get()),context2.put(),&initial),"second context");HR(doc2->Push(context2.get()),"second context push");
        HR(manager->SetFocus(doc.get()),"focus");
        ComPtr<ITfClientId> clientIds;HR(manager->QueryInterface(IID_ITfClientId,reinterpret_cast<void**>(clientIds.put())),"client ids");TfClientId tipClient=0;HR(clientIds->GetClientId(IDM_CLSID,&tipClient),"TIP client id");
        ComPtr<IsolatedThread> isolated;isolated.attach(new IsolatedThread(manager.get()));
        HR(service->ActivateEx(isolated.get(),tipClient,0),"TIP activate");keys->OnSetFocus(TRUE);
        BYTE keyboard[256]{};GetKeyboardState(keyboard);BYTE clean[256]{};SetKeyboardState(clean);
        auto key=[&](WPARAM vk,ITfContext* c=nullptr){if(!c)c=context.get();BOOL tested=FALSE,eaten=FALSE;unsigned mutations=store->mutations;keys->OnTestKeyDown(c,vk,0,&tested);keys->OnTestKeyDown(c,vk,0,&tested);Check(store->mutations==mutations,"test callbacks never edit");if(tested)HR(keys->OnKeyDown(c,vk,0,&eaten),"keydown");Pump();return eaten!=FALSE;};
        auto type=[&](const std::string& text){for(char c:text)Check(key(static_cast<WPARAM>(c-'a'+'A')),"letter handled by TIP");};
        ComPtr<ITfCandidateListUIElementBehavior> staleUI;
        type("nihao");Check(store->text==L"nihao","real TSF composition visible");
        {ComPtr<ITfUIElementMgr> um;manager->QueryInterface(IID_ITfUIElementMgr,reinterpret_cast<void**>(um.put()));ComPtr<ITfUIElement> element;HR(um->GetUIElement(ui->last,element.put()),"UI snapshot");ComPtr<ITfCandidateListUIElement> list;HR(element->QueryInterface(IID_ITfCandidateListUIElement,reinterpret_cast<void**>(list.put())),"candidate UI");element->QueryInterface(IID_ITfCandidateListUIElementBehavior,reinterpret_cast<void**>(staleUI.put()));UINT count=0;list->GetCount(&count);Check(count>0,"UI-less candidate count");BOOL visible=TRUE;element->IsShown(&visible);Check(!visible,"host UI-less decision respected");}
        Check(key(VK_SPACE)&&store->text==L"你好","real TSF Chinese commit exactly once");
        Check(!key(VK_SPACE)&&!key('1'),"idle space and digit pass to host");
        type("xuexi");Check(FAILED(staleUI->Finalize())&&store->text==L"你好xuexi","old UI cannot submit a new composition");staleUI.reset();Check(key(VK_TAB),"English layer key");Check(key('2')&&store->text==L"你好study","real TSF English commit");
        type("nihao");Check(key(VK_RETURN)&&store->text==L"你好studynihao","raw Enter is consumed");
        type("xuexi");Check(key(VK_ESCAPE)&&store->text==L"你好studynihao","cancel preserves previous committed text");
        store->HostSelection(2,7);type("xuexi");Check(key(VK_SPACE)&&store->text==L"你好学习nihao","host selection replaced by Chinese");
        store->HostSelection(static_cast<LONG>(store->text.size()),static_cast<LONG>(store->text.size()));type("nihaoma");Check(key(VK_SPACE)&&store->text==L"你好学习nihao你好ma","partial commit keeps remainder in TSF");Check(key(VK_SPACE)&&store->text.substr(store->text.size()-3)==L"你好吗","partial remainder confirmed");
        type("xuexi");HR(manager->SetFocus(doc2.get()),"focus other");Pump();keys->OnSetFocus(TRUE);Check(other->text.empty(),"no stale composition in new field");
        BOOL eaten=FALSE;keys->OnKeyDown(context.get(),'A',0,&eaten);Check(!eaten&&other->text.empty(),"old context rejected after focus change");
        Check(store->text.find(L"xuexi")==std::wstring::npos,"old unconfirmed preedit cancelled");
        HR(manager->SetFocus(doc.get()),"focus back");keys->OnSetFocus(TRUE);
        store->readonly=true;Check(!key('A'),"read-only host bypassed");store->readonly=false;
        ComPtr<ITfCompartmentMgr> compartments;HR(context->QueryInterface(IID_ITfCompartmentMgr,reinterpret_cast<void**>(compartments.put())),"compartments");ComPtr<ITfCompartment> disabled;HR(compartments->GetCompartment(GUID_COMPARTMENT_KEYBOARD_DISABLED,disabled.put()),"disabled compartment");VARIANT v{};v.vt=VT_I4;v.lVal=1;HR(disabled->SetValue(client,&v),"disable host");Check(!key('A'),"disabled context bypassed");v.lVal=0;HR(disabled->SetValue(client,&v),"enable host");
        type("nihao");key(VK_TAB);key(VK_ESCAPE);key(VK_ESCAPE);
        const auto beforeSensitive=store->text;store->scope=IS_PASSWORD;unsigned beforeWrites=store->mutations;
        Check(!key('A')&&store->text==beforeSensitive&&store->mutations==beforeWrites,"InputScope password never consumed or edited");
        store->scope=IS_PRIVATE;type("xuexi");Check(!key(VK_TAB)&&store->text==beforeSensitive+L"xuexi","private scope disallows English selection");store->scope=IS_DEFAULT;
        const auto beforePolicyChange=store->text;type("xuexi");key(VK_TAB);store->scope=IS_PRIVATE;Check(key(VK_SPACE)&&store->text==beforePolicyChange+L"xuexi","privacy transition never commits stale English");key(VK_ESCAPE);store->scope=IS_DEFAULT;
        BYTE ctrl[256]{};ctrl[VK_CONTROL]=0x80;SetKeyboardState(ctrl);Check(!key(VK_SPACE),"Ctrl Space remains host shortcut");SetKeyboardState(clean);
        type("xuexi");SetKeyboardState(ctrl);Check(!key('C')&&store->text==beforeSensitive+L"xuexixuexi","Ctrl C finalizes raw then passes");SetKeyboardState(clean);
        BOOL shiftEaten=FALSE;keys->OnKeyDown(context.get(),VK_SHIFT,0,&shiftEaten);keys->OnKeyUp(context.get(),VK_SHIFT,0,&shiftEaten);Check(!key('A'),"Shift tap switches to direct mode");
        keys->OnKeyDown(context.get(),VK_SHIFT,0,&shiftEaten);keys->OnKeyUp(context.get(),VK_SHIFT,0,&shiftEaten);Check(key('A'),"second Shift tap restores Chinese");key(VK_ESCAPE);
        BYTE shift[256]{};shift[VK_SHIFT]=0x80;SetKeyboardState(shift);BOOL testShift=FALSE;
        keys->OnTestKeyDown(context.get(),VK_SHIFT,0,&testShift);Check(testShift,"Shift test requests real callback without editing");keys->OnKeyDown(context.get(),VK_SHIFT,0,&shiftEaten);
        Check(!key('A'),"Shift A is host uppercase");SetKeyboardState(clean);keys->OnTestKeyUp(context.get(),VK_SHIFT,0,&testShift);Check(!testShift,"Shift chord cancels tap before key up");Check(key('A'),"Shift A did not switch mode");key(VK_ESCAPE);
        BYTE caps[256]{};caps[VK_CAPITAL]=1;SetKeyboardState(caps);Check(!key('A'),"CapsLock idle bypass");SetKeyboardState(clean);
        store->denySync=true;Check(key('X'),"asynchronous edit fallback accepts a letter");key(VK_ESCAPE);store->denySync=false;
        Check(ui->shown>0&&ui->ended>0,"TSF UI-less lifecycle used");
        // Preserve and restore thread keyboard state; never call SendInput or install profiles.
        SetKeyboardState(keyboard);scopes=store->scopeReads;uiShown=ui->shown;uiEnded=ui->ended;
        HR(service->Deactivate(),"TIP deactivate");keys.reset();service.reset();factory.reset();Pump();
        Check(unloadFn()==S_OK,"DLL has no live COM objects after deactivation");
        source->UnadviseSink(cookie);manager->SetFocus(nullptr);doc->Pop(TF_POPF_ALL);doc2->Pop(TF_POPF_ALL);manager->Deactivate();DestroyWindow(store->window);
    }catch(const char*){fatal=E_FAIL;}catch(...){fatal=E_UNEXPECTED;}
    std::ofstream report(argv[2],std::ios::binary);report<<"{\n  \"kind\": \"real-Windows-TSF-manager-isolated-ITextStoreACP-host\",\n  \"keySinkSubscription\": \"test-proxy-not-system-routing\",\n  \"editSessions\": \"real-Windows-TSF-RequestEditSession\",\n  \"passed\": "<<passed<<",\n  \"failed\": "<<failed<<",\n  \"fatalHresult\": "<<static_cast<unsigned>(fatal)<<",\n  \"uiLessBegins\": "<<uiShown<<",\n  \"uiLessEnds\": "<<uiEnded<<",\n  \"inputScopeReads\": "<<scopes<<",\n  \"registrationModified\": false,\n  \"otherApplicationsVerified\": false\n}\n";
    std::cout<<"TSF: "<<passed<<" passed, "<<failed<<" failed; fatal "<<static_cast<unsigned>(fatal)<<"\n";FreeLibrary(dll);CoUninitialize();return failed||FAILED(fatal)?1:0;
}
