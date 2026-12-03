#include "tip.h"
#include <new>
#include <olectl.h>

class ModeButton final:public ITfLangBarItemButton,public ITfSource {
    std::atomic<ULONG> refs_{1};TextService* service_;ComPtr<ITfLangBarItemSink> sink_;TF_LANGBARITEMINFO info_{};
public:
    explicit ModeButton(TextService* s):service_(s){++g_objects;info_.clsidService=IDM_CLSID;info_.guidItem=GUID_LBI_INPUTMODE;info_.dwStyle=TF_LBI_STYLE_BTN_MENU|TF_LBI_STYLE_SHOWNINTRAY;wcscpy_s(info_.szDescription,L"IDM 输入模式");}
    ~ModeButton(){--g_objects;}
    void detach(){service_=nullptr;sink_.reset();}
    void changed(){if(sink_)sink_->OnUpdate(TF_LBI_TEXT|TF_LBI_TOOLTIP|TF_LBI_ICON);}
    STDMETHODIMP QueryInterface(REFIID iid,void** out)override{if(!out)return E_POINTER;*out=nullptr;if(iid==IID_IUnknown||iid==IID_ITfLangBarItem||iid==IID_ITfLangBarItemButton)*out=static_cast<ITfLangBarItemButton*>(this);else if(iid==IID_ITfSource)*out=static_cast<ITfSource*>(this);if(!*out)return E_NOINTERFACE;AddRef();return S_OK;}
    STDMETHODIMP_(ULONG) AddRef()override{return ++refs_;}
    STDMETHODIMP_(ULONG) Release()override{ULONG n=--refs_;if(!n)delete this;return n;}
    STDMETHODIMP GetInfo(TF_LANGBARITEMINFO* out)override{if(!out)return E_POINTER;*out=info_;return S_OK;}
    STDMETHODIMP GetStatus(DWORD* out)override{if(!out)return E_POINTER;*out=0;return S_OK;}
    STDMETHODIMP Show(BOOL)override{return S_OK;}
    STDMETHODIMP GetTooltipString(BSTR* out)override{if(!out)return E_POINTER;*out=SysAllocString(L"IDM：学习中文 / 专注中文 / 英文直通");return *out?S_OK:E_OUTOFMEMORY;}
    STDMETHODIMP OnClick(TfLBIClick click,POINT,const RECT*)override{if(service_&&click==TF_LBI_CLK_LEFT)service_->ToggleMode(service_->direct_?0:2);return S_OK;}
    STDMETHODIMP InitMenu(ITfMenu* menu)override{if(!menu||!service_)return E_INVALIDARG;
        const wchar_t* labels[]={L"中文学习（英文提示）",L"中文专注（隐藏英文）",L"英文直通"};
        for(unsigned i=0;i<3;++i){DWORD checked=((i==2&&service_->direct_)||(i==1&&!service_->direct_&&service_->focusOnly_)||(i==0&&!service_->direct_&&!service_->focusOnly_))?TF_LBMENUF_CHECKED:0;HRESULT hr=menu->AddMenuItem(i,checked,nullptr,nullptr,labels[i],static_cast<ULONG>(wcslen(labels[i])),nullptr);if(FAILED(hr))return hr;}return S_OK;}
    STDMETHODIMP OnMenuSelect(UINT id)override{if(!service_||id>2)return E_INVALIDARG;service_->ToggleMode(id);return S_OK;}
    STDMETHODIMP GetIcon(HICON* out)override{if(!out)return E_POINTER;*out=static_cast<HICON>(LoadImageW(g_module,MAKEINTRESOURCEW(1),IMAGE_ICON,16,16,0));return *out?S_OK:E_FAIL;}
    STDMETHODIMP GetText(BSTR* out)override{if(!out)return E_POINTER;const wchar_t* s=service_&&service_->direct_?L"EN":service_&&service_->focusOnly_?L"中":L"学";*out=SysAllocString(s);return *out?S_OK:E_OUTOFMEMORY;}
    STDMETHODIMP AdviseSink(REFIID iid,IUnknown* object,DWORD* cookie)override{if(!object||!cookie)return E_POINTER;if(iid!=IID_ITfLangBarItemSink)return CONNECT_E_CANNOTCONNECT;if(sink_)return CONNECT_E_ADVISELIMIT;HRESULT hr=object->QueryInterface(iid,reinterpret_cast<void**>(sink_.put()));if(SUCCEEDED(hr))*cookie=1;return hr;}
    STDMETHODIMP UnadviseSink(DWORD cookie)override{if(cookie!=1||!sink_)return CONNECT_E_NOCONNECTION;sink_.reset();return S_OK;}
};

class EditSession final:public ITfEditSession {
    std::atomic<ULONG> refs_{1};TextService* service_;ComPtr<ITfContext> context_;idm::Input input_;
    uint64_t epoch_;std::shared_ptr<CompositionLease> cleanup_;bool layout_=false;
public:
    bool consumed=true;HRESULT result=E_PENDING;
    EditSession(TextService* s,ITfContext* c,idm::Input input,uint64_t epoch):service_(s),context_(c),input_(input),epoch_(epoch){s->AddRef();++g_objects;}
    ~EditSession(){service_->Release();--g_objects;}
    void cleanup(std::shared_ptr<CompositionLease> lease){cleanup_=std::move(lease);}
    void layout(){layout_=true;}
    STDMETHODIMP QueryInterface(REFIID iid,void** out)override{if(!out)return E_POINTER;*out=nullptr;if(iid==IID_IUnknown||iid==IID_ITfEditSession)*out=static_cast<ITfEditSession*>(this);if(!*out)return E_NOINTERFACE;AddRef();return S_OK;}
    STDMETHODIMP_(ULONG) AddRef()override{return ++refs_;}
    STDMETHODIMP_(ULONG) Release()override{ULONG n=--refs_;if(!n)delete this;return n;}
    STDMETHODIMP DoEditSession(TfEditCookie ec)override{
        try {
            if(cleanup_){if(!cleanup_->live)return S_FALSE;ComPtr<ITfRange> range;HRESULT hr=cleanup_->composition->GetRange(range.put());
                service_->ending_=true;service_->editing_=true;
                if(SUCCEEDED(hr))hr=range->SetText(ec,0,L"",0);
                if(SUCCEEDED(hr)){ComPtr<ITfProperty> prop;if(SUCCEEDED(context_->GetProperty(GUID_PROP_ATTRIBUTE,prop.put())))prop->Clear(ec,range.get());hr=cleanup_->composition->EndComposition(ec);}
                service_->editing_=false;service_->ending_=false;
                if(SUCCEEDED(hr))cleanup_->live=false;return hr;
            }
            if(epoch_!=service_->epoch_||!service_->SameFocus(context_.get()))return S_FALSE;
            if(layout_){service_->UpdateUI(ec);return S_OK;}
            service_->editing_=true;result=service_->Apply(context_.get(),ec,input_,epoch_);service_->editing_=false;
            consumed=true;
            // Apply stores the intended pass-through result below, after actual editing.
            if(SUCCEEDED(result))consumed=service_->lastConsumed_;
            service_->busy_=false;
            if(epoch_==service_->epoch_&&!service_->queue_.empty()){
                auto next=service_->queue_.front();service_->queue_.pop_front();bool ignored=true;service_->Request(context_.get(),next,false,&ignored);
            }
            return result;
        }catch(...){service_->editing_=false;service_->busy_=false;service_->queue_.clear();service_->state_.notice=L"输入核心异常：Enter 保留拼音，Esc 取消";return E_FAIL;}
    }
};

TextService::TextService(){++g_objects;}
TextService::~TextService(){--g_objects;}
HRESULT TextService::QueryInterface(REFIID iid,void** out){if(!out)return E_POINTER;*out=nullptr;
    if(iid==IID_IUnknown||iid==IID_ITfTextInputProcessor||iid==IID_ITfTextInputProcessorEx)*out=static_cast<ITfTextInputProcessorEx*>(this);
    else if(iid==IID_ITfKeyEventSink)*out=static_cast<ITfKeyEventSink*>(this);
    else if(iid==IID_ITfCompositionSink)*out=static_cast<ITfCompositionSink*>(this);
    else if(iid==IID_ITfThreadMgrEventSink)*out=static_cast<ITfThreadMgrEventSink*>(this);
    else if(iid==IID_ITfThreadFocusSink)*out=static_cast<ITfThreadFocusSink*>(this);
    else if(iid==IID_ITfTextEditSink)*out=static_cast<ITfTextEditSink*>(this);
    else if(iid==IID_ITfTextLayoutSink)*out=static_cast<ITfTextLayoutSink*>(this);
    else if(iid==IID_ITfDisplayAttributeProvider)*out=static_cast<ITfDisplayAttributeProvider*>(this);
    if(!*out)return E_NOINTERFACE;AddRef();return S_OK;
}
HRESULT TextService::ActivateEx(ITfThreadMgr* mgr,TfClientId client,DWORD){
    if(!mgr||client==TF_CLIENTID_NULL||manager_)return E_INVALIDARG;
    try{
        manager_=ComPtr<ITfThreadMgr>(mgr);client_=client;ui_.attach(new CandidateUI(this));
        ComPtr<ITfKeystrokeMgr> keys;HRESULT hr=mgr->QueryInterface(IID_ITfKeystrokeMgr,reinterpret_cast<void**>(keys.put()));
        if(SUCCEEDED(hr))hr=keys->AdviseKeyEventSink(client,static_cast<ITfKeyEventSink*>(this),TRUE);
        if(FAILED(hr)){Deactivate();return hr;}
        ComPtr<ITfSource> source;hr=mgr->QueryInterface(IID_ITfSource,reinterpret_cast<void**>(source.put()));
        if(SUCCEEDED(hr))hr=source->AdviseSink(IID_ITfThreadMgrEventSink,static_cast<ITfThreadMgrEventSink*>(this),&threadCookie_);
        if(SUCCEEDED(hr))hr=source->AdviseSink(IID_ITfThreadFocusSink,static_cast<ITfThreadFocusSink*>(this),&focusCookie_);
        if(FAILED(hr)){Deactivate();return hr;}
        ComPtr<ITfCategoryMgr> categories;if(SUCCEEDED(CoCreateInstance(CLSID_TF_CategoryMgr,nullptr,CLSCTX_INPROC_SERVER,IID_ITfCategoryMgr,reinterpret_cast<void**>(categories.put()))))categories->RegisterGUID(IDM_ATTRIBUTE,&attribute_);
        ComPtr<ITfLangBarItemMgr> bar;if(SUCCEEDED(mgr->QueryInterface(IID_ITfLangBarItemMgr,reinterpret_cast<void**>(bar.put())))){button_.attach(new ModeButton(this));if(FAILED(bar->AddItem(button_.get()))){button_->detach();button_.reset();}}
        ComPtr<ITfDocumentMgr> doc;mgr->GetFocus(doc.put());if(doc){ComPtr<ITfContext> c;doc->GetTop(c.put());Bind(c.get());}
        return S_OK;
    }catch(...){Deactivate();return E_OUTOFMEMORY;}
}
HRESULT TextService::Deactivate(){
    Invalidate(true);Unbind();
    if(button_){ComPtr<ITfLangBarItemMgr> bar;if(manager_&&SUCCEEDED(manager_->QueryInterface(IID_ITfLangBarItemMgr,reinterpret_cast<void**>(bar.put()))))bar->RemoveItem(button_.get());button_->detach();button_.reset();}
    if(ui_){ui_->detach();ui_.reset();}
    if(manager_){ComPtr<ITfSource> source;if(SUCCEEDED(manager_->QueryInterface(IID_ITfSource,reinterpret_cast<void**>(source.put())))){
        if(threadCookie_!=TF_INVALID_COOKIE)source->UnadviseSink(threadCookie_);if(focusCookie_!=TF_INVALID_COOKIE)source->UnadviseSink(focusCookie_);}
        ComPtr<ITfKeystrokeMgr> keys;if(SUCCEEDED(manager_->QueryInterface(IID_ITfKeystrokeMgr,reinterpret_cast<void**>(keys.put()))))keys->UnadviseKeyEventSink(client_);}
    manager_.reset();client_=TF_CLIENTID_NULL;threadCookie_=focusCookie_=TF_INVALID_COOKIE;return S_OK;
}
bool TextService::SameFocus(ITfContext* c)const{
    if(!manager_||!c||!foreground_)return false;ComPtr<ITfDocumentMgr> doc;if(FAILED(manager_->GetFocus(doc.put()))||!doc)return false;
    ComPtr<ITfContext> top;if(FAILED(doc->GetTop(top.put()))||!top)return false;
    ComPtr<IUnknown> a,b;c->QueryInterface(IID_IUnknown,reinterpret_cast<void**>(a.put()));top->QueryInterface(IID_IUnknown,reinterpret_cast<void**>(b.put()));return a.get()==b.get();
}
void TextService::Unbind(){if(context_){ComPtr<ITfSource> source;if(SUCCEEDED(context_->QueryInterface(IID_ITfSource,reinterpret_cast<void**>(source.put())))){if(editCookie_!=TF_INVALID_COOKIE)source->UnadviseSink(editCookie_);if(layoutCookie_!=TF_INVALID_COOKIE)source->UnadviseSink(layoutCookie_);}}context_.reset();editCookie_=layoutCookie_=TF_INVALID_COOKIE;}
void TextService::Bind(ITfContext* c){if(c==context_.get())return;Invalidate(true);Unbind();context_=ComPtr<ITfContext>(c);private_=false;if(!c)return;ComPtr<ITfSource> source;if(SUCCEEDED(c->QueryInterface(IID_ITfSource,reinterpret_cast<void**>(source.put())))){source->AdviseSink(IID_ITfTextEditSink,static_cast<ITfTextEditSink*>(this),&editCookie_);source->AdviseSink(IID_ITfTextLayoutSink,static_cast<ITfTextLayoutSink*>(this),&layoutCookie_);}}
bool TextService::Allowed(ITfContext* c)const{
    if(!c||!SameFocus(c))return false;TF_STATUS status{};if(FAILED(c->GetStatus(&status))||(status.dwDynamicFlags&TF_SD_READONLY))return false;
    auto disabled=[](IUnknown* object,REFGUID guid){ComPtr<ITfCompartmentMgr> cm;if(FAILED(object->QueryInterface(IID_ITfCompartmentMgr,reinterpret_cast<void**>(cm.put()))))return false;
        ComPtr<ITfCompartment> compartment;if(FAILED(cm->GetCompartment(guid,compartment.put())))return false;VARIANT v{};HRESULT hr=compartment->GetValue(&v);bool yes=SUCCEEDED(hr)&&v.vt==VT_I4&&v.lVal!=0;VariantClear(&v);return yes;};
    return !disabled(c,GUID_COMPARTMENT_KEYBOARD_DISABLED)&&!disabled(c,GUID_COMPARTMENT_EMPTYCONTEXT)&&!disabled(manager_.get(),GUID_COMPARTMENT_KEYBOARD_DISABLED);
}
bool TextService::ReadPolicy(ITfContext* c,TfEditCookie ec){
    private_=false;if(!Allowed(c))return false;
    TF_SELECTION selection{};ULONG fetched=0;if(FAILED(c->GetSelection(ec,TF_DEFAULT_SELECTION,1,&selection,&fetched))||!fetched)return false;
    ComPtr<ITfRange> range;range.attach(selection.range);
    ComPtr<ITfReadOnlyProperty> property;if(FAILED(c->GetAppProperty(GUID_PROP_INPUTSCOPE,property.put())))return true;
    VARIANT v{};if(FAILED(property->GetValue(ec,range.get(),&v)))return true;
    bool ok=true;if(v.vt==VT_UNKNOWN&&v.punkVal){ComPtr<ITfInputScope> scope;if(SUCCEEDED(v.punkVal->QueryInterface(IID_ITfInputScope,reinterpret_cast<void**>(scope.put())))){
        InputScope* values=nullptr;UINT count=0;if(SUCCEEDED(scope->GetInputScopes(&values,&count))){for(UINT i=0;i<count;++i){if(values[i]==IS_PASSWORD)ok=false;if(values[i]==IS_PRIVATE)private_=true;}CoTaskMemFree(values);}}}
    VariantClear(&v);return ok;
}
bool TextService::Decode(WPARAM vk,LPARAM lp,idm::Input& out)const{
    bool ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0,alt=(GetKeyState(VK_MENU)&0x8000)!=0,win=(GetKeyState(VK_LWIN)&0x8000)||(GetKeyState(VK_RWIN)&0x8000),shift=(GetKeyState(VK_SHIFT)&0x8000)!=0,caps=(GetKeyState(VK_CAPITAL)&1)!=0;
    out={idm::Key::Shortcut,0,shift};if(ctrl||alt||win||vk==VK_CAPITAL)return !state_.preedit.empty();
    if(vk==VK_SHIFT||vk==VK_LSHIFT||vk==VK_RSHIFT)return false;
    if((direct_||caps)&&state_.preedit.empty())return false;
    if(vk>='A'&&vk<='Z'&&!shift&&!caps){out={idm::Key::Letter,static_cast<wchar_t>(vk+32),false};return true;}
    if(state_.preedit.empty())return false;
    switch(vk){
    case VK_SPACE:out.key=idm::Key::Space;break;case VK_RETURN:out.key=idm::Key::Enter;break;
    case VK_ESCAPE:out.key=idm::Key::Escape;break;case VK_BACK:out.key=idm::Key::Back;break;
    case VK_DELETE:out.key=idm::Key::Delete;break;case VK_LEFT:out.key=idm::Key::Left;break;
    case VK_RIGHT:out.key=idm::Key::Right;break;case VK_HOME:out.key=idm::Key::Home;break;
    case VK_END:out.key=idm::Key::End;break;case VK_UP:out.key=idm::Key::Up;break;
    case VK_DOWN:out.key=idm::Key::Down;break;case VK_PRIOR:out.key=idm::Key::PageUp;break;
    case VK_NEXT:out.key=idm::Key::PageDown;break;case VK_TAB:out.key=idm::Key::Tab;break;
    default:
        if(vk>='1'&&vk<='9'&&!shift){out.key=idm::Key::Digit;out.ch=static_cast<wchar_t>(vk);break;}
        BYTE keyboard[256]{};wchar_t chars[8]{};GetKeyboardState(keyboard);
        int n=ToUnicodeEx(static_cast<UINT>(vk),static_cast<UINT>((lp>>16)&0xff),keyboard,chars,8,4,GetKeyboardLayout(0));
        if(n==1&&chars[0]>=L' '){out.key=idm::Key::Symbol;out.ch=chars[0];}else out.key=idm::Key::Shortcut;
    }return true;
}
HRESULT TextService::OnTestKeyDown(ITfContext* c,WPARAM vk,LPARAM lp,BOOL* eaten){if(!eaten)return E_POINTER;*eaten=FALSE;
    try{idm::Input input{};bool shiftKey=vk==VK_SHIFT||vk==VK_LSHIFT||vk==VK_RSHIFT;
        if(Allowed(c))*eaten=(shiftPending_||(shiftKey&&state_.preedit.empty())||Decode(vk,lp,input)||busy_)?TRUE:FALSE;
    }catch(...){*eaten=FALSE;}return S_OK;}
HRESULT TextService::OnTestKeyUp(ITfContext* c,WPARAM vk,LPARAM,BOOL* eaten){if(!eaten)return E_POINTER;*eaten=FALSE;
    if((vk==VK_SHIFT||vk==VK_LSHIFT||vk==VK_RSHIFT)&&shiftPending_&&Allowed(c))*eaten=TRUE;return S_OK;}
HRESULT TextService::OnKeyDown(ITfContext* c,WPARAM vk,LPARAM lp,BOOL* eaten){
    if(!eaten)return E_POINTER;*eaten=FALSE;
    try{
        if(!Allowed(c)){Invalidate(true);return S_OK;}Bind(c);
        if(vk==VK_SHIFT||vk==VK_LSHIFT||vk==VK_RSHIFT){
            bool chord=(GetKeyState(VK_CONTROL)&0x8000)||(GetKeyState(VK_MENU)&0x8000)||(GetKeyState(VK_LWIN)&0x8000)||(GetKeyState(VK_RWIN)&0x8000);
            shiftPending_=state_.preedit.empty()&&!busy_&&!chord&&(lp&(1LL<<30))==0;if(shiftPending_)shiftTime_=GetTickCount64();return S_OK;}
        shiftPending_=false;idm::Input input{};if(!Decode(vk,lp,input))return S_OK;
        if(busy_){if(input.key==idm::Key::Shortcut||input.key==idm::Key::Tab||queue_.size()>=64){state_.notice=L"编辑会话处理中，请重试快捷键";*eaten=TRUE;return S_OK;}queue_.push_back(input);*eaten=TRUE;return S_OK;}
        bool consumed=true;bool syncOnly=input.key==idm::Key::Shortcut||input.key==idm::Key::Tab;
        HRESULT hr=Request(c,input,syncOnly,&consumed);
        if(FAILED(hr)){*eaten=state_.preedit.empty()?FALSE:TRUE;state_.notice=L"暂时无法编辑；请重试或 Esc 取消";}else *eaten=consumed?TRUE:FALSE;
    }catch(...){*eaten=state_.preedit.empty()?FALSE:TRUE;}return S_OK;
}
HRESULT TextService::OnKeyUp(ITfContext* c,WPARAM vk,LPARAM,BOOL* eaten){if(!eaten)return E_POINTER;*eaten=FALSE;
    if((vk==VK_SHIFT||vk==VK_LSHIFT||vk==VK_RSHIFT)&&shiftPending_){shiftPending_=false;if(Allowed(c)&&state_.preedit.empty()&&GetTickCount64()-shiftTime_<=300){ToggleMode(direct_?0:2);}}
    return S_OK;}
HRESULT TextService::OnSetFocus(BOOL foreground){foreground_=foreground!=FALSE;if(!foreground)Invalidate(true);return S_OK;}
HRESULT TextService::OnSetFocus(ITfDocumentMgr* doc,ITfDocumentMgr*){ComPtr<ITfContext> c;if(doc)doc->GetTop(c.put());Bind(c.get());return S_OK;}
HRESULT TextService::OnPushContext(ITfContext* c){if(SameFocus(c))Bind(c);return S_OK;}
HRESULT TextService::OnPopContext(ITfContext* c){if(c==context_.get()){Invalidate(true);Unbind();}return S_OK;}
HRESULT TextService::Request(ITfContext* c,const idm::Input& input,bool syncOnly,bool* consumed){
    if(!manager_||!c)return E_FAIL;ComPtr<EditSession> session;session.attach(new EditSession(this,c,input,epoch_));HRESULT sessionHR=E_FAIL;busy_=true;
    HRESULT hr=c->RequestEditSession(client_,session.get(),TF_ES_SYNC|TF_ES_READWRITE,&sessionHR);
    if((hr==TF_E_SYNCHRONOUS||(SUCCEEDED(hr)&&sessionHR==TF_E_SYNCHRONOUS))&&!syncOnly){hr=c->RequestEditSession(client_,session.get(),TF_ES_ASYNC|TF_ES_READWRITE,&sessionHR);}
    if(FAILED(hr)||FAILED(sessionHR)){busy_=false;queue_.clear();return FAILED(hr)?hr:sessionHR;}
    if(sessionHR!=TF_S_ASYNC){busy_=false;*consumed=session->consumed;}else *consumed=true;
    return S_OK;
}
HRESULT TextService::Apply(ITfContext* c,TfEditCookie ec,const idm::Input& input,uint64_t epoch){
    if(epoch!=epoch_||!SameFocus(c))return S_FALSE;
    if(!ReadPolicy(c,ec)){lastConsumed_=false;Invalidate(true);return S_OK;}
    if(private_&&state_.english){state_.english=false;state_.englishSenses.clear();state_.selected=0;state_.notice=L"已进入私密输入，请重新选择中文";lastConsumed_=true;UpdateUI(ec);return S_OK;}
    auto key=input;if((private_||focusOnly_)&&key.key==idm::Key::Tab&&!state_.english){key.key=idm::Key::Shortcut;}
    idm::Transition t=idm::Handle(idm::EmbeddedDictionary(g_module),state_,key);lastConsumed_=t.consumed;
    if(!t.changed)return S_OK;
    HRESULT hr=S_OK;
    if(!t.commit.empty()||t.next.preedit.empty()){
        if(composition_&&composition_->live)hr=EndComposition(ec,t.commit);
        else if(!t.commit.empty())return E_UNEXPECTED;
        if(FAILED(hr))return hr;
    }
    if(!t.next.preedit.empty()){hr=SetPreedit(c,ec,t.next.preedit,t.next.caret);if(FAILED(hr))return hr;}
    state_=std::move(t.next);UpdateUI(ec);return S_OK;
}
HRESULT TextService::SetPreedit(ITfContext* c,TfEditCookie ec,const std::string& text,size_t caret){
    std::wstring wide=Wide(text);ComPtr<ITfRange> range;HRESULT hr=S_OK;
    if(!composition_||!composition_->live){
        ComPtr<ITfContextComposition> cc;hr=c->QueryInterface(IID_ITfContextComposition,reinterpret_cast<void**>(cc.put()));if(FAILED(hr))return hr;
        ComPtr<ITfInsertAtSelection> insert;hr=c->QueryInterface(IID_ITfInsertAtSelection,reinterpret_cast<void**>(insert.put()));if(FAILED(hr))return hr;
        hr=insert->InsertTextAtSelection(ec,TF_IAS_QUERYONLY,nullptr,0,range.put());if(FAILED(hr))return hr;
        auto lease=std::make_shared<CompositionLease>();hr=cc->StartComposition(ec,range.get(),static_cast<ITfCompositionSink*>(this),lease->composition.put());if(FAILED(hr)||!lease->composition)return FAILED(hr)?hr:E_FAIL;
        composition_=lease;leases_.push_back(lease);
    }else{hr=composition_->composition->GetRange(range.put());if(FAILED(hr))return hr;}
    ownEdit_=true;hr=range->SetText(ec,0,wide.data(),static_cast<LONG>(wide.size()));if(FAILED(hr))return hr;
    if(attribute_!=TF_INVALID_GUIDATOM){ComPtr<ITfProperty> prop;if(SUCCEEDED(c->GetProperty(GUID_PROP_ATTRIBUTE,prop.put()))){VARIANT v{};v.vt=VT_I4;v.lVal=attribute_;prop->SetValue(ec,range.get(),&v);}}
    ComPtr<ITfRange> selection;hr=range->Clone(selection.put());if(FAILED(hr))return hr;
    LONG shifted=0;
    hr=selection->ShiftStart(ec,static_cast<LONG>(caret),&shifted,nullptr);if(FAILED(hr))return hr;
    hr=selection->Collapse(ec,TF_ANCHOR_START);if(FAILED(hr))return hr;
    TF_SELECTION sel{selection.get(),{TF_AE_NONE,FALSE}};return c->SetSelection(ec,1,&sel);
}
HRESULT TextService::EndComposition(TfEditCookie ec,const std::wstring& text){
    if(!composition_||!composition_->live)return S_FALSE;auto lease=composition_;ComPtr<ITfRange> range;HRESULT hr=lease->composition->GetRange(range.put());if(FAILED(hr))return hr;
    ownEdit_=true;hr=range->SetText(ec,0,text.data(),static_cast<LONG>(text.size()));if(FAILED(hr))return hr;
    ComPtr<ITfProperty> prop;if(context_&&SUCCEEDED(context_->GetProperty(GUID_PROP_ATTRIBUTE,prop.put())))prop->Clear(ec,range.get());
    ComPtr<ITfRange> caret;hr=range->Clone(caret.put());if(FAILED(hr))return hr;hr=caret->Collapse(ec,TF_ANCHOR_END);if(FAILED(hr))return hr;
    TF_SELECTION sel{caret.get(),{TF_AE_NONE,FALSE}};if(context_){hr=context_->SetSelection(ec,1,&sel);if(FAILED(hr))return hr;}
    ending_=true;hr=lease->composition->EndComposition(ec);ending_=false;if(SUCCEEDED(hr)){lease->live=false;if(composition_==lease)composition_.reset();if(ui_){ui_->detach();ui_.reset();}}return hr;
}
void TextService::Invalidate(bool cancel){
    ++epoch_;shiftPending_=false;busy_=false;queue_.clear();state_=idm::State{};private_=false;if(ui_){ui_->detach();ui_.reset();}
    auto lease=composition_;composition_.reset();
    if(cancel&&lease&&lease->live&&context_&&client_!=TF_CLIENTID_NULL){
        try{ComPtr<EditSession> session;session.attach(new EditSession(this,context_.get(),{idm::Key::Escape},epoch_));session->cleanup(lease);HRESULT result=E_FAIL;
        context_->RequestEditSession(client_,session.get(),TF_ES_ASYNCDONTCARE|TF_ES_READWRITE,&result);}catch(...){/* Host termination remains the fallback during memory exhaustion. */}
        // A disconnected/read-only host owns remaining composition text; never replay it elsewhere.
    }
    leases_.erase(std::remove_if(leases_.begin(),leases_.end(),[](auto& p){return p.expired();}),leases_.end());
}
HRESULT TextService::OnCompositionTerminated(TfEditCookie,ITfComposition* comp){
    for(auto& weak:leases_)if(auto lease=weak.lock())if(lease->composition.get()==comp)lease->live=false;
    if(composition_&&composition_->composition.get()==comp){composition_.reset();if(!ending_){++epoch_;state_=idm::State{};queue_.clear();busy_=false;if(ui_){ui_->detach();ui_.reset();}}}return S_OK;
}
void TextService::UpdateUI(TfEditCookie ec){
    if(!context_||!manager_)return;
    if(state_.preedit.empty()||!SameFocus(context_.get())||!ReadPolicy(context_.get(),ec)){if(ui_){ui_->detach();ui_.reset();}return;}
    if(!ui_)ui_.attach(new CandidateUI(this));
    RECT extent{};BOOL clipped=FALSE;HWND owner=nullptr;ComPtr<ITfContextView> view;ComPtr<ITfRange> range;
    bool good=false;if(composition_&&composition_->live&&SUCCEEDED(composition_->composition->GetRange(range.put()))&&SUCCEEDED(context_->GetActiveView(view.put()))){view->GetWnd(&owner);good=SUCCEEDED(view->GetTextExt(ec,range.get(),&extent,&clipped))&&!clipped;}
    if(!owner)owner=GetFocus();
    ui_->Update(manager_.get(),context_.get(),state_,!focusOnly_&&!private_,good?&extent:nullptr,owner);
}
HRESULT TextService::OnEndEdit(ITfContext* c,TfEditCookie ec,ITfEditRecord* record){
    if(c!=context_.get())return S_OK;
    if(ownEdit_){ownEdit_=false;return S_OK;}
    if(editing_||state_.preedit.empty())return S_OK;
    if(!ReadPolicy(c,ec)){Invalidate(true);return S_OK;}
    if(private_&&state_.english){state_.english=false;state_.englishSenses.clear();state_.selected=0;state_.notice=L"已进入私密输入";UpdateUI(ec);}
    BOOL selection=FALSE;if(record)record->GetSelectionStatus(&selection);
    if(selection){TF_SELECTION sel{};ULONG fetched=0;ComPtr<ITfRange> range;
        if(!composition_||!composition_->live||FAILED(composition_->composition->GetRange(range.put()))||FAILED(c->GetSelection(ec,TF_DEFAULT_SELECTION,1,&sel,&fetched))||!fetched){Invalidate(true);return S_OK;}
        ComPtr<ITfRange> selected;selected.attach(sel.range);LONG start=0,end=0;
        if(FAILED(selected->CompareStart(ec,range.get(),TF_ANCHOR_START,&start))||FAILED(selected->CompareEnd(ec,range.get(),TF_ANCHOR_END,&end))||start<0||end>0){Invalidate(true);return S_OK;}
        // Host caret movement, including clicking inside preedit, ends this Alpha composition.
        Invalidate(true);
    }else {ComPtr<IEnumTfRanges> changes;if(record&&SUCCEEDED(record->GetTextAndPropertyUpdates(TF_GTP_INCL_TEXT,nullptr,0,changes.put()))&&changes){ComPtr<ITfRange> first;ULONG fetched=0;if(changes->Next(1,first.put(),&fetched)==S_OK&&fetched)Invalidate(true);}}
    return S_OK;
}
HRESULT TextService::OnLayoutChange(ITfContext* c,TfLayoutCode code,ITfContextView*){
    if(c!=context_.get()||state_.preedit.empty()||editing_)return S_OK;if(code==TF_LC_DESTROY){Invalidate(true);return S_OK;}
    ComPtr<EditSession> session;session.attach(new EditSession(this,c,{idm::Key::Escape},epoch_));session->layout();HRESULT result=E_FAIL;c->RequestEditSession(client_,session.get(),TF_ES_ASYNCDONTCARE|TF_ES_READ,&result);return S_OK;
}
void TextService::Select(size_t index,bool commit){
    if(!context_||busy_||!SameFocus(context_.get())||index>=state_.count())return;
    state_.selected=index;idm::Input input{commit?idm::Key::Space:idm::Key::Up};
    if(!commit){input.key=idm::Key::Down;state_.selected=index?index-1:index;if(!index)input.key=idm::Key::Up;}
    bool consumed=true;Request(context_.get(),input,false,&consumed);
}
void TextService::Abort(){if(!context_||busy_)return;bool consumed=true;Request(context_.get(),{idm::Key::Escape},false,&consumed);}
void TextService::ToggleMode(unsigned mode){if(!state_.preedit.empty()||busy_)return;Invalidate(true);direct_=mode==2;focusOnly_=mode==1;if(button_)button_->changed();}

class AttributeInfo final:public ITfDisplayAttributeInfo {
    std::atomic<ULONG> refs_{1};
public:
    AttributeInfo(){++g_objects;}~AttributeInfo(){--g_objects;}
    STDMETHODIMP QueryInterface(REFIID iid,void** out)override{if(!out)return E_POINTER;*out=nullptr;if(iid==IID_IUnknown||iid==IID_ITfDisplayAttributeInfo)*out=this;if(!*out)return E_NOINTERFACE;AddRef();return S_OK;}
    STDMETHODIMP_(ULONG) AddRef()override{return ++refs_;}STDMETHODIMP_(ULONG) Release()override{ULONG n=--refs_;if(!n)delete this;return n;}
    STDMETHODIMP GetGUID(GUID* out)override{if(!out)return E_POINTER;*out=IDM_ATTRIBUTE;return S_OK;}
    STDMETHODIMP GetDescription(BSTR* out)override{if(!out)return E_POINTER;*out=SysAllocString(L"IDM 未确认拼音");return *out?S_OK:E_OUTOFMEMORY;}
    STDMETHODIMP GetAttributeInfo(TF_DISPLAYATTRIBUTE* out)override{if(!out)return E_POINTER;*out={};out->crText.type=TF_CT_NONE;out->crBk.type=TF_CT_NONE;out->crLine.type=TF_CT_SYSCOLOR;out->crLine.nIndex=COLOR_WINDOWTEXT;out->lsStyle=TF_LS_SOLID;out->bAttr=TF_ATTR_INPUT;return S_OK;}
    STDMETHODIMP SetAttributeInfo(const TF_DISPLAYATTRIBUTE*)override{return E_NOTIMPL;}STDMETHODIMP Reset()override{return S_OK;}
};
class AttributeEnum final:public IEnumTfDisplayAttributeInfo {
    std::atomic<ULONG> refs_{1};ULONG position_=0;
public:
    AttributeEnum(){++g_objects;}~AttributeEnum(){--g_objects;}
    STDMETHODIMP QueryInterface(REFIID iid,void** out)override{if(!out)return E_POINTER;*out=nullptr;if(iid==IID_IUnknown||iid==IID_IEnumTfDisplayAttributeInfo)*out=this;if(!*out)return E_NOINTERFACE;AddRef();return S_OK;}
    STDMETHODIMP_(ULONG) AddRef()override{return ++refs_;}STDMETHODIMP_(ULONG) Release()override{ULONG n=--refs_;if(!n)delete this;return n;}
    STDMETHODIMP Clone(IEnumTfDisplayAttributeInfo** out)override{if(!out)return E_POINTER;auto p=new(std::nothrow)AttributeEnum;if(!p)return E_OUTOFMEMORY;p->position_=position_;*out=p;return S_OK;}
    STDMETHODIMP Next(ULONG count,ITfDisplayAttributeInfo** out,ULONG* fetched)override{if(!out||(count!=1&&!fetched))return E_POINTER;if(fetched)*fetched=0;if(!count||position_)return S_FALSE;*out=new(std::nothrow)AttributeInfo;if(!*out)return E_OUTOFMEMORY;++position_;if(fetched)*fetched=1;return count==1?S_OK:S_FALSE;}
    STDMETHODIMP Reset()override{position_=0;return S_OK;}STDMETHODIMP Skip(ULONG count)override{ULONG old=position_;position_=std::min<ULONG>(1,position_+count);return position_-old==count?S_OK:S_FALSE;}
};
HRESULT TextService::EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo** out){if(!out)return E_POINTER;*out=new(std::nothrow)AttributeEnum;return *out?S_OK:E_OUTOFMEMORY;}
HRESULT TextService::GetDisplayAttributeInfo(REFGUID guid,ITfDisplayAttributeInfo** out){if(!out)return E_POINTER;*out=nullptr;if(guid!=IDM_ATTRIBUTE)return E_INVALIDARG;*out=new(std::nothrow)AttributeInfo;return *out?S_OK:E_OUTOFMEMORY;}
