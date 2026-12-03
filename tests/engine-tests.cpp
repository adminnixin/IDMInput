#include "../native/engine/engine.h"
#include <fstream>
#include <iostream>
#include <random>
#include <chrono>
#include <sstream>
#include <unordered_map>
#include <unordered_set>
#include <cstring>

static int passed=0,failed=0;
static void Check(bool ok,const char* name){if(ok)++passed;else{++failed;std::cerr<<"FAIL "<<name<<"\n";}}
int wmain(int argc,wchar_t** argv){
    using namespace idm;const auto& d=EmbeddedDictionary(GetModuleHandleW(nullptr));Check(d.valid()&&d.count()>120000,"embedded full dictionary");
    auto type=[&](State& s,const std::string& text){for(char ch:text){auto t=Handle(d,s,{ch=='\''?Key::Symbol:Key::Letter,static_cast<wchar_t>(ch)});Check(t.consumed&&t.commit.empty(),"preedit never commits on letters");s=std::move(t.next);}};
    State s;type(s,"nihao");Check(!s.candidates.empty()&&s.candidates[0].word==L"你好","nihao first candidate");
    auto t=Handle(d,s,{Key::Space});Check(t.commit==L"你好"&&t.next.preedit.empty(),"one Chinese commit");
    Check(!Handle(d,t.next,{Key::Space}).consumed&&!Handle(d,t.next,{Key::Digit,L'1'}).consumed,"idle space/digits pass");
    t=Handle(d,s,{Key::Enter});Check(t.commit==L"nihao"&&t.consumed,"Enter commits raw and consumes enter");
    t=Handle(d,s,{Key::Escape});Check(t.commit.empty()&&t.next.preedit.empty(),"Escape cancels");
    s={};type(s,"xuexi");t=Handle(d,s,{Key::Tab});Check(t.next.english&&t.commit.empty()&&t.next.englishSenses.size()==2,"explicit demo layer");
    t=Handle(d,t.next,{Key::Digit,L'2'});Check(t.commit==L"study"&&t.next.preedit.empty(),"study commit, no Chinese or space");
    t=Handle(d,s,{Key::Tab});t=Handle(d,t.next,{Key::Escape});Check(!t.next.english&&t.next.preedit=="xuexi","English Escape returns to pinyin");
    t=Handle(d,t.next,{Key::Escape});Check(t.next.preedit.empty(),"second Escape cancels");
    t=Handle(d,s,{Key::Tab});t=Handle(d,t.next,{Key::Digit,L'9'});Check(t.next.english&&t.commit.empty(),"invalid English digit never commits");
    t=Handle(d,s,{Key::Symbol,L'!'});Check(t.commit==L"xuexi!","literal punctuation commits raw");
    t=Handle(d,s,{Key::Shortcut});Check(!t.consumed&&t.commit==L"xuexi","shortcut finalizes raw then passes");
    s={};type(s,"xx");Check(!s.candidates.empty(),"abbreviation candidates");t=Handle(d,s,{Key::Tab});Check(!t.next.english&&!t.consumed&&t.commit==L"xx","abbreviation cannot enter English layer");
    s={};type(s,"xuexi");t=Handle(d,s,{Key::Tab,0,true});Check(t.commit==L"xuexi"&&!t.consumed,"Shift Tab navigation");
    s={};type(s,"zzzzzzzz");t=Handle(d,s,{Key::Space});Check(t.commit==L"zzzzzzzz "&&t.next.preedit.empty(),"missing candidate literal fallback");
    s={};type(s,"nihaoma");auto expected=d.search("nihaoma");Check(!expected.empty()&&expected[0].consume==5,"partial Chinese range");
    t=Handle(d,s,{Key::Space});Check(t.commit==L"你好"&&t.next.preedit=="ma","partial commit retains remainder");
    s={};type(s,"ni");t=Handle(d,s,{Key::Left});s=t.next;t=Handle(d,s,{Key::Letter,L'a'});Check(t.next.preedit=="nai"&&t.next.caret==2,"preedit caret inserts inside");
    t=Handle(d,t.next,{Key::Back});Check(t.next.preedit=="ni","backspace only preedit");
    s={};type(s,"xian");auto plain=d.search("xian"),split=d.search("xi'an");Check(!plain.empty()&&!split.empty()&&split[0].pinyin.rfind("xi an",0)==0,"apostrophe syllable boundary");
    s={};type(s,std::string(128,'a'));t=Handle(d,s,{Key::Letter,L'b'});Check(t.next.preedit.size()==128&&!t.next.notice.empty(),"length cap preserves existing input");
    s={};type(s,"shi");t=Handle(d,s,{Key::PageDown});Check(t.next.selected==5,"candidate pagination");auto selected=t.next.candidates[5].word;t=Handle(d,t.next,{Key::Digit,L'1'});Check(t.commit==selected,"digit selects correct page");
    t=Handle(d,s,{Key::Digit,L'6'});Check(t.commit==L"shi6","unshown candidates cannot be selected by digit 6");
    std::ifstream eval(argc>1?argv[1]:L"tests/eval-input.txt",std::ios::binary);std::string line;int total=0,top1=0,top5=0;std::vector<std::string> misses;
    while(std::getline(eval,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();if(line.empty()||line[0]=='#')continue;auto bar=line.find('|');if(bar==std::string::npos)continue;std::string query=line.substr(0,bar);std::wstring answer=Wide(line.substr(bar+1));auto results=d.search(query);++total;
        if(!results.empty()&&results[0].word==answer)++top1;bool found=false;for(size_t i=0;i<std::min<size_t>(5,results.size());++i)if(results[i].word==answer)found=true;
        if(found)++top5;else misses.push_back(query);
    }
    Check(total==224,"original frozen 224 inputs unchanged");
    Check(top1>=177&&top5>=208,"historical candidate quality does not regress");
    auto hc=d.search("hc");Check(std::count_if(hc.begin(),hc.end(),[](const Candidate& c){return c.word==L"好吃";})==1,"no duplicate display slots");
    auto hao=d.search("haochi");auto haoIt=std::find_if(hao.begin(),hao.end(),[](const Candidate& c){return c.word==L"好吃";});
    Check(haoIt!=hao.end()&&haoIt->readingIds.size()==2&&haoIt->sourceIds.size()==2&&haoIt->toneReadings.size()==2,"tonal identities survive merging");
    auto modern=d.search("xiaochengxu");Check(!modern.empty()&&modern[0].word==L"小程序"&&modern[0].gloss.empty(),"Chinese independent of English gloss");
    Check(!plain.empty()&&plain[0].word!=L"见","rare reading does not inherit dominant frequency");
    std::mt19937 rng(1082026);for(int i=0;i<10000;++i){std::string q;for(unsigned j=0,n=rng()%140;j<n;++j)q+=static_cast<char>('a'+rng()%26);auto out=d.search(q);
        bool bounded=out.size()<=d.count();size_t nonExact=0;std::unordered_set<std::wstring> shown;
        for(auto& c:out){if(c.full!=q.substr(0,c.consume))++nonExact;if(c.consume>q.size()||!shown.insert(c.word).second)bounded=false;}
        Check(bounded&&nonExact<=90,"bounded fuzz query with unique displays and valid ranges");}
    HRSRC resource=FindResourceW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),RT_RCDATA);auto bytes=static_cast<const uint8_t*>(LockResource(LoadResource(GetModuleHandleW(nullptr),resource)));size_t size=SizeofResource(GetModuleHandleW(nullptr),resource);
    Check(!Dictionary(nullptr,0).valid(),"missing dictionary safe");Check(!Dictionary(bytes,47).valid(),"truncated header rejected");
    auto read32=[&](size_t at){uint32_t v=0;std::memcpy(&v,bytes+at,4);return v;};
    auto text=[&](size_t field){return reinterpret_cast<const char*>(bytes+read32(44)+read32(field));};
    Check(d.formatVersion()==2,"format 2 embedded");
    std::unordered_map<std::string,std::vector<uint32_t>> exactRows;
    for(uint32_t i=0;i<d.count();++i)exactRows[text(48+i*40+12)].push_back(i);
    uint32_t exactReachable=0,exactMissing=0;size_t maxCandidates=0;
    for(const auto& group:exactRows){auto candidates=d.search(group.first);maxCandidates=std::max(maxCandidates,candidates.size());
        for(auto i:group.second){size_t at=48+i*40;std::wstring word=Wide(text(at));std::string ids=text(at+28);size_t sep=ids.find('\x1f');std::string reading=ids.substr(0,sep);
            bool found=std::any_of(candidates.begin(),candidates.end(),[&](const Candidate& c){return c.word==word&&c.consume==group.first.size()&&std::find(c.readingIds.begin(),c.readingIds.end(),reading)!=c.readingIds.end();});
            if(found)++exactReachable;else ++exactMissing;
        }
    }
    Check(exactReachable==d.count()&&exactMissing==0,"all exact word/reading paths reachable in native engine");
    Check(maxCandidates>90,"exact overflow available beyond hot list");
    auto bad=std::vector<uint8_t>(bytes,bytes+size);bad[8]=99;Check(!Dictionary(bad.data(),bad.size()).valid(),"future dictionary rejected");bad[8]=2;bad[44]=0xff;bad[45]=0xff;bad[46]=0xff;bad[47]=0x7f;Check(!Dictionary(bad.data(),bad.size()).valid(),"malformed offset rejected");
    bad.assign(bytes,bytes+size);uint32_t invalidRow=d.count();std::memcpy(bad.data()+read32(36),&invalidRow,4);Check(!Dictionary(bad.data(),bad.size()).valid(),"invalid row reference rejected");
    bad.assign(bytes,bytes+size);bool overflowMutated=false;
    for(uint32_t i=0;i<read32(16);++i){size_t at=read32(32)+i*12;if(read32(at+8)<=90)continue;
        uint32_t other=0;while(other<d.count()&&!std::strcmp(text(48+other*40+12),text(at)))++other;
        if(other<d.count()){std::memcpy(bad.data()+read32(36)+(read32(at+4)+90)*4,&other,4);overflowMutated=true;break;}}
    Check(overflowMutated&&!Dictionary(bad.data(),bad.size()).valid(),"non-exact overflow rejected");
    std::vector<double> timings;for(int i=0;i<5000;++i){auto begin=std::chrono::steady_clock::now();auto list=d.search(i%2?"xuexi":"shi");timings.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-begin).count());}std::sort(timings.begin(),timings.end());
    std::ostringstream json;json<<"{\n  \"kind\": \"native-core-tests-and-frozen-evaluation\",\n  \"passed\": "<<passed<<",\n  \"failed\": "<<failed<<",\n  \"fuzzQueries\": 10000,\n  \"dictionaryRows\": "<<d.count()<<",\n  \"exactReachable\": "<<exactReachable<<",\n  \"exactMissing\": "<<exactMissing<<",\n  \"maxCandidates\": "<<maxCandidates<<",\n  \"frozenCases\": "<<total<<",\n  \"top1\": "<<top1<<",\n  \"top5\": "<<top5<<",\n  \"queryP50Microseconds\": "<<timings[2500]<<",\n  \"queryP95Microseconds\": "<<timings[4750]<<",\n  \"queryP99Microseconds\": "<<timings[4950]<<",\n  \"hostCompatibilityVerified\": false,\n  \"top5MissQueries\": [";
    for(size_t i=0;i<misses.size();++i){if(i)json<<",";json<<"\""<<misses[i]<<"\"";}json<<"]\n}\n";
    if(argc>2){std::ofstream report(argv[2],std::ios::binary);report<<json.str();}
    std::cout<<"Core: "<<passed<<" passed, "<<failed<<" failed; frozen top5 "<<top5<<"/"<<total<<"; p95 "<<timings[4750]<<" us\n";
    return failed?1:0;
}
