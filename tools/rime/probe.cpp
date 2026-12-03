#include <windows.h>
#include <rime_api.h>
#include <string>
#include <vector>
#include <fstream>
#include <iostream>
#include <sstream>
#include <cstring>

static std::string Utf8(const wchar_t* value){int n=WideCharToMultiByte(CP_UTF8,0,value,-1,nullptr,0,nullptr,nullptr);std::string s(n,'\0');WideCharToMultiByte(CP_UTF8,0,value,-1,s.data(),n,nullptr,nullptr);s.pop_back();return s;}
static std::string Quote(const std::string& s){std::string out="\"";for(unsigned char c:s){if(c=='\\'||c=='\"'){out+='\\';out+=c;}else if(c<32){const char* h="0123456789abcdef";out+="\\u00";out+=h[c>>4];out+=h[c&15];}else out+=c;}return out+'\"';}
int wmain(int argc,wchar_t** argv){
    if(argc!=6){std::cerr<<"Usage: rime-probe deploy|query dll shared user report\n";return 2;}
    HMODULE dll=LoadLibraryExW(argv[2],nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if(!dll){std::cerr<<"DLL load failed "<<GetLastError()<<"\n";return 3;}
    auto getApi=reinterpret_cast<RimeApi* (*)()>(GetProcAddress(dll,"rime_get_api"));
    RimeApi* api=getApi?getApi():nullptr;
    if(!RIME_PROVIDED(api,get_input)||!RIME_PROVIDED(api,set_caret_pos)||!RIME_PROVIDED(api,get_version)){std::cerr<<"API unavailable\n";FreeLibrary(dll);return 4;}
    std::string shared=Utf8(argv[3]),user=Utf8(argv[4]),prebuilt=shared+"/build",staging=user+"/build";
    const char* modules[]={"core","dict","gears",nullptr};const char* deployModules[]={"core","dict","levers",nullptr};
    RIME_STRUCT(RimeTraits,traits);traits.shared_data_dir=shared.c_str();traits.user_data_dir=user.c_str();
    traits.app_name="rime.idm-m0";traits.distribution_name="IDM M0 isolated probe";traits.distribution_code_name="idm-m0";
    traits.distribution_version="0.1.2-alpha";traits.log_dir="";traits.min_log_level=2;
    traits.prebuilt_data_dir=prebuilt.c_str();traits.staging_dir=staging.c_str();traits.modules=!wcscmp(argv[1],L"deploy")?deployModules:modules;
    api->setup(&traits);
    const std::string version=api->get_version();
    if(!wcscmp(argv[1],L"deploy")){
        api->deployer_initialize(&traits);bool ok=api->deploy_config_file("default.yaml","config_version")!=0;
        ok=api->deploy_schema((shared+"/idm_m0.schema.yaml").c_str())&&ok;
        api->finalize();std::ofstream report(argv[5],std::ios::binary);report<<"{\"kind\":\"rime-m0-deploy\",\"version\":"<<Quote(version)<<",\"success\":"<<(ok?"true":"false")<<"}\n";
        FreeLibrary(dll);return ok?0:5;
    }
    if(wcscmp(argv[1],L"query")){FreeLibrary(dll);return 2;}
    api->initialize(&traits);RimeSessionId a=api->create_session(),b=api->create_session();int passed=0,failed=0;
    auto check=[&](bool ok){if(ok)++passed;else ++failed;};
    check(a&&b&&a!=b);check(api->select_schema(a,"idm_m0")&&api->select_schema(b,"idm_m0"));
    api->set_option(a,"ascii_mode",False);api->set_option(b,"ascii_mode",False);
    auto type=[&](RimeSessionId session,const std::string& text){for(char c:text)api->process_key(session,c,0);};
    auto raw=[&](RimeSessionId session){const char* value=api->get_input(session);return std::string(value?value:"");};
    type(a,"nihao");type(b,"xuexi");check(raw(a)=="nihao"&&raw(b)=="xuexi");
    api->set_caret_pos(a,2);api->process_key(a,'x',0);check(raw(a)=="nixhao"&&raw(b)=="xuexi");
    struct Query{const char* input;const char* expected;};
    const Query queries[]={{"wojintianxiangquchaoshi","我今天想去超市"},{"mingtianzaoshangjiudiankaihui","明天早上九点开会"},{"xi'an","西安"}};
    std::ostringstream details;bool first=true;
    for(const auto& q:queries){
        api->clear_composition(a);type(a,q.input);RIME_STRUCT(RimeContext,context);bool got=api->get_context(a,&context)!=0;
        std::vector<std::string> candidates;int selStart=0,selEnd=0;
        if(got){selStart=context.composition.sel_start;selEnd=context.composition.sel_end;
            for(int i=0;i<context.menu.num_candidates;++i)candidates.emplace_back(context.menu.candidates[i].text?context.menu.candidates[i].text:"");
            api->free_context(&context);}
        check(!candidates.empty());check(!candidates.empty()&&candidates[0]==q.expected);
        bool selected=api->select_candidate(a,0)!=0;RIME_STRUCT(RimeCommit,commit);bool committed=api->get_commit(a,&commit)!=0;
        std::string text=committed&&commit.text?commit.text:"";if(committed)api->free_commit(&commit);
        const std::string remainder=raw(a);check(selected&&committed&&text==q.expected&&remainder.empty());
        if(!first)details<<",";first=false;
        details<<"{\"input\":"<<Quote(q.input)<<",\"expected\":"<<Quote(q.expected)<<",\"top5\":[";
        for(size_t i=0;i<candidates.size();++i){if(i)details<<",";details<<Quote(candidates[i]);}
        details<<"],\"compositionSelectionStart\":"<<selStart<<",\"compositionSelectionEnd\":"<<selEnd
            <<",\"commitText\":"<<Quote(text)<<",\"remainingRawInput\":"<<Quote(remainder)<<"}";
    }
    check(raw(b)=="xuexi");api->destroy_session(a);api->destroy_session(b);api->finalize();FreeLibrary(dll);
    std::ofstream report(argv[5],std::ios::binary);report<<"{\n\"kind\":\"rime-m0-isolated-runtime-probe\",\n\"version\":"<<Quote(version)
        <<",\n\"passed\":"<<passed<<",\n\"failed\":"<<failed<<",\n\"fixtureOnly\":true,\n\"hostCompatibilityVerified\":false,\n\"candidateConsumptionMappingVerified\":false,\n\"results\":["<<details.str()<<"]\n}\n";
    std::cout<<"Rime "<<version<<": "<<passed<<" passed, "<<failed<<" failed\n";return failed?1:0;
}
