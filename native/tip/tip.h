#pragma once
#include "../engine/engine.h"
#include <ctffunc.h>
#include <inputscope.h>
#include <ctfutb.h>
#include <msctf.h>
extern HMODULE g_module;
extern std::atomic<long> g_objects;
class CandidateUI;
class ModeButton;
class EditSession;
struct CompositionLease {ComPtr<ITfComposition> composition;bool live=true;};

class TextService final : public ITfTextInputProcessorEx,public ITfKeyEventSink,
    public ITfCompositionSink,public ITfThreadMgrEventSink,public ITfThreadFocusSink,
    public ITfTextEditSink,public ITfTextLayoutSink,public ITfDisplayAttributeProvider {
    std::atomic<ULONG> refs_{1};
    ComPtr<ITfThreadMgr> manager_;
    ComPtr<ITfContext> context_;
    std::shared_ptr<CompositionLease> composition_;
    std::vector<std::weak_ptr<CompositionLease>> leases_;
    ComPtr<CandidateUI> ui_;
    ComPtr<ModeButton> button_;
    TfClientId client_=TF_CLIENTID_NULL;
    TfGuidAtom attribute_=TF_INVALID_GUIDATOM;
    DWORD threadCookie_=TF_INVALID_COOKIE,focusCookie_=TF_INVALID_COOKIE,editCookie_=TF_INVALID_COOKIE,layoutCookie_=TF_INVALID_COOKIE;
    uint64_t epoch_=1;
    bool direct_=false,focusOnly_=false,private_=false,busy_=false,editing_=false,ending_=false,foreground_=true,lastConsumed_=true,ownEdit_=false;
    bool shiftPending_=false;ULONGLONG shiftTime_=0;
    std::deque<idm::Input> queue_;
    idm::State state_;
    bool SameFocus(ITfContext* c)const;
    void Bind(ITfContext* c);
    void Unbind();
    bool Allowed(ITfContext* c)const;
    bool ReadPolicy(ITfContext* c,TfEditCookie ec);
    bool Decode(WPARAM vk,LPARAM lp,idm::Input& out)const;
    HRESULT Request(ITfContext* c,const idm::Input& input,bool syncOnly,bool* consumed);
    HRESULT Apply(ITfContext* c,TfEditCookie ec,const idm::Input& input,uint64_t epoch);
    HRESULT SetPreedit(ITfContext* c,TfEditCookie ec,const std::string& text,size_t caret);
    HRESULT EndComposition(TfEditCookie ec,const std::wstring& text);
    void UpdateUI(TfEditCookie ec);
    void Invalidate(bool cancel);
    friend class EditSession;
    friend class CandidateUI;
    friend class ModeButton;
public:
    TextService();
    ~TextService();
    STDMETHODIMP QueryInterface(REFIID iid,void** out)override;
    STDMETHODIMP_(ULONG) AddRef()override{return ++refs_;}
    STDMETHODIMP_(ULONG) Release()override{ULONG n=--refs_;if(!n)delete this;return n;}
    STDMETHODIMP Activate(ITfThreadMgr* mgr,TfClientId client)override{return ActivateEx(mgr,client,0);}
    STDMETHODIMP ActivateEx(ITfThreadMgr* mgr,TfClientId client,DWORD flags)override;
    STDMETHODIMP Deactivate()override;
    STDMETHODIMP OnSetFocus(BOOL foreground)override;
    STDMETHODIMP OnTestKeyDown(ITfContext*,WPARAM,LPARAM,BOOL*)override;
    STDMETHODIMP OnTestKeyUp(ITfContext*,WPARAM,LPARAM,BOOL*)override;
    STDMETHODIMP OnKeyDown(ITfContext*,WPARAM,LPARAM,BOOL*)override;
    STDMETHODIMP OnKeyUp(ITfContext*,WPARAM,LPARAM,BOOL*)override;
    STDMETHODIMP OnPreservedKey(ITfContext*,REFGUID,BOOL* eaten)override{if(!eaten)return E_POINTER;*eaten=FALSE;return S_OK;}
    STDMETHODIMP OnCompositionTerminated(TfEditCookie,ITfComposition*)override;
    STDMETHODIMP OnInitDocumentMgr(ITfDocumentMgr*)override{return S_OK;}
    STDMETHODIMP OnUninitDocumentMgr(ITfDocumentMgr*)override{return S_OK;}
    STDMETHODIMP OnSetFocus(ITfDocumentMgr*,ITfDocumentMgr*)override;
    STDMETHODIMP OnPushContext(ITfContext*)override;
    STDMETHODIMP OnPopContext(ITfContext*)override;
    STDMETHODIMP OnSetThreadFocus()override{foreground_=true;return S_OK;}
    STDMETHODIMP OnKillThreadFocus()override{foreground_=false;Invalidate(true);return S_OK;}
    STDMETHODIMP OnEndEdit(ITfContext*,TfEditCookie,ITfEditRecord*)override;
    STDMETHODIMP OnLayoutChange(ITfContext*,TfLayoutCode,ITfContextView*)override;
    STDMETHODIMP EnumDisplayAttributeInfo(IEnumTfDisplayAttributeInfo**)override;
    STDMETHODIMP GetDisplayAttributeInfo(REFGUID,ITfDisplayAttributeInfo**)override;
    void Select(size_t index,bool commit);
    void Abort();
    void ToggleMode(unsigned mode);
};

class CandidateUI final:public ITfCandidateListUIElementBehavior {
    std::atomic<ULONG> refs_{1};TextService* service_;
    ComPtr<ITfUIElementMgr> manager_;ComPtr<ITfDocumentMgr> document_;
    DWORD id_=static_cast<DWORD>(-1);bool active_=false,show_=false;
    HWND window_=nullptr;HFONT font_=nullptr;int dpi_=96,rowHeight_=36,topHeight_=42;
    idm::State state_;bool gloss_=true;
    uint64_t snapshot_=0,pressed_=0;
    static LRESULT CALLBACK WndProc(HWND,UINT,WPARAM,LPARAM);
    void Paint(HDC dc);
public:
    explicit CandidateUI(TextService* s);
    ~CandidateUI();
    void detach(){service_=nullptr;Hide();}
    void Update(ITfThreadMgr*,ITfContext*,const idm::State&,bool gloss,const RECT*,HWND);
    void Hide();
    STDMETHODIMP QueryInterface(REFIID,void**)override;
    STDMETHODIMP_(ULONG) AddRef()override{return ++refs_;}
    STDMETHODIMP_(ULONG) Release()override{ULONG n=--refs_;if(!n)delete this;return n;}
    STDMETHODIMP GetDescription(BSTR*)override;
    STDMETHODIMP GetGUID(GUID*)override;
    STDMETHODIMP Show(BOOL)override;
    STDMETHODIMP IsShown(BOOL*)override;
    STDMETHODIMP GetUpdatedFlags(DWORD*)override;
    STDMETHODIMP GetDocumentMgr(ITfDocumentMgr**)override;
    STDMETHODIMP GetCount(UINT*)override;
    STDMETHODIMP GetSelection(UINT*)override;
    STDMETHODIMP GetString(UINT,BSTR*)override;
    STDMETHODIMP GetPageIndex(UINT*,UINT,UINT*)override;
    STDMETHODIMP SetPageIndex(UINT*,UINT)override;
    STDMETHODIMP GetCurrentPage(UINT*)override;
    STDMETHODIMP SetSelection(UINT)override;
    STDMETHODIMP Finalize()override;
    STDMETHODIMP Abort()override;
};
