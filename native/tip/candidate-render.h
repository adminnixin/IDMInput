#pragma once
#include "../engine/engine.h"

inline int CandidateFooterHeight(const idm::State& state,int dpi){
    return MulDiv(state.english||!state.notice.empty()||!state.count()?68:42,dpi,96);
}

// Shared by the native candidate window and the offscreen visual preview.
inline void PaintCandidatePane(HDC dc,const RECT& client,HFONT font,int dpi,const idm::State& state,bool showGloss){
    const int saved=SaveDC(dc);
    HIGHCONTRASTW hc{sizeof(hc)};SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0);
    const bool contrast=(hc.dwFlags&HCF_HIGHCONTRASTON)!=0;
    const COLORREF bg=contrast?GetSysColor(COLOR_WINDOW):RGB(252,249,243);
    const COLORREF ink=contrast?GetSysColor(COLOR_WINDOWTEXT):RGB(39,43,41);
    HBRUSH brush=CreateSolidBrush(bg);FillRect(dc,&client,brush);DeleteObject(brush);
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,ink);SelectObject(dc,font);
    const int pad=MulDiv(14,dpi,96),gap=MulDiv(18,dpi,96);
    const int topHeight=MulDiv(42,dpi,96),rowHeight=MulDiv(36,dpi,96);
    RECT title{pad,0,client.right-pad,topHeight};
    std::wstring text=(state.english?L"将输入英文 · 演示义项  ":L"IDM · ")+Wide(state.preedit);
    DrawTextW(dc,text.c_str(),-1,&title,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
    const size_t first=std::min(state.selected/5*5,state.count()),count=std::min(first+5,state.count());
    int labelWidth=MulDiv(72,dpi,96);
    for(size_t i=first;i<count;++i){
        text=std::to_wstring(i-first+1)+L"  "+(state.english?state.englishSenses[i].text:state.candidates[i].word);
        SIZE extent{};GetTextExtentPoint32W(dc,text.c_str(),static_cast<int>(text.size()),&extent);
        labelWidth=std::max<int>(labelWidth,extent.cx);
    }
    labelWidth=std::min<int>(labelWidth,std::max<LONG>(0,(client.right-pad*2)*2/5));
    for(size_t i=first;i<count;++i){
        RECT row{pad/2,topHeight+static_cast<LONG>((i-first)*rowHeight),client.right-pad/2,topHeight+static_cast<LONG>((i-first+1)*rowHeight)};
        const bool selected=i==state.selected;
        if(selected){HBRUSH b=CreateSolidBrush(contrast?GetSysColor(COLOR_HIGHLIGHT):RGB(223,236,226));FillRect(dc,&row,b);DeleteObject(b);}
        const COLORREF primary=contrast&&selected?GetSysColor(COLOR_HIGHLIGHTTEXT):ink;
        const std::wstring secondary=state.english?state.englishSenses[i].hint:(showGloss?state.candidates[i].gloss:L"");
        RECT label{pad,row.top,secondary.empty()?client.right-pad:pad+labelWidth,row.bottom};
        SetTextColor(dc,primary);
        text=std::to_wstring(i-first+1)+L"  "+(state.english?state.englishSenses[i].text:state.candidates[i].word);
        DrawTextW(dc,text.c_str(),-1,&label,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
        if(!secondary.empty()){
            RECT meaning{pad+labelWidth+gap,row.top,client.right-pad,row.bottom};
            SetTextColor(dc,contrast?primary:(selected?RGB(57,78,64):RGB(92,104,98)));
            DrawTextW(dc,secondary.c_str(),-1,&meaning,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
        }
    }
    SetTextColor(dc,ink);
    const int bottom=topHeight+rowHeight*static_cast<int>(std::max<size_t>(1,count-first));
    RECT notice{pad,bottom+MulDiv(6,dpi,96),client.right-pad,client.bottom-MulDiv(28,dpi,96)};
    if(!state.notice.empty())text=state.notice;
    else if(state.english)text=L"未完成人工审校，请结合语境选择。";
    else if(!state.count())text=L"暂无候选 · Enter 原样输入 · Esc 取消";
    else text=L"";
    DrawTextW(dc,text.c_str(),-1,&notice,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
    RECT help{pad,client.bottom-MulDiv(26,dpi,96),client.right-pad,client.bottom};
    text=state.english?L"空格 / 数字确认 · Esc 回中文":L"空格中文 · Tab 英文演示 · Enter 拼音 · PgDn 翻页";
    DrawTextW(dc,text.c_str(),-1,&help,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
    RestoreDC(dc,saved);
}
