#pragma once
#include "../native/common.h"
// Forward document/context/edit/UI operations to the real Windows manager.
// Only key sink subscription is isolated: an unregistered TIP cannot become the
// system foreground key sink. Test cases invoke the production key sink directly.
class IsolatedThread final:public ITfThreadMgr,public ITfKeystrokeMgr {
    ULONG refs_=1;ComPtr<ITfThreadMgr> real_;ComPtr<ITfKeyEventSink> keys_;
public:
    explicit IsolatedThread(ITfThreadMgr* real):real_(real){}
    STDMETHODIMP QueryInterface(REFIID iid,void** out)override{if(!out)return E_POINTER;*out=nullptr;if(iid==IID_IUnknown||iid==IID_ITfThreadMgr)*out=static_cast<ITfThreadMgr*>(this);else if(iid==IID_ITfKeystrokeMgr)*out=static_cast<ITfKeystrokeMgr*>(this);else return real_->QueryInterface(iid,out);AddRef();return S_OK;}
    STDMETHODIMP_(ULONG) AddRef()override{return ++refs_;}STDMETHODIMP_(ULONG) Release()override{ULONG n=--refs_;if(!n)delete this;return n;}
    STDMETHODIMP Activate(TfClientId* c)override{return real_->Activate(c);}STDMETHODIMP Deactivate()override{return real_->Deactivate();}
    STDMETHODIMP CreateDocumentMgr(ITfDocumentMgr** out)override{return real_->CreateDocumentMgr(out);}STDMETHODIMP EnumDocumentMgrs(IEnumTfDocumentMgrs** out)override{return real_->EnumDocumentMgrs(out);}
    STDMETHODIMP GetFocus(ITfDocumentMgr** out)override{return real_->GetFocus(out);}STDMETHODIMP SetFocus(ITfDocumentMgr* d)override{return real_->SetFocus(d);}
    STDMETHODIMP AssociateFocus(HWND w,ITfDocumentMgr* d,ITfDocumentMgr** old)override{return real_->AssociateFocus(w,d,old);}
    STDMETHODIMP IsThreadFocus(BOOL* out)override{return real_->IsThreadFocus(out);}STDMETHODIMP GetFunctionProvider(REFCLSID c,ITfFunctionProvider** out)override{return real_->GetFunctionProvider(c,out);}
    STDMETHODIMP EnumFunctionProviders(IEnumTfFunctionProviders** out)override{return real_->EnumFunctionProviders(out);}STDMETHODIMP GetGlobalCompartment(ITfCompartmentMgr** out)override{return real_->GetGlobalCompartment(out);}
    STDMETHODIMP AdviseKeyEventSink(TfClientId,ITfKeyEventSink* k,BOOL)override{if(!k||keys_)return E_INVALIDARG;keys_=ComPtr<ITfKeyEventSink>(k);return S_OK;}
    STDMETHODIMP UnadviseKeyEventSink(TfClientId)override{keys_.reset();return S_OK;}STDMETHODIMP GetForeground(CLSID* out)override{if(!out)return E_POINTER;*out=IDM_CLSID;return S_OK;}
    STDMETHODIMP TestKeyDown(WPARAM,LPARAM,BOOL*)override{return E_NOTIMPL;}STDMETHODIMP TestKeyUp(WPARAM,LPARAM,BOOL*)override{return E_NOTIMPL;}
    STDMETHODIMP KeyDown(WPARAM,LPARAM,BOOL*)override{return E_NOTIMPL;}STDMETHODIMP KeyUp(WPARAM,LPARAM,BOOL*)override{return E_NOTIMPL;}
    STDMETHODIMP GetPreservedKey(ITfContext*,const TF_PRESERVEDKEY*,GUID*)override{return E_NOTIMPL;}
    STDMETHODIMP IsPreservedKey(REFGUID,const TF_PRESERVEDKEY*,BOOL*)override{return E_NOTIMPL;}
    STDMETHODIMP PreserveKey(TfClientId,REFGUID,const TF_PRESERVEDKEY*,const WCHAR*,ULONG)override{return E_NOTIMPL;}
    STDMETHODIMP UnpreserveKey(REFGUID,const TF_PRESERVEDKEY*)override{return E_NOTIMPL;}
    STDMETHODIMP SetPreservedKeyDescription(REFGUID,const WCHAR*,ULONG)override{return E_NOTIMPL;}
    STDMETHODIMP GetPreservedKeyDescription(REFGUID,BSTR*)override{return E_NOTIMPL;}
    STDMETHODIMP SimulatePreservedKey(ITfContext*,REFGUID,BOOL*)override{return E_NOTIMPL;}
};
