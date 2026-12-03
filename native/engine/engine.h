#pragma once
#include "adapter.h"
#include <string_view>

namespace idm {
class Dictionary final:public CandidateEngine {
    const uint8_t* bytes_=nullptr;size_t size_=0;
    uint32_t rows_=0,keys_=0,refs_=0,senses_=0,rowAt_=0,keyAt_=0,refAt_=0,senseAt_=0,poolAt_=0;
    uint32_t version_=0,rowSize_=24;
    uint32_t u32(size_t at) const;
    bool goodString(uint32_t at) const;
    const char* stringAt(uint32_t at) const;
    std::vector<Candidate> lookup(const std::string& q,const std::string& raw,bool exactOnly) const;
public:
    Dictionary(const void* bytes,size_t size);
    bool valid()const{return bytes_!=nullptr;}
    uint32_t count()const{return rows_;}
    uint32_t formatVersion()const{return version_;}
    std::vector<Candidate> search(const std::string& raw)const override;
    std::vector<Sense> senses(const Candidate& c)const override;
};
std::string Normalize(std::string raw);
const Dictionary& EmbeddedDictionary(HMODULE module);

enum class Key {Letter,Space,Digit,Symbol,Enter,Escape,Back,Delete,Left,Right,Home,End,Up,Down,PageUp,PageDown,Tab,Shortcut};
struct Input {Key key;wchar_t ch=0;bool shift=false;};
struct State {
    std::string preedit;size_t caret=0,selected=0;
    bool english=false;std::vector<Candidate> candidates;std::vector<Sense> englishSenses;
    std::wstring notice;
    void refresh(const CandidateEngine& d);
    size_t count()const{return english?englishSenses.size():candidates.size();}
};
struct Transition {State next;std::wstring commit;bool consumed=false;bool changed=false;};
Transition Handle(const CandidateEngine& d,const State& state,const Input& key);
}
