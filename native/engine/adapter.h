#pragma once
#include "../common.h"

namespace idm {
struct Candidate {
    std::wstring word,gloss;
    std::string pinyin,full;
    // ASCII raw-input positions; this is never a UTF-16 text length.
    size_t consume=0;
    bool complete=false;
    std::string lexemeId;
    std::vector<std::string> readingIds,sourceIds,toneReadings;
};
struct Sense {std::wstring text,hint;};

// Returned candidates own their data. Querying must not commit to a host or
// persist learning. Stateful backends require one instance per input session;
// their process-wide runtime must provide its own documented serialization.
// Segment/commit-outcome contracts for Rime remain an M0 validation item.
class CandidateEngine {
public:
    virtual ~CandidateEngine()=default;
    virtual std::vector<Candidate> search(const std::string& raw)const=0;
    virtual std::vector<Sense> senses(const Candidate& candidate)const=0;
};
}
