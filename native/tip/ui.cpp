#include "tip.h"
#include "candidate-render.h"
#include <windowsx.h>

CandidateUI::CandidateUI(TextService* s):service_(s){++g_objects;}
CandidateUI::~CandidateUI(){Hide();if(window_)DestroyWindow(window_);if(font_)DeleteObject(font_);--g_objects;}
HRESULT CandidateUI::QueryInterface(REFIID iid,void** out){if(!out)return E_POINTER;*out=nullptr;
    if(iid==IID_IUnknown||iid==IID_ITfUIElement||iid==IID_ITfCandidateListUIElement||iid==IID_ITfCandidateListUIElementBehavior)*out=static_cast<ITfCandidateListUIElementBehavior*>(this);
    if(!*out)return E_NOINTERFACE;AddRef();return S_OK;}
HRESULT CandidateUI::GetDescription(BSTR* out){if(!out)return E_POINTER;*out=SysAllocString(L"IDM 拼音候选");return *out?S_OK:E_OUTOFMEMORY;}
HRESULT CandidateUI::GetGUID(GUID* out){if(!out)return E_POINTER;*out=IDM_UI;return S_OK;}
HRESULT CandidateUI::Show(BOOL on){show_=on!=FALSE;if(window_)ShowWindow(window_,on?SW_SHOWNOACTIVATE:SW_HIDE);return S_OK;}
HRESULT CandidateUI::IsShown(BOOL* out){if(!out)return E_POINTER;*out=window_&&IsWindowVisible(window_);return S_OK;}
HRESULT CandidateUI::GetUpdatedFlags(DWORD* out){if(!out)return E_POINTER;*out=TF_CLUIE_DOCUMENTMGR|TF_CLUIE_COUNT|TF_CLUIE_SELECTION|TF_CLUIE_STRING|TF_CLUIE_PAGEINDEX|TF_CLUIE_CURRENTPAGE;return S_OK;}
HRESULT CandidateUI::GetDocumentMgr(ITfDocumentMgr** out){if(!out)return E_POINTER;*out=document_.get();if(*out)(*out)->AddRef();return *out?S_OK:E_FAIL;}
HRESULT CandidateUI::GetCount(UINT* out){if(!out)return E_POINTER;*out=static_cast<UINT>(state_.count());return S_OK;}
HRESULT CandidateUI::GetSelection(UINT* out){if(!out)return E_POINTER;*out=static_cast<UINT>(state_.selected);return S_OK;}
HRESULT CandidateUI::GetString(UINT i,BSTR* out){if(!out)return E_POINTER;*out=nullptr;if(i>=state_.count())return E_INVALIDARG;
    const auto& text=state_.english?state_.englishSenses[i].text:state_.candidates[i].word;
    *out=SysAllocStringLen(text.data(),static_cast<UINT>(text.size()));return *out?S_OK:E_OUTOFMEMORY;}
HRESULT CandidateUI::GetPageIndex(UINT* out,UINT size,UINT* count){if(!count)return E_POINTER;*count=static_cast<UINT>((state_.count()+4)/5);if(!out||size<*count)return E_INVALIDARG;for(UINT i=0;i<*count;++i)out[i]=i*5;return S_OK;}
HRESULT CandidateUI::SetPageIndex(UINT* out,UINT count){if(!out||count!=(state_.count()+4)/5)return E_INVALIDARG;for(UINT i=0;i<count;++i)if(out[i]!=i*5)return E_INVALIDARG;return S_OK;}
HRESULT CandidateUI::GetCurrentPage(UINT* out){if(!out)return E_POINTER;*out=static_cast<UINT>(state_.selected/5);return S_OK;}
HRESULT CandidateUI::SetSelection(UINT i){if(!service_||i>=state_.count())return E_INVALIDARG;service_->Select(i,false);return S_OK;}
HRESULT CandidateUI::Finalize(){if(!service_)return E_FAIL;service_->Select(state_.selected,true);return S_OK;}
HRESULT CandidateUI::Abort(){if(!service_)return E_FAIL;service_->Abort();return S_OK;}
void CandidateUI::Hide(){
    ++snapshot_;pressed_=0;
    if(window_&&IsWindowVisible(window_)){ShowWindow(window_,SW_HIDE);NotifyWinEvent(EVENT_OBJECT_IME_HIDE,window_,OBJID_CLIENT,CHILDID_SELF);}
    if(active_&&manager_)manager_->EndUIElement(id_);
    active_=false;show_=false;id_=static_cast<DWORD>(-1);document_.reset();manager_.reset();state_=idm::State{};
}
void CandidateUI::Update(ITfThreadMgr* thread,ITfContext* context,const idm::State& state,bool gloss,const RECT* caret,HWND owner){
    ++snapshot_;
    state_=state;gloss_=gloss;
    if(state.preedit.empty()){Hide();return;}
    if(!manager_)thread->QueryInterface(IID_ITfUIElementMgr,reinterpret_cast<void**>(manager_.put()));
    context->GetDocumentMgr(document_.put());
    if(!active_){BOOL show=TRUE;
        if(!manager_||FAILED(manager_->BeginUIElement(this,&show,&id_))){Hide();return;}
        active_=true;show_=show!=FALSE;
    }else if(manager_)manager_->UpdateUIElement(id_);
    // The host owns the UI-less decision. Never create a second candidate pane.
    if(!show_||!caret||!owner){if(window_)ShowWindow(window_,SW_HIDE);return;}
    if(!window_){WNDCLASSEXW wc{sizeof(wc)};wc.lpfnWndProc=WndProc;wc.hInstance=g_module;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.lpszClassName=L"IDM.Alpha.Candidate";
        RegisterClassExW(&wc);window_=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,wc.lpszClassName,L"IDM",WS_POPUP|WS_BORDER,0,0,1,1,owner,nullptr,g_module,this);if(!window_)return;}
    SetWindowLongPtrW(window_,GWLP_HWNDPARENT,reinterpret_cast<LONG_PTR>(owner));
    dpi_=static_cast<int>(GetDpiForWindow(owner));if(!dpi_)dpi_=96;
    rowHeight_=MulDiv(36,dpi_,96);topHeight_=MulDiv(42,dpi_,96);
    if(font_)DeleteObject(font_);font_=CreateFontW(-MulDiv(16,dpi_,96),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
    int rows=static_cast<int>(std::min<size_t>(5,state.count()-std::min(state.count(),state.selected/5*5)));
    int width=MulDiv(430,dpi_,96),height=topHeight_+rowHeight_*std::max(1,rows)+CandidateFooterHeight(state_,dpi_);
    MONITORINFO info{sizeof(info)};GetMonitorInfoW(MonitorFromRect(caret,MONITOR_DEFAULTTONEAREST),&info);
    int x=std::clamp<LONG>(caret->left,info.rcWork.left,std::max<LONG>(info.rcWork.left,info.rcWork.right-width));
    int y=caret->bottom+MulDiv(4,dpi_,96);if(y+height>info.rcWork.bottom)y=caret->top-height-MulDiv(4,dpi_,96);y=std::max<int>(y,info.rcWork.top);
    bool wasShown=IsWindowVisible(window_)!=FALSE;
    SetWindowPos(window_,HWND_TOP,x,y,width,height,SWP_NOACTIVATE|SWP_SHOWWINDOW);
    InvalidateRect(window_,nullptr,FALSE);
    NotifyWinEvent(wasShown?EVENT_OBJECT_IME_CHANGE:EVENT_OBJECT_IME_SHOW,window_,OBJID_CLIENT,CHILDID_SELF);
}
void CandidateUI::Paint(HDC dc){
    RECT client{};GetClientRect(window_,&client);
    PaintCandidatePane(dc,client,font_,dpi_,state_,gloss_);
}
LRESULT CALLBACK CandidateUI::WndProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    auto self=reinterpret_cast<CandidateUI*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(msg==WM_NCCREATE){self=static_cast<CandidateUI*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));}
    if(!self)return DefWindowProcW(hwnd,msg,wp,lp);
    if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(msg==WM_ERASEBKGND)return 1;
    if(msg==WM_PAINT){PAINTSTRUCT ps{};HDC dc=BeginPaint(hwnd,&ps);self->Paint(dc);EndPaint(hwnd,&ps);return 0;}
    if(msg==WM_LBUTTONDOWN){self->pressed_=self->snapshot_;return 0;}
    if(msg==WM_LBUTTONUP&&self->service_){bool current=self->pressed_&&self->pressed_==self->snapshot_;self->pressed_=0;if(!current)return 0;int row=(GET_Y_LPARAM(lp)-self->topHeight_)/self->rowHeight_;if(GET_Y_LPARAM(lp)>=self->topHeight_&&row>=0&&row<5){size_t i=self->state_.selected/5*5+row;if(i<self->state_.count())self->service_->Select(i,true);}return 0;}
    return DefWindowProcW(hwnd,msg,wp,lp);
}
