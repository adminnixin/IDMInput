#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <msctf.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <atomic>
#include <memory>
#include <deque>

// Stable identities, independent of the legacy desktop application.
inline constexpr GUID IDM_CLSID = {0x9dd61541,0x632b,0x4ee8,{0x83,0x27,0x84,0x75,0x3f,0xf6,0xcd,0x98}};
inline constexpr GUID IDM_PROFILE = {0x16fefacd,0x7951,0x4972,{0x82,0x91,0xec,0xfb,0x4b,0x2a,0x5e,0x84}};
inline constexpr GUID IDM_UI = {0x70b20f47,0xc469,0x4cc4,{0x8c,0x1f,0x56,0x6d,0xf3,0xe7,0xc7,0x8e}};
inline constexpr GUID IDM_ATTRIBUTE = {0xab1b66b9,0x10e1,0x493e,{0xb8,0x58,0xf2,0xc5,0xae,0xab,0x91,0x43}};
inline constexpr LANGID IDM_LANG = 0x0804;
inline constexpr wchar_t IDM_NAME[] = L"IDM 中英学习输入法 (Alpha)";
inline constexpr wchar_t IDM_TIP_STRING[] = L"0804:{9DD61541-632B-4EE8-8327-84753FF6CD98}{16FEFACD-7951-4972-8291-ECFB4B2A5E84}";

template<class T> class ComPtr {
    T* p_ = nullptr;
public:
    ComPtr() = default;
    explicit ComPtr(T* p) : p_(p) { if(p_) p_->AddRef(); }
    ComPtr(const ComPtr& x) : ComPtr(x.p_) {}
    ComPtr(ComPtr&& x) noexcept : p_(x.p_) { x.p_=nullptr; }
    ~ComPtr() { reset(); }
    ComPtr& operator=(const ComPtr& x) { if(this!=&x) {reset();p_=x.p_;if(p_)p_->AddRef();}return *this; }
    ComPtr& operator=(ComPtr&& x) noexcept { if(this!=&x){reset();p_=x.p_;x.p_=nullptr;}return *this; }
    T* get() const {return p_;}
    T* operator->() const {return p_;}
    explicit operator bool() const {return p_!=nullptr;}
    T** put() {reset();return &p_;}
    void attach(T* p) {reset();p_=p;}
    T* detach() {T* p=p_;p_=nullptr;return p;}
    void reset() {if(p_){T* p=p_;p_=nullptr;p->Release();}}
};

inline std::wstring Wide(const std::string& s) {
    if(s.empty()) return {};
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0);
    if(!n) return {};
    std::wstring w(n,L'\0');
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),w.data(),n);
    return w;
}
inline std::string Utf8(const std::wstring& s) {
    if(s.empty()) return {};
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0,nullptr,nullptr);
    if(!n) return {};
    std::string out(n,'\0');
    WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),out.data(),n,nullptr,nullptr);
    return out;
}
