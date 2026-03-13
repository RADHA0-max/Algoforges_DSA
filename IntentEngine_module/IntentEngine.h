#pragma once
#include <string>
#include <vector>
#include "IntentType.h"
#include "IntentDatabase.h"

class IntentEngine
{
private:
    IntentDatabase   database;
    EmbeddingEngine& embedder;

    // ── Keyword helpers (accept pre-lowered string) ───────────────
    bool containsBrute   (const std::string& lower);
    bool containsOptimal (const std::string& lower);
    bool containsCode    (const std::string& lower);
    bool containsApproach(const std::string& lower);
    bool containsExplain (const std::string& lower);
    bool containsTime    (const std::string& lower);
    bool containsSpace   (const std::string& lower);
    bool containsEdgeCase(const std::string& lower);
    bool containsTestCase(const std::string& lower);
    bool containsHint    (const std::string& lower);

    // ── Intent resolution ─────────────────────────────────────────
    IntentType refineWithKeywords(IntentType detected,
                                  const std::string& lower);

    std::vector<IntentType> detectMultipleIntents(const std::string& lower);

public:
    explicit IntentEngine(EmbeddingEngine& embedder);

    std::vector<IntentType> detectIntents(const std::string& input);

    std::string intentToString(IntentType intent);
};