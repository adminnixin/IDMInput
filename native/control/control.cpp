#include "../common.h"
#include <shellapi.h>
#include <richedit.h>
#include <cstdio>

static HFONT font=nullptr;static HINSTANCE instance=nullptr;static HWND editor=nullptr;
static HRESULT Enable(bool enabled){
    ComPtr<ITfInputProcessorProfiles> profiles;HRESULT hr=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_ITfInputProcessorProfiles,reinterpret_cast<void**>(profiles.put()));
    if(FAILED(hr))return hr;hr=profiles->EnableLanguageProfile(IDM_CLSID,IDM_LANG,IDM_PROFILE,enabled?TRUE:FALSE);if(FAILED(hr))return hr;
    HMODULE input=LoadLibraryExW(L"input.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);if(!input)return HRESULT_FROM_WIN32(GetLastError());
    using Fn=BOOL(WINAPI*)(LPCWSTR,DWORD);auto install=reinterpret_cast<Fn>(GetProcAddress(input,"InstallLayoutOrTip"));
    // ILOT_UNINSTALL = 0x00000001. Never use ILOT_DISABLED or force-default flags.
    BOOL ok=install?install(IDM_TIP_STRING,enabled?0:1):FALSE;DWORD error=GetLastError();FreeLibrary(input);return ok?S_OK:HRESULT_FROM_WIN32(error?error:ERROR_INVALID_FUNCTION);
}
static bool IsElevated(){HANDLE token=nullptr;TOKEN_ELEVATION value{};DWORD bytes=0;if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token))return true;BOOL ok=GetTokenInformation(token,TokenElevation,&value,sizeof(value),&bytes);CloseHandle(token);return !ok||value.TokenIsElevated!=0;}
static void Explain(HWND owner,HRESULT hr,const wchar_t* success){wchar_t text[1000]{};
    if(SUCCEEDED(hr))wcscpy_s(text,success);else swprintf_s(text,L"操作失败：0x%08X。\n请确认软件已由安装器安装，并在普通用户身份下运行此向导。",static_cast<unsigned>(hr));
    MessageBoxW(owner,text,L"IDM 输入法",MB_OK|(SUCCEEDED(hr)?MB_ICONINFORMATION:MB_ICONERROR));}
static HWND Add(HWND parent,const wchar_t* klass,const wchar_t* text,DWORD style,int x,int y,int w,int h,int id=0){HWND child=CreateWindowExW(0,klass,text,WS_CHILD|WS_VISIBLE|style,x,y,w,h,parent,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),instance,nullptr);SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(font),TRUE);return child;}
static LRESULT CALLBACK WindowProc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE:
        font=CreateFontW(-18,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
        Add(hwnd,L"STATIC",L"IDM 中英学习输入法",0,26,22,720,34);
        Add(hwnd,L"STATIC",L"0.1.2 Alpha · 原生 Windows TSF · 离线输入",0,26,62,720,30);
        Add(hwnd,L"BUTTON",L"为当前用户启用",BS_PUSHBUTTON|WS_TABSTOP,26,106,205,42,100);
        Add(hwnd,L"BUTTON",L"打开 Windows 输入设置",BS_PUSHBUTTON|WS_TABSTOP,247,106,245,42,101);
        Add(hwnd,L"BUTTON",L"停用 IDM",BS_PUSHBUTTON|WS_TABSTOP,508,106,170,42,102);
        Add(hwnd,L"STATIC",L"启用后按 Win + Space 选择 IDM。未出现时请注销后重新登录。\n空格：中文；1–5：选词；PgUp/PgDn：翻页；Enter：拼音原样输入。\nTab：进入少量英文演示义项；Esc：返回中文，再按一次取消组词。\n单独轻按 Shift：中英切换；Ctrl + Space 保留给应用。\n语言栏菜单可切换中文学习、中文专注和英文直通。",0,26,170,715,132);
        Add(hwnd,L"STATIC",L"练习区（请选择系统 IDM 后输入 xuexi，空格输入“学习”；Tab、2 输入 study）",0,26,313,715,48);
        editor=Add(hwnd,MSFTEDIT_CLASS,L"",ES_MULTILINE|ES_AUTOVSCROLL|WS_VSCROLL|WS_TABSTOP|WS_BORDER,26,366,714,130,110);
        Add(hwnd,L"STATIC",L"默认不保存输入，不读剪贴板，不联网，不自动改变正文。\n本版英文演示义项未完成人工审校；完整学习中心、收藏、下一词联想暂未开放。\nAlpha 未签名；Word、聊天应用、受限宿主和干净机器兼容性仍待验收。\n安装与卸载独立于原“边打边学”桌面版。",0,26,517,714,105);
        return 0;
    case WM_COMMAND:
        if(LOWORD(wp)==100){if(IsElevated()){MessageBoxW(hwnd,L"请关闭管理员窗口，从开始菜单以普通用户身份打开 IDM 启用向导。\n这样会启用到你当前登录的账户，避免启用到另一管理员账户。",L"IDM",MB_OK|MB_ICONINFORMATION);break;}Explain(hwnd,Enable(true),L"已为当前用户添加 IDM。\n现在按 Win + Space 选择 IDM。未出现时请注销后重新登录。\n现有默认输入法保持不变。");}
        else if(LOWORD(wp)==102)Explain(hwnd,Enable(false),L"已停用当前账户的 IDM。其他输入法保留。\n卸载软件请使用 Windows 设置 → 应用 → IDM 中英学习输入法。");
        else if(LOWORD(wp)==101)ShellExecuteW(hwnd,L"open",L"ms-settings:typing",nullptr,nullptr,SW_SHOWNORMAL);
        return 0;
    case WM_DESTROY:if(font)DeleteObject(font);PostQuitMessage(0);return 0;
    }return DefWindowProcW(hwnd,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,LPWSTR,int show){
    HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(init))return 1;
    int argc=0;LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);int result=0;
    if(argc>1){
        HRESULT hr=E_INVALIDARG;
        if((wcscmp(argv[1],L"--register")==0||wcscmp(argv[1],L"--unregister")==0)&&argc==3){
            HMODULE dll=LoadLibraryExW(argv[2],nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
            if(dll){using Fn=HRESULT(__stdcall*)();auto fn=reinterpret_cast<Fn>(GetProcAddress(dll,wcscmp(argv[1],L"--register")==0?"DllRegisterServer":"DllUnregisterServer"));hr=fn?fn():E_NOINTERFACE;FreeLibrary(dll);}else hr=HRESULT_FROM_WIN32(GetLastError());
        }else if(wcscmp(argv[1],L"--enable")==0)hr=IsElevated()?E_ACCESSDENIED:Enable(true);
        else if(wcscmp(argv[1],L"--disable")==0)hr=Enable(false);
        if(FAILED(hr)){char text[80]{};int n=sprintf_s(text,"IDM operation failed HRESULT 0x%08X\n",static_cast<unsigned>(hr));DWORD done=0;WriteFile(GetStdHandle(STD_ERROR_HANDLE),text,n,&done,nullptr);result=1;}
    }else{
        instance=inst;LoadLibraryExW(L"msftedit.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        WNDCLASSEXW wc{sizeof(wc)};wc.lpfnWndProc=WindowProc;wc.hInstance=inst;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);wc.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));wc.lpszClassName=L"IDM.Alpha.Control";RegisterClassExW(&wc);
        HWND window=CreateWindowExW(0,wc.lpszClassName,L"IDM 输入法 · 启用与使用",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,790,685,nullptr,nullptr,inst,nullptr);
        if(!window)result=1;else{ShowWindow(window,show);UpdateWindow(window);MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){if(!IsDialogMessageW(window,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}}
    }
    if(argv)LocalFree(argv);CoUninitialize();return result;
}
