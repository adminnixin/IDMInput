#include "engine.h"
#include <cstring>
#include <unordered_map>

namespace idm {
uint32_t Dictionary::u32(size_t at)const{uint32_t n=0;std::memcpy(&n,bytes_+at,4);return n;}
bool Dictionary::goodString(uint32_t at)const{return poolAt_<=size_&&at<size_-poolAt_&&std::memchr(bytes_+poolAt_+at,0,size_-poolAt_-at)!=nullptr;}
const char* Dictionary::stringAt(uint32_t at)const{return reinterpret_cast<const char*>(bytes_+poolAt_+at);}
Dictionary::Dictionary(const void* data,size_t size):bytes_(static_cast<const uint8_t*>(data)),size_(size){
    auto bad=[this](){bytes_=nullptr;rows_=keys_=refs_=senses_=0;};
    if(!data||size<48||size>128*1024*1024){bad();return;}
    version_=u32(8);
    if((version_!=1&&version_!=2)||std::memcmp(data,version_==1?"IDMDICT1":"IDMDICT2",8)){bad();return;}
    rowSize_=version_==2?40:24;
    rows_=u32(12);keys_=u32(16);refs_=u32(20);senses_=u32(24);
    rowAt_=u32(28);keyAt_=u32(32);refAt_=u32(36);senseAt_=u32(40);poolAt_=u32(44);
    if(rowAt_!=48||uint64_t(rowAt_)+uint64_t(rows_)*rowSize_!=keyAt_||uint64_t(keyAt_)+uint64_t(keys_)*12!=refAt_||uint64_t(refAt_)+uint64_t(refs_)*4!=senseAt_||uint64_t(senseAt_)+uint64_t(senses_)*16!=poolAt_||poolAt_>=size){bad();return;}
    for(uint32_t i=0;i<rows_;++i)for(uint32_t j=0;j<rowSize_/4;++j){
        if(j==5)continue;
        if(!goodString(u32(rowAt_+i*rowSize_+j*4))){bad();return;}
    }
    for(uint32_t i=0;i<refs_;++i)if(u32(refAt_+i*4)>=rows_){bad();return;}
    const char* previous=nullptr;
    for(uint32_t i=0;i<keys_;++i){size_t k=keyAt_+i*12;uint32_t off=u32(k),start=u32(k+4),count=u32(k+8);
        if(!goodString(off)||uint64_t(start)+count>refs_||count>rows_||(version_==1&&count>90)){bad();return;}
        const char* current=stringAt(off);if(previous&&std::strcmp(previous,current)>=0){bad();return;}previous=current;
        // Only exact paths may exceed the bounded hot candidate list.
        for(uint32_t n=90;n<count;++n){uint32_t r=rowAt_+u32(refAt_+(start+n)*4)*rowSize_;
            if(std::strcmp(stringAt(u32(r+12)),current)){bad();return;}}
    }
    for(uint32_t i=0;i<senses_;++i)for(int j=0;j<4;++j)if(!goodString(u32(senseAt_+i*16+j*4))){bad();return;}
}
std::string Normalize(std::string raw){
    std::string out;for(char c:raw){if(c>='A'&&c<='Z')c+=32;if((c>='a'&&c<='z')||c=='\'')out+=c;else return {};}
    return out;
}
static std::vector<std::string> SplitIds(const char* text){
    std::vector<std::string> out;std::string value=text;size_t from=0;
    while(from<value.size()){size_t end=value.find('\x1f',from);out.push_back(value.substr(from,end==std::string::npos?end:end-from));if(end==std::string::npos)break;from=end+1;}
    return out;
}
static void MergeIds(std::vector<std::string>& target,const std::vector<std::string>& source){
    for(const auto& id:source)if(std::find(target.begin(),target.end(),id)==target.end())target.push_back(id);
}
std::vector<Candidate> Dictionary::lookup(const std::string& q,const std::string& raw,bool exactOnly)const{
    std::vector<Candidate> out;if(!valid()||q.empty())return out;
    uint32_t lo=0,hi=keys_;while(lo<hi){uint32_t mid=lo+(hi-lo)/2;int cmp=std::strcmp(stringAt(u32(keyAt_+mid*12)),q.c_str());if(cmp<0)lo=mid+1;else hi=mid;}
    if(lo>=keys_||q!=stringAt(u32(keyAt_+lo*12)))return out;
    uint32_t at=keyAt_+lo*12,start=u32(at+4),count=u32(at+8);
    std::unordered_map<std::wstring,size_t> displayed;
    for(uint32_t n=0;n<count;++n){uint32_t r=rowAt_+u32(refAt_+(start+n)*4)*rowSize_;
        std::string p=stringAt(u32(r+4)),full=stringAt(u32(r+12));if(exactOnly&&full!=q)continue;
        bool accept=true;
        if(raw.find('\'')!=std::string::npos){size_t from=0,pfrom=0;for(;;){size_t to=raw.find('\'',from),pto=p.find(' ',pfrom);std::string part=raw.substr(from,to==std::string::npos?to:to-from),syllable=p.substr(pfrom,pto==std::string::npos?pto:pto-pfrom);
            if((to!=std::string::npos&&part!=syllable)||(to==std::string::npos&&syllable.rfind(part,0)!=0)){accept=false;break;}
            if(to==std::string::npos)break;if(pto==std::string::npos){accept=false;break;}from=to+1;pfrom=pto+1;
        }}
        if(!accept)continue;
        Candidate c;c.word=Wide(stringAt(u32(r)));c.gloss=Wide(stringAt(u32(r+8)));c.pinyin=p;c.full=full;c.consume=raw.size();c.complete=full==q;
        if(version_==2){c.lexemeId=stringAt(u32(r+24));c.readingIds=SplitIds(stringAt(u32(r+28)));
            c.sourceIds=SplitIds(stringAt(u32(r+32)));c.toneReadings=SplitIds(stringAt(u32(r+36)));}
        if(c.word.empty())continue;
        auto found=displayed.find(c.word);
        if(found!=displayed.end()){
            // All rows in this lookup consume the same raw range. Keep the first
            // ranked display; preserve the identities of alternative readings.
            auto& existing=out[found->second];MergeIds(existing.readingIds,c.readingIds);
            MergeIds(existing.sourceIds,c.sourceIds);MergeIds(existing.toneReadings,c.toneReadings);
        }else {displayed.emplace(c.word,out.size());out.push_back(std::move(c));}
    }
    return out;
}
std::vector<Candidate> Dictionary::search(const std::string& input)const{
    const std::string raw=Normalize(input);std::string q=raw;q.erase(std::remove(q.begin(),q.end(),'\''),q.end());
    if(q.size()>128)return {};auto out=lookup(q,raw,false);
    if(out.empty()&&raw.find('\'')==std::string::npos){for(size_t n=q.size();n>1;){--n;out=lookup(q.substr(0,n),q.substr(0,n),true);if(!out.empty()){for(auto& c:out){c.consume=n;c.complete=false;}break;}}}
    return out;
}
std::vector<Sense> Dictionary::senses(const Candidate& c)const{
    std::vector<Sense> out;if(!valid()||!c.complete)return out;
    const std::string word=Utf8(c.word);for(uint32_t i=0;i<senses_;++i){uint32_t r=senseAt_+i*16;
        if(word==stringAt(u32(r))&&c.full==stringAt(u32(r+4)))out.push_back({Wide(stringAt(u32(r+8))),Wide(stringAt(u32(r+12)))});
    }return out;
}
const Dictionary& EmbeddedDictionary(HMODULE module){
    static const Dictionary dictionary([module](){HRSRC r=FindResourceW(module,MAKEINTRESOURCEW(101),RT_RCDATA);return r?LockResource(LoadResource(module,r)):nullptr;}(),[module](){HRSRC r=FindResourceW(module,MAKEINTRESOURCEW(101),RT_RCDATA);return r?SizeofResource(module,r):0;}());
    return dictionary;
}
void State::refresh(const CandidateEngine& d){candidates=d.search(preedit);selected=0;english=false;englishSenses.clear();notice.clear();caret=std::min(caret,preedit.size());}
Transition Handle(const CandidateEngine& d,const State& s,const Input& in){
    Transition t{s};State& n=t.next;
    auto clear=[&](){n=State{};};
    auto raw=[&](const std::wstring& tail=L""){t.commit=Wide(n.preedit)+tail;clear();t.changed=true;};
    auto choose=[&](size_t at){if(n.english){if(at<n.englishSenses.size()){t.commit=n.englishSenses[at].text;clear();t.changed=true;}else n.notice=L"此页没有该英文选项";}else if(at<n.candidates.size()){
        Candidate c=n.candidates[at];t.commit=c.word;n.preedit.erase(0,std::min(c.consume,n.preedit.size()));n.caret=n.preedit.size();n.refresh(d);t.changed=true;
    }else raw(std::wstring(1,in.ch));};
    if(s.preedit.empty()&&in.key!=Key::Letter)return t;
    t.consumed=true;t.changed=true;
    switch(in.key){
    case Key::Letter: n.english=false;if(n.preedit.size()>=128){n.notice=L"已达 128 字符，请先确认";break;}n.preedit.insert(n.caret,1,static_cast<char>(in.ch));++n.caret;n.refresh(d);break;
    case Key::Space: if(n.count())choose(n.selected);else raw(L" ");break;
    case Key::Digit:
        if(in.ch<L'1'||in.ch>L'5'){if(n.english)n.notice=L"此页没有该英文选项";else raw(std::wstring(1,in.ch));}
        else choose(n.selected/5*5+static_cast<size_t>(in.ch-L'1'));break;
    case Key::Enter: raw();break;
    case Key::Escape: if(n.english){n.english=false;n.englishSenses.clear();n.selected=0;}else clear();break;
    case Key::Back: if(n.english){n.english=false;n.selected=0;}if(n.caret){n.preedit.erase(--n.caret,1);}n.refresh(d);break;
    case Key::Delete: if(n.english){n.english=false;n.selected=0;}if(n.caret<n.preedit.size())n.preedit.erase(n.caret,1);n.refresh(d);break;
    case Key::Left: n.english=false;n.selected=0;if(n.caret)--n.caret;break;
    case Key::Right: n.english=false;n.selected=0;if(n.caret<n.preedit.size())++n.caret;break;
    case Key::Home: n.english=false;n.selected=0;n.caret=0;break;
    case Key::End: n.english=false;n.selected=0;n.caret=n.preedit.size();break;
    case Key::Up: if(n.selected)--n.selected;break;
    case Key::Down: if(n.selected+1<n.count())++n.selected;break;
    case Key::PageUp: n.selected=n.selected>=5?n.selected-5:0;break;
    case Key::PageDown: if(n.count())n.selected=std::min(n.selected+5,n.count()-1);break;
    case Key::Tab:
        if(n.english){n.english=false;n.englishSenses.clear();n.selected=0;break;}
        if(!in.shift&&n.selected<n.candidates.size())n.englishSenses=d.senses(n.candidates[n.selected]);
        if(!n.englishSenses.empty()){n.english=true;n.selected=0;n.notice.clear();}else {raw();t.consumed=false;}break;
    case Key::Shortcut: raw();t.consumed=false;break;
    case Key::Symbol:
        if(in.ch==L'\''&&!n.english){if(n.preedit.size()<128){n.preedit.insert(n.caret,1,'\'');++n.caret;n.refresh(d);}else n.notice=L"已达 128 字符，请先确认";}
        else raw(std::wstring(1,in.ch));break;
    }
    return t;
}
}
