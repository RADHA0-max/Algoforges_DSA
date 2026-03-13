#include "IntentEngine.h"
#include "EmbeddingEngine.h"
#include "SimilarityEngine.h"
#include "StringUtils.h"

#include <algorithm>
#include <iostream>

// ─────────────────────────────────────────
// Constructor
// ─────────────────────────────────────────

IntentEngine::IntentEngine(EmbeddingEngine& embedder)
    : embedder(embedder)
{
    database.initializeExamples(embedder);
}

// ─────────────────────────────────────────
// Keyword Helpers
// ─────────────────────────────────────────
// All helpers now accept a PRE-LOWERED string. The caller
// (detectMultipleIntents / detectIntents) lowercases once
// and passes the result, eliminating 10+ redundant toLower() calls.
// ─────────────────────────────────────────

static bool has(const std::string& s, const std::string& p)
{
    return s.find(p) != std::string::npos;
}

bool IntentEngine::containsBrute(const std::string& s)
{
    // FIX: Removed bare "naive" — problem statements commonly contain
    //      phrases like "a naive approach would be O(n^2)".
    //      Requires "naive" only as part of explicit request phrases.
    return has(s, "brute force")      ||
           has(s, "brute-force")      ||
           has(s, "naive approach")   ||
           has(s, "naive solution")   ||
           has(s, "naive method")     ||
           has(s, "naive code");
}

bool IntentEngine::containsOptimal(const std::string& s)
{
    // FIX: Removed bare "optimal", "efficient", "optimized", "optimised" —
    //      problem descriptions frequently use these words naturally
    //      ("find the most efficient route", "return the optimal value").
    //      Now requires explicit request phrasing.
    return has(s, "optimal approach")        ||
           has(s, "optimal code")            ||
           has(s, "optimal solution")        ||
           has(s, "optimized code")          ||
           has(s, "optimised code")          ||
           has(s, "optimized solution")      ||
           has(s, "optimised solution")      ||
           has(s, "optimized approach")      ||
           has(s, "optimised approach")      ||
           has(s, "efficient solution")      ||
           has(s, "efficient code")          ||
           has(s, "efficient approach")      ||
           has(s, "best solution")           ||
           has(s, "best approach");
}

bool IntentEngine::containsCode(const std::string& s)
{
    // FIX: Expanded block list to cover more analysis/review phrases
    //      that happen to contain "code" as a substring.
    if (has(s, "explain this code")       ||
        has(s, "review my code")          ||
        has(s, "what does this code")     ||
        has(s, "fix my code")             ||
        has(s, "debug my code")           ||
        has(s, "analyze this code")       ||
        has(s, "analyse this code")       ||
        has(s, "complexity of this code") ||
        has(s, "test this code")          ||
        has(s, "edge cases of this code") ||
        has(s, "check this code"))
        return false;

    return has(s, "write code")             ||
           has(s, "write the code")         ||
           has(s, "generate code")          ||
           has(s, "give me code")           ||
           has(s, "give me the code")       ||
           has(s, "show me the code")       ||
           has(s, "show me code")           ||
           has(s, "implement the solution") ||
           has(s, "implement this problem") ||
           has(s, "implement this algorithm");
}

bool IntentEngine::containsApproach(const std::string& s)
{
    // FIX: Removed bare "approach" and "intuition" — LeetCode problem
    //      statements frequently contain "approach" naturally, and
    //      "intuition" can appear in educational problem descriptions.
    //      Now requires explicit request phrasing.
    return has(s, "give me the approach")    ||
           has(s, "give me approach")        ||
           has(s, "give me an approach")     ||
           has(s, "what approach")           ||
           has(s, "show me the approach")    ||
           has(s, "how to approach")         ||
           has(s, "how to solve this")       ||
           has(s, "how to solve it")         ||
           has(s, "what is the intuition")   ||
           has(s, "give me both approaches") ||
           has(s, "strategy for")            ||
           has(s, "how should i solve");
}

bool IntentEngine::containsExplain(const std::string& s)
{
    // FIX: Removed bare "explain" — "explain the time complexity" fired
    //      BOTH containsExplain AND containsTime, producing the combined
    //      intent {Explain, TimeComplexity} when the user only wanted
    //      complexity. Requires "explain" to be attached to problem-specific
    //      language.
    return has(s, "explain this problem")           ||
           has(s, "explain the problem")            ||
           has(s, "explain me this")                ||
           has(s, "what is this problem")            ||
           has(s, "break down this problem")        ||
           has(s, "what is the problem asking")     ||
           has(s, "walk me through this problem")   ||
           has(s, "describe this problem")          ||
           has(s, "help me understand this problem")||
           has(s, "what does this problem mean")    ||
           has(s, "i dont understand this problem");
}

bool IntentEngine::containsTime(const std::string& s)
{
    return has(s, "time complexity")    ||
           has(s, "runtime complexity") ||
           has(s, "big o time");
}

bool IntentEngine::containsSpace(const std::string& s)
{
    return has(s, "space complexity")  ||
           has(s, "memory complexity") ||
           has(s, "memory usage")      ||
           has(s, "big o space");
}

bool IntentEngine::containsEdgeCase(const std::string& s)
{
    return has(s, "edge case")    ||
           has(s, "corner case")  ||
           has(s, "boundary case");
}

bool IntentEngine::containsTestCase(const std::string& s)
{
    // FIX: Removed "sample input" and "example input" — these strings
    //      appear verbatim in almost every LeetCode problem description.
    return has(s, "test case")         ||
           has(s, "test cases")        ||
           has(s, "give me test")      ||
           has(s, "generate test");
}

bool IntentEngine::containsHint(const std::string& s)
{
    // FIX: Removed bare "hint" — LeetCode problems often have "Hint:"
    //      sections at the bottom. Now requires explicit request phrasing.
    return has(s, "give me a hint")                ||
           has(s, "give me hint")                  ||
           has(s, "just a hint")                   ||
           has(s, "hint only")                     ||
           has(s, "hint me")                       ||
           has(s, "hint please")                   ||
           has(s, "give me a clue")                ||
           has(s, "just a clue")                   ||
           has(s, "nudge me")                      ||
           has(s, "give me a nudge")               ||
           has(s, "point me in the right direction");
}

// ─────────────────────────────────────────
// Keyword Refinement
// ─────────────────────────────────────────

IntentType IntentEngine::refineWithKeywords(IntentType detected,
                                            const std::string& lower)
{
    bool hasBrute   = containsBrute(lower);
    bool hasOptimal = containsOptimal(lower);
    bool hasTime    = containsTime(lower);
    bool hasSpace   = containsSpace(lower);

    // Solve (vague) → sharpen to brute or optimal code if signal is clear
    if (detected == IntentType::Solve)
    {
        if (hasBrute && !hasOptimal) return IntentType::BruteForceCode;
        if (hasOptimal && !hasBrute) return IntentType::OptimalCode;
        return IntentType::Solve;
    }

    // ApproachDiscussion → sharpen to specific approach type
    if (detected == IntentType::ApproachDiscussion)
    {
        if (hasBrute && !hasOptimal) return IntentType::BruteForceApproach;
        if (hasOptimal && !hasBrute) return IntentType::OptimalApproach;
        return IntentType::ApproachDiscussion;
    }

    // ComplexityAnalysis → sharpen to time or space only
    if (detected == IntentType::ComplexityAnalysis)
    {
        if (hasTime && !hasSpace) return IntentType::TimeComplexity;
        if (hasSpace && !hasTime) return IntentType::SpaceComplexity;
        return IntentType::ComplexityAnalysis;
    }

    // Cross-correction: semantic said BruteForce but keywords say Optimal
    if (detected == IntentType::BruteForceApproach && hasOptimal && !hasBrute)
        return IntentType::OptimalApproach;

    if (detected == IntentType::BruteForceCode && hasOptimal && !hasBrute)
        return IntentType::OptimalCode;

    if (detected == IntentType::OptimalApproach && hasBrute && !hasOptimal)
        return IntentType::BruteForceApproach;

    if (detected == IntentType::OptimalCode && hasBrute && !hasOptimal)
        return IntentType::BruteForceCode;

    return detected;
}

// ─────────────────────────────────────────
// Multiple Intent Detection (keyword scan)
// ─────────────────────────────────────────

std::vector<IntentType> IntentEngine::detectMultipleIntents(const std::string& lower)
{
    std::vector<IntentType> intents;

    // FIX: Pre-compute brute/optimal signals so that Approach and Code
    //      intents are resolved to specific variants at scan time.
    //      Previously, multi-intent results were returned without
    //      refinement — "give me brute force code and edge cases"
    //      returned [Solve, EdgeCaseCheck] instead of [BruteForceCode, EdgeCaseCheck].
    bool hasBrute   = containsBrute(lower);
    bool hasOptimal = containsOptimal(lower);

    if (containsExplain(lower))
        intents.push_back(IntentType::Explain);

    if (containsHint(lower))
        intents.push_back(IntentType::Hint);

    // FIX: Resolve approach to specific variant at scan time
    if (containsApproach(lower))
    {
        if (hasBrute && !hasOptimal)
            intents.push_back(IntentType::BruteForceApproach);
        else if (hasOptimal && !hasBrute)
            intents.push_back(IntentType::OptimalApproach);
        else
            intents.push_back(IntentType::ApproachDiscussion);
    }

    // FIX: Resolve code to specific variant at scan time
    if (containsCode(lower))
    {
        if (hasBrute && !hasOptimal)
            intents.push_back(IntentType::BruteForceCode);
        else if (hasOptimal && !hasBrute)
            intents.push_back(IntentType::OptimalCode);
        else
            intents.push_back(IntentType::Solve);
    }

    if (containsEdgeCase(lower))
        intents.push_back(IntentType::EdgeCaseCheck);

    if (containsTestCase(lower))
        intents.push_back(IntentType::TestCaseRequest);

    if (containsTime(lower) && containsSpace(lower))
        intents.push_back(IntentType::ComplexityAnalysis);
    else if (containsTime(lower))
        intents.push_back(IntentType::TimeComplexity);
    else if (containsSpace(lower))
        intents.push_back(IntentType::SpaceComplexity);

    // FIX: Deduplicate — overlapping keyword helpers can push the same
    //      intent twice after brute/optimal refinement. Without this,
    //      StageManager::applyIntent() could be called twice for the
    //      same intent, which may or may not be idempotent.
    std::sort(intents.begin(), intents.end());
    intents.erase(std::unique(intents.begin(), intents.end()), intents.end());

    return intents;
}

// ─────────────────────────────────────────
// Main Detection
// ─────────────────────────────────────────

std::vector<IntentType> IntentEngine::detectIntents(const std::string& input)
{
    // FIX: Guard against empty or whitespace-only input.
    //      Without this, ONNX runs on [CLS][SEP][PAD...] and could
    //      match a random intent with high confidence.
    std::string trimmed = input;
    trimmed.erase(0, trimmed.find_first_not_of(" \t\n\r"));
    if (!trimmed.empty())
        trimmed.erase(trimmed.find_last_not_of(" \t\n\r") + 1);

    if (trimmed.empty())
        return { IntentType::Unknown };

    // FIX: Lowercase ONCE and pass to all helpers — eliminates 10+
    //      redundant toLower() calls per query.
    std::string lower = StringUtils::toLower(trimmed);

    std::vector<IntentType> keywordIntents = detectMultipleIntents(lower);

    // Multiple keyword signals — return them all directly.
    if (keywordIntents.size() >= 2)
        return keywordIntents;

    // ── Semantic search ───────────────────────────────────────────
    // FIX: Skip ONNX entirely if embedder isn't ready — saves 160+
    //      cosine similarity calculations against a zero vector.
    if (!embedder.isReady() || !database.isReady())
    {
        if (keywordIntents.size() == 1)
            return { refineWithKeywords(keywordIntents[0], lower) };
        return { IntentType::Unknown };
    }

    std::vector<float> queryEmbedding = embedder.generateEmbedding(trimmed);

    // FIX: If embedding generation returned empty (engine failure
    //      mid-session), fall back to keyword result.
    if (queryEmbedding.empty())
    {
        if (keywordIntents.size() == 1)
            return { refineWithKeywords(keywordIntents[0], lower) };
        return { IntentType::Unknown };
    }

    float      bestScore  = -1.0f;
    IntentType bestIntent = IntentType::Unknown;

    for (const auto& example : database.getExamples())
    {
        float score = SimilarityEngine::cosineSimilarity(
            queryEmbedding, example.embedding);

        if (score > bestScore)
        {
            bestScore  = score;
            bestIntent = example.intent;
        }
    }

    const float MIN_CONFIDENCE = 0.45f;

    if (bestScore < MIN_CONFIDENCE)
    {
        // Semantic search not confident enough.
        if (keywordIntents.size() == 1)
            return { refineWithKeywords(keywordIntents[0], lower) };

        return { IntentType::Unknown };
    }

    // Semantic search is confident — refine with keywords.
    IntentType refinedSemantic = refineWithKeywords(bestIntent, lower);

    if (keywordIntents.size() == 1)
    {
        IntentType refinedKeyword = refineWithKeywords(keywordIntents[0], lower);

        if (refinedKeyword == refinedSemantic)
            return { refinedSemantic };

        // FIX: Log disagreement for production debugging — silent
        //      mismatches are nearly impossible to diagnose.
        std::cerr << "[IntentEngine] CONFLICT: keyword="
                  << intentToString(refinedKeyword)
                  << " semantic=" << intentToString(refinedSemantic)
                  << " (score=" << bestScore << ") — using semantic.\n";
        return { refinedSemantic };
    }

    // No keyword match at all — rely entirely on semantic result
    return { refinedSemantic };
}

// ─────────────────────────────────────────
// Intent To String
// ─────────────────────────────────────────

std::string IntentEngine::intentToString(IntentType intent)
{
    switch (intent)
    {
        case IntentType::Solve:              return "Solve";
        case IntentType::ApproachDiscussion: return "ApproachDiscussion";
        case IntentType::BruteForceApproach: return "BruteForceApproach";
        case IntentType::BruteForceCode:     return "BruteForceCode";
        case IntentType::OptimalApproach:    return "OptimalApproach";
        case IntentType::OptimalCode:        return "OptimalCode";
        case IntentType::Explain:            return "Explain";
        case IntentType::Hint:               return "Hint";
        case IntentType::ComplexityAnalysis: return "ComplexityAnalysis";
        case IntentType::TimeComplexity:     return "TimeComplexity";
        case IntentType::SpaceComplexity:    return "SpaceComplexity";
        case IntentType::EdgeCaseCheck:      return "EdgeCaseCheck";
        case IntentType::TestCaseRequest:    return "TestCaseRequest";
        case IntentType::Unknown:            return "Unknown";
        default:                             return "Unknown";
    }
}