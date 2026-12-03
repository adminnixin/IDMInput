#include "../native/tip/candidate-render.h"
#include <fstream>
#include <iterator>

int wmain(int argc,wchar_t** argv){
    if(argc!=3)return 2;
    std::ifstream input(argv[1],std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(input)),std::istreambuf_iterator<char>());
    idm::Dictionary dictionary(bytes.data(),bytes.size());if(!dictionary.valid())return 3;
    idm::State chinese;chinese.preedit="xuexi";chinese.refresh(dictionary);
    idm::State english=idm::Handle(dictionary,chinese,{idm::Key::Tab}).next;
    idm::State longGloss=chinese;
    longGloss.candidates[0].gloss=L"to study / to learn / a deliberately long preview gloss that must stay on this row and end with an ellipsis";
    const int width=1160,height=1010;
    HDC dc=CreateCompatibleDC(nullptr);
    BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=width;info.bmiHeader.biHeight=-height;
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
    void* pixels=nullptr;HBITMAP bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    if(!bitmap){DeleteDC(dc);return 4;}
    auto old=SelectObject(dc,bitmap);RECT canvas{0,0,width,height};FillRect(dc,&canvas,GetSysColorBrush(COLOR_BTNFACE));
    HFONT heading=CreateFontW(-18,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
    auto panel=[&](int x,int y,int dpi,const idm::State& state,bool gloss,const wchar_t* title){
        SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(39,43,41));SelectObject(dc,heading);
        RECT caption{x,y-32,x+MulDiv(430,dpi,96),y};DrawTextW(dc,title,-1,&caption,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);
        const int saved=SaveDC(dc);SetViewportOrgEx(dc,x,y,nullptr);
        const size_t first=std::min(state.selected/5*5,state.count());
        RECT pane{0,0,MulDiv(430,dpi,96),MulDiv(42,dpi,96)+MulDiv(36,dpi,96)*static_cast<int>(std::max<size_t>(1,std::min<size_t>(5,state.count()-first)))+CandidateFooterHeight(state,dpi)};
        HFONT font=CreateFontW(-MulDiv(16,dpi,96),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
        PaintCandidatePane(dc,pane,font,dpi,state,gloss);RestoreDC(dc,saved);DeleteObject(font);
    };
    panel(16,48,96,chinese,true,L"中文学习 · 100% 缩放 · 真实词库");
    panel(492,48,144,chinese,true,L"中文学习 · 150% 缩放 · 真实词库");
    panel(16,486,96,english,true,L"英文选择层 · 100% 缩放");
    panel(492,486,144,longGloss,true,L"长释义省略预览 · 150% 缩放");
    panel(16,708,96,chinese,false,L"中文专注 / 私密 · 隐藏英文");
    GdiFlush();
    BITMAPFILEHEADER file{};file.bfType=0x4d42;file.bfOffBits=sizeof(file)+sizeof(BITMAPINFOHEADER);file.bfSize=file.bfOffBits+width*height*4;
    std::ofstream output(argv[2],std::ios::binary);output.write(reinterpret_cast<const char*>(&file),sizeof(file));
    output.write(reinterpret_cast<const char*>(&info.bmiHeader),sizeof(info.bmiHeader));output.write(static_cast<const char*>(pixels),width*height*4);
    const bool written=output.good();SelectObject(dc,old);DeleteObject(bitmap);DeleteObject(heading);DeleteDC(dc);
    return written?0:5;
}
