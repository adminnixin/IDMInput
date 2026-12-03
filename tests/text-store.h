#pragma once
#include "../native/common.h"
#include <textstor.h>
#include <inputscope.h>

// A real ITextStoreACP implementation used by the Windows TSF manager.
// It never installs an IME or sends keyboard input to unrelated applications.
class TextStore final:public ITextStoreACP,public ITfInputScope {
    std::atomic<ULONG> refs_{1};ComPtr<ITextStoreACPSink> sink_;DWORD lock_=0,mask_=0,pending_=0;
public:
    std::wstring text;LONG start=0,end=0;bool readonly=false,denySync=false;InputScope scope=IS_DEFAULT;HWND window=nullptr;
    unsigned mutations=0,scopeReads=0;
    STDMETHODIMP QueryInterface(REFIID iid,void** out)override{if(!out)return E_POINTER;*out=nullptr;if(iid==IID_IUnknown||iid==IID_ITextStoreACP)*out=static_cast<ITextStoreACP*>(this);else if(iid==IID_ITfInputScope)*out=static_cast<ITfInputScope*>(this);if(!*out)return E_NOINTERFACE;AddRef();return S_OK;}
    STDMETHODIMP_(ULONG) AddRef()override{return ++refs_;}STDMETHODIMP_(ULONG) Release()override{ULONG n=--refs_;if(!n)delete this;return n;}
    STDMETHODIMP AdviseSink(REFIID iid,IUnknown* object,DWORD mask)override{if(!object||iid!=IID_ITextStoreACPSink)return E_INVALIDARG;mask_=mask;return object->QueryInterface(iid,reinterpret_cast<void**>(sink_.put()));}
    STDMETHODIMP UnadviseSink(IUnknown*)override{sink_.reset();return S_OK;}
    STDMETHODIMP RequestLock(DWORD flags,HRESULT* result)override{
        if(!result)return E_POINTER;if(!sink_)return E_FAIL;
        if(lock_){if(flags&TS_LF_SYNC){*result=TS_E_SYNCHRONOUS;return S_OK;}pending_=flags;*result=TS_S_ASYNC;return S_OK;}
        if(denySync&&(flags&TS_LF_SYNC)){*result=TS_E_SYNCHRONOUS;return S_OK;}
        lock_=flags;*result=sink_->OnLockGranted(flags);lock_=0;
        if(pending_){auto next=pending_;pending_=0;lock_=next;sink_->OnLockGranted(next);lock_=0;}
        return S_OK;
    }
    STDMETHODIMP GetStatus(TS_STATUS* out)override{if(!out)return E_POINTER;out->dwDynamicFlags=readonly?TS_SD_READONLY:0;out->dwStaticFlags=TS_SS_NOHIDDENTEXT;return S_OK;}
    STDMETHODIMP QueryInsert(LONG from,LONG to,ULONG,LONG* a,LONG* b)override{if(from<0||to<from||to>static_cast<LONG>(text.size()))return TS_E_INVALIDPOS;if(!a||!b)return E_POINTER;*a=from;*b=to;return S_OK;}
    STDMETHODIMP GetSelection(ULONG index,ULONG count,TS_SELECTION_ACP* out,ULONG* fetched)override{if(!out||!fetched)return E_POINTER;*fetched=0;if(!lock_)return TS_E_NOLOCK;if(!count)return S_OK;if(index!=TS_DEFAULT_SELECTION&&index!=0)return E_INVALIDARG;*out={start,end,{TS_AE_END,FALSE}};*fetched=1;return S_OK;}
    STDMETHODIMP SetSelection(ULONG count,const TS_SELECTION_ACP* in)override{if((lock_&TS_LF_READWRITE)!=TS_LF_READWRITE)return TS_E_NOLOCK;if(count!=1||!in)return E_INVALIDARG;if(in->acpStart<0||in->acpEnd<in->acpStart||in->acpEnd>static_cast<LONG>(text.size()))return TS_E_INVALIDPOS;start=in->acpStart;end=in->acpEnd;return S_OK;}
    STDMETHODIMP GetText(LONG from,LONG to,WCHAR* plain,ULONG requested,ULONG* got,TS_RUNINFO* runs,ULONG requestedRuns,ULONG* gotRuns,LONG* next)override{
        if(!lock_)return TS_E_NOLOCK;if(!got||!gotRuns||!next)return E_POINTER;if(to==-1)to=static_cast<LONG>(text.size());if(from<0||to<from||to>static_cast<LONG>(text.size()))return TS_E_INVALIDPOS;
        ULONG count=std::min<ULONG>(requested,to-from);if(requested&&!plain)return E_POINTER;if(count)std::copy_n(text.data()+from,count,plain);*got=count;*gotRuns=0;*next=from+count;
        if(requestedRuns&&runs){ULONG runCount=requested?count:static_cast<ULONG>(to-from);runs[0]={runCount,TS_RT_PLAIN};*gotRuns=1;if(!requested)*next=to;}return S_OK;
    }
    STDMETHODIMP SetText(DWORD,LONG from,LONG to,const WCHAR* value,ULONG count,TS_TEXTCHANGE* change)override{
        if((lock_&TS_LF_READWRITE)!=TS_LF_READWRITE)return TS_E_NOLOCK;if(readonly)return TS_E_READONLY;if(from<0||to<from||to>static_cast<LONG>(text.size())||(count&&!value))return TS_E_INVALIDPOS;
        text.replace(from,to-from,value?std::wstring(value,count):std::wstring{});if(change)*change={from,to,from+static_cast<LONG>(count)};start=end=from+static_cast<LONG>(count);++mutations;return S_OK;
    }
    STDMETHODIMP GetFormattedText(LONG,LONG,IDataObject**)override{return E_NOTIMPL;}
    STDMETHODIMP GetEmbedded(LONG,REFGUID,REFIID,IUnknown**)override{return E_NOTIMPL;}
    STDMETHODIMP QueryInsertEmbedded(const GUID*,const FORMATETC*,BOOL* out)override{if(!out)return E_POINTER;*out=FALSE;return S_OK;}
    STDMETHODIMP InsertEmbedded(DWORD,LONG,LONG,IDataObject*,TS_TEXTCHANGE*)override{return E_NOTIMPL;}
    STDMETHODIMP InsertTextAtSelection(DWORD flags,const WCHAR* textIn,ULONG count,LONG* a,LONG* b,TS_TEXTCHANGE* change)override{
        if(!lock_)return TS_E_NOLOCK;if(a)*a=start;if(b)*b=end;if(flags&TS_IAS_QUERYONLY)return S_OK;LONG from=start,to=end;HRESULT hr=SetText(0,from,to,textIn,count,change);if(SUCCEEDED(hr)&&b)*b=from+count;return hr;
    }
    STDMETHODIMP InsertEmbeddedAtSelection(DWORD,IDataObject*,LONG*,LONG*,TS_TEXTCHANGE*)override{return E_NOTIMPL;}
    STDMETHODIMP RequestSupportedAttrs(DWORD,ULONG,const TS_ATTRID*)override{return S_OK;}
    STDMETHODIMP RequestAttrsAtPosition(LONG,ULONG,const TS_ATTRID*,DWORD)override{return S_OK;}
    STDMETHODIMP RequestAttrsTransitioningAtPosition(LONG,ULONG,const TS_ATTRID*,DWORD)override{return S_OK;}
    STDMETHODIMP FindNextAttrTransition(LONG,LONG halt,ULONG,const TS_ATTRID*,DWORD,LONG* next,BOOL* found,LONG* offset)override{if(!next||!found||!offset)return E_POINTER;*next=halt;*found=FALSE;*offset=0;return S_OK;}
    STDMETHODIMP RetrieveRequestedAttrs(ULONG count,TS_ATTRVAL* out,ULONG* fetched)override{if(!fetched)return E_POINTER;*fetched=0;if(count&&out){out->idAttr=GUID_PROP_INPUTSCOPE;out->dwOverlapId=0;VariantInit(&out->varValue);out->varValue.vt=VT_UNKNOWN;out->varValue.punkVal=static_cast<ITfInputScope*>(this);AddRef();*fetched=1;}return S_OK;}
    STDMETHODIMP GetEndACP(LONG* out)override{if(!out)return E_POINTER;if(!lock_)return TS_E_NOLOCK;*out=static_cast<LONG>(text.size());return S_OK;}
    STDMETHODIMP GetActiveView(TsViewCookie* out)override{if(!out)return E_POINTER;*out=1;return S_OK;}
    STDMETHODIMP GetACPFromPoint(TsViewCookie,const POINT*,DWORD,LONG* out)override{if(!out)return E_POINTER;*out=end;return S_OK;}
    STDMETHODIMP GetTextExt(TsViewCookie,LONG,LONG,RECT* rect,BOOL* clipped)override{if(!rect||!clipped)return E_POINTER;*rect={100,100,140,128};*clipped=FALSE;return S_OK;}
    STDMETHODIMP GetScreenExt(TsViewCookie,RECT* rect)override{if(!rect)return E_POINTER;*rect={0,0,800,600};return S_OK;}
    STDMETHODIMP GetWnd(TsViewCookie,HWND* out)override{if(!out)return E_POINTER;*out=window;return S_OK;}
    STDMETHODIMP GetInputScopes(InputScope** out,UINT* count)override{if(!out||!count)return E_POINTER;*out=static_cast<InputScope*>(CoTaskMemAlloc(sizeof(InputScope)));if(!*out)return E_OUTOFMEMORY;**out=scope;*count=1;++scopeReads;return S_OK;}
    STDMETHODIMP GetPhrase(BSTR**,UINT*)override{return E_NOTIMPL;}STDMETHODIMP GetRegularExpression(BSTR*)override{return E_NOTIMPL;}STDMETHODIMP GetSRGS(BSTR*)override{return E_NOTIMPL;}STDMETHODIMP GetXML(BSTR*)override{return E_NOTIMPL;}
    void HostInsert(const std::wstring& value){LONG from=start,to=end;text.replace(from,to-from,value);start=end=from+static_cast<LONG>(value.size());TS_TEXTCHANGE change{from,to,end};if(sink_){sink_->OnTextChange(0,&change);sink_->OnSelectionChange();}}
    void HostSelection(LONG from,LONG to){start=from;end=to;if(sink_)sink_->OnSelectionChange();}
};
