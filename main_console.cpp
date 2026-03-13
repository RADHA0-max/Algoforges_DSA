// ═══════════════════════════════════════════════════════════════════════════
// AlgoForges — Production main.cpp (Final)
// ═══════════════════════════════════════════════════════════════════════════

#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <cstdlib>
#include <curl/curl.h>

#include "Importer_module/json.hpp"
using json = nlohmann::json;

#include "Database_module/DBConnection.h"
#include "Importer_module/LeetCodeImporter.h"

#include "IntentEngine_module/EmbeddingEngine.h"
#include "IntentEngine_module/IntentEngine.h"
#include "IntentEngine_module/IntentType.h"

#include "Knowledge_Retriever_module/KnowledgeRetriever.h"
#include "Knowledge_Retriever_module/ProblemData.h"

#include "Reasoning_Engine_module/ReasoningEngine.h"
#include "Reasoning_Engine_module/PromptContext.h"

#include "State_Manager_module/StageManager.h"
#include "State_Manager_module/StageDecision.h"
#include "State_Manager_module/SessionContext.h"

#include "UserProfile_module/UserProfileEngine.h"
#include "UserProfile_module/UserProfile.h"

#include "LLMGenerator_module/LLMGenerator.h"

using namespace std;

// ═══════════════════════════════════════════════════════════════════════════
// PANEL STRUCTURES
// ═══════════════════════════════════════════════════════════════════════════

struct BruteForcePanel {
    string approach;
    string code;
    string timeComplexity;
    string spaceComplexity;
};

struct OptimizedPanel {
    string approach;
    string code;
    string timeComplexity;
    string spaceComplexity;
};

struct ComplexityPanel {
    string timeComplexity;
    string timeExplanation;
    string spaceComplexity;
    string spaceExplanation;
    string paradigm;
    string recursion;
    string stable;
    string inPlace;
};

struct RadarPanel {
    int time     = 0;
    int space    = 0;
    int clarity  = 0;
    int optimal  = 0;
    int edges    = 0;
    int scale    = 0;
};

struct EdgeCasesPanel {
    struct Entry {
        string caseDesc;
        string example;
        string reason;
    };
    vector<Entry> cases;
};

struct TestCasesPanel {
    struct Entry {
        string input;
        string expectedOutput;
        string description;
        string type;
    };
    vector<Entry> cases;
};

struct SimilarityPanel {
    struct Entry {
        int    probId = 0;
        string title;
        string difficulty;
        int    percent = 0;
    };
    vector<Entry> problems;
};

struct UniquenessPanel {
    int score = 0;
};

struct HintPanel {
    string bruteDataStructures;
    string bruteTimeHint;
    string bruteNudge;
    string optimalDataStructures;
    string optimalTimeHint;
    string optimalNudge;
};

struct ExplainPanel {
    string problemExplanation;
    string bruteApproach;
    string bruteTime;
    string bruteSpace;
    string optimalApproach;
    string optimalTime;
    string optimalSpace;
    string whyBruteLags;
};

// ═══════════════════════════════════════════════════════════════════════════
// RESET ALL PANELS
// ═══════════════════════════════════════════════════════════════════════════

void resetAllPanels(
    BruteForcePanel& brute,
    OptimizedPanel& optimal,
    ComplexityPanel& complexity,
    RadarPanel& radar,
    EdgeCasesPanel& edges,
    TestCasesPanel& tests,
    SimilarityPanel& similarity,
    UniquenessPanel& uniqueness,
    HintPanel& hint,
    ExplainPanel& explain)
{
    brute      = {};
    optimal    = {};
    complexity = {};
    radar      = {};
    edges.cases.clear();
    tests.cases.clear();
    similarity.problems.clear();
    uniqueness = {};
    hint       = {};
    explain    = {};
}

// ═══════════════════════════════════════════════════════════════════════════
// SAFE JSON HELPERS
// ═══════════════════════════════════════════════════════════════════════════

string jsonStr(const json& j, const string& key, const string& def = "")
{
    if (j.contains(key) && j[key].is_string())
        return j[key].get<string>();
    return def;
}

int jsonInt(const json& j, const string& key, int def = 0)
{
    if (j.contains(key) && j[key].is_number())
        return j[key].get<int>();
    return def;
}

json safeParse(const string& raw)
{
    string cleaned = raw;

    {
        size_t start = cleaned.find("```");
        if (start != string::npos)
        {
            size_t contentStart = cleaned.find('\n', start);
            if (contentStart != string::npos)
                contentStart++;
            else
                contentStart = start + 3;

            size_t end = cleaned.rfind("```");
            if (end != string::npos && end > start)
                cleaned = cleaned.substr(contentStart, end - contentStart);
            else
                cleaned = cleaned.substr(contentStart);
        }
    }

    while (!cleaned.empty() && (cleaned.front() == ' ' || cleaned.front() == '\n' || cleaned.front() == '\r'))
        cleaned.erase(cleaned.begin());
    while (!cleaned.empty() && (cleaned.back() == ' ' || cleaned.back() == '\n' || cleaned.back() == '\r'))
        cleaned.pop_back();

    try
    {
        return json::parse(cleaned);
    }
    catch (const json::parse_error& e)
    {
        size_t first = cleaned.find('{');
        size_t last  = cleaned.rfind('}');
        if (first != string::npos && last != string::npos && last > first)
        {
            try
            {
                return json::parse(cleaned.substr(first, last - first + 1));
            }
            catch (const json::parse_error& e2)
            {
                cerr << "[Parser] JSON fallback also failed: " << e2.what() << "\n";
            }
        }
        else
        {
            cerr << "[Parser] JSON parse failed: " << e.what() << "\n";
        }
        return json();
    }
}

// ═══════════════════════════════════════════════════════════════════════════
// JSON RESPONSE PARSERS
// ═══════════════════════════════════════════════════════════════════════════

void parseExplainJson(const string& raw, ExplainPanel& panel)
{
    json j = safeParse(raw);
    if (j.empty()) return;
    panel.problemExplanation = jsonStr(j, "problemExplanation");
    panel.bruteApproach      = jsonStr(j, "bruteApproach");
    panel.bruteTime          = jsonStr(j, "bruteTime");
    panel.bruteSpace         = jsonStr(j, "bruteSpace");
    panel.optimalApproach    = jsonStr(j, "optimalApproach");
    panel.optimalTime        = jsonStr(j, "optimalTime");
    panel.optimalSpace       = jsonStr(j, "optimalSpace");
    panel.whyBruteLags       = jsonStr(j, "whyBruteLags");
}

void parseHintJson(const string& raw, HintPanel& panel)
{
    json j = safeParse(raw);
    if (j.empty()) return;
    if (j.contains("bruteHint") && j["bruteHint"].is_object())
    {
        auto& bh = j["bruteHint"];
        panel.bruteDataStructures = jsonStr(bh, "dataStructures");
        panel.bruteTimeHint       = jsonStr(bh, "timeComplexityHint");
        panel.bruteNudge          = jsonStr(bh, "nudge");
    }
    if (j.contains("optimalHint") && j["optimalHint"].is_object())
    {
        auto& oh = j["optimalHint"];
        panel.optimalDataStructures = jsonStr(oh, "dataStructures");
        panel.optimalTimeHint       = jsonStr(oh, "timeComplexityHint");
        panel.optimalNudge          = jsonStr(oh, "nudge");
    }
}

void parseBothApproachesJson(const string& raw, BruteForcePanel& brute, OptimizedPanel& optimal)
{
    json j = safeParse(raw);
    if (j.empty()) return;
    brute.approach        = jsonStr(j, "bruteApproach");
    brute.timeComplexity  = jsonStr(j, "bruteTime");
    brute.spaceComplexity = jsonStr(j, "bruteSpace");
    optimal.approach        = jsonStr(j, "optimalApproach");
    optimal.timeComplexity  = jsonStr(j, "optimalTime");
    optimal.spaceComplexity = jsonStr(j, "optimalSpace");
}

void parseBruteApproachJson(const string& raw, BruteForcePanel& brute)
{
    json j = safeParse(raw);
    if (j.empty()) return;
    brute.approach        = jsonStr(j, "bruteApproach");
    brute.timeComplexity  = jsonStr(j, "bruteTime");
    brute.spaceComplexity = jsonStr(j, "bruteSpace");
}

void parseOptimalApproachJson(const string& raw, OptimizedPanel& optimal)
{
    json j = safeParse(raw);
    if (j.empty()) return;
    optimal.approach        = jsonStr(j, "optimalApproach");
    optimal.timeComplexity  = jsonStr(j, "optimalTime");
    optimal.spaceComplexity = jsonStr(j, "optimalSpace");
}

void parseSolveJson(const string& raw, OptimizedPanel& optimal, ComplexityPanel& complexity, RadarPanel& radar, EdgeCasesPanel& edges, UniquenessPanel& uniqueness)
{
    json j = safeParse(raw);
    if (j.empty()) return;
    optimal.code            = jsonStr(j, "code");
    optimal.approach        = jsonStr(j, "approach");
    optimal.timeComplexity  = jsonStr(j, "time");
    optimal.spaceComplexity = jsonStr(j, "space");
    complexity.paradigm  = jsonStr(j, "paradigm");
    complexity.recursion = jsonStr(j, "recursion");
    complexity.stable    = jsonStr(j, "stable");
    complexity.inPlace   = jsonStr(j, "inPlace");
    uniqueness.score = jsonInt(j, "uniqueness");
    if (j.contains("radar") && j["radar"].is_object())
    {
        auto& r = j["radar"];
        radar.time = jsonInt(r, "time"); radar.space = jsonInt(r, "space");
        radar.clarity = jsonInt(r, "clarity"); radar.optimal = jsonInt(r, "optimal");
        radar.edges = jsonInt(r, "edges"); radar.scale = jsonInt(r, "scale");
    }
    if (j.contains("edgeCases") && j["edgeCases"].is_array())
    {
        for (auto& ec : j["edgeCases"])
        {
            EdgeCasesPanel::Entry entry;
            entry.caseDesc = jsonStr(ec, "case");
            entry.example  = jsonStr(ec, "example");
            entry.reason   = jsonStr(ec, "reason");
            edges.cases.push_back(entry);
        }
    }
}

void parseBruteCodeJson(const string& raw, BruteForcePanel& brute, ComplexityPanel& complexity, RadarPanel& radar, UniquenessPanel& uniqueness, EdgeCasesPanel& edges)
{
    json j = safeParse(raw);
    if (j.empty()) return;
    brute.code            = jsonStr(j, "code");
    brute.approach        = jsonStr(j, "approach");
    brute.timeComplexity  = jsonStr(j, "time");
    brute.spaceComplexity = jsonStr(j, "space");
    complexity.paradigm  = jsonStr(j, "paradigm");
    complexity.recursion = jsonStr(j, "recursion");
    complexity.stable    = jsonStr(j, "stable");
    complexity.inPlace   = jsonStr(j, "inPlace");
    uniqueness.score = jsonInt(j, "uniqueness");
    if (j.contains("radar") && j["radar"].is_object())
    {
        auto& r = j["radar"];
        radar.time = jsonInt(r, "time"); radar.space = jsonInt(r, "space");
        radar.clarity = jsonInt(r, "clarity"); radar.optimal = jsonInt(r, "optimal");
        radar.edges = jsonInt(r, "edges"); radar.scale = jsonInt(r, "scale");
    }
    if (j.contains("edgeCases") && j["edgeCases"].is_array())
    {
        for (auto& ec : j["edgeCases"])
        {
            EdgeCasesPanel::Entry entry;
            entry.caseDesc = jsonStr(ec, "case");
            entry.example  = jsonStr(ec, "example");
            entry.reason   = jsonStr(ec, "reason");
            edges.cases.push_back(entry);
        }
    }
}

void parseOptimalCodeJson(const string& raw, OptimizedPanel& optimal, ComplexityPanel& complexity, RadarPanel& radar, UniquenessPanel& uniqueness, EdgeCasesPanel& edges)
{
    json j = safeParse(raw);
    if (j.empty()) return;
    optimal.code            = jsonStr(j, "code");
    optimal.approach        = jsonStr(j, "approach");
    optimal.timeComplexity  = jsonStr(j, "time");
    optimal.spaceComplexity = jsonStr(j, "space");
    complexity.paradigm  = jsonStr(j, "paradigm");
    complexity.recursion = jsonStr(j, "recursion");
    complexity.stable    = jsonStr(j, "stable");
    complexity.inPlace   = jsonStr(j, "inPlace");
    uniqueness.score = jsonInt(j, "uniqueness");
    if (j.contains("radar") && j["radar"].is_object())
    {
        auto& r = j["radar"];
        radar.time = jsonInt(r, "time"); radar.space = jsonInt(r, "space");
        radar.clarity = jsonInt(r, "clarity"); radar.optimal = jsonInt(r, "optimal");
        radar.edges = jsonInt(r, "edges"); radar.scale = jsonInt(r, "scale");
    }
    if (j.contains("edgeCases") && j["edgeCases"].is_array())
    {
        for (auto& ec : j["edgeCases"])
        {
            EdgeCasesPanel::Entry entry;
            entry.caseDesc = jsonStr(ec, "case");
            entry.example  = jsonStr(ec, "example");
            entry.reason   = jsonStr(ec, "reason");
            edges.cases.push_back(entry);
        }
    }
}

void parseComplexityJson(const string& raw, ComplexityPanel& panel)
{
    json j = safeParse(raw);
    if (j.empty()) return;
    panel.timeComplexity   = jsonStr(j, "timeComplexity");
    panel.timeExplanation  = jsonStr(j, "timeExplanation");
    panel.spaceComplexity  = jsonStr(j, "spaceComplexity");
    panel.spaceExplanation = jsonStr(j, "spaceExplanation");
    panel.paradigm  = jsonStr(j, "paradigm");
    panel.recursion = jsonStr(j, "recursion");
    panel.stable    = jsonStr(j, "stable");
    panel.inPlace   = jsonStr(j, "inPlace");
}

void parseTimeComplexityJson(const string& raw, ComplexityPanel& panel)
{
    json j = safeParse(raw);
    if (j.empty()) return;
    panel.timeComplexity  = jsonStr(j, "timeComplexity");
    panel.timeExplanation = jsonStr(j, "timeExplanation");
}

void parseSpaceComplexityJson(const string& raw, ComplexityPanel& panel)
{
    json j = safeParse(raw);
    if (j.empty()) return;
    panel.spaceComplexity  = jsonStr(j, "spaceComplexity");
    panel.spaceExplanation = jsonStr(j, "spaceExplanation");
}

void parseEdgeCasesJson(const string& raw, EdgeCasesPanel& panel)
{
    json j = safeParse(raw);
    if (j.empty()) return;
    if (j.contains("edgeCases") && j["edgeCases"].is_array())
    {
        for (auto& ec : j["edgeCases"])
        {
            EdgeCasesPanel::Entry entry;
            entry.caseDesc = jsonStr(ec, "case");
            entry.example  = jsonStr(ec, "example");
            entry.reason   = jsonStr(ec, "reason");
            panel.cases.push_back(entry);
        }
    }
}

void parseTestCasesJson(const string& raw, TestCasesPanel& panel)
{
    json j = safeParse(raw);
    if (j.empty()) return;
    if (j.contains("testCases") && j["testCases"].is_array())
    {
        for (auto& tc : j["testCases"])
        {
            TestCasesPanel::Entry entry;
            entry.input          = jsonStr(tc, "input");
            entry.expectedOutput = jsonStr(tc, "output");
            entry.description    = jsonStr(tc, "explanation");
            entry.type           = jsonStr(tc, "type", "Normal");
            panel.cases.push_back(entry);
        }
    }
}

void parseSkillClassifyJson(const string& raw, string& difficulty, string& topic)
{
    json j = safeParse(raw);
    if (j.empty()) return;
    difficulty = jsonStr(j, "suggestedDifficulty");
    topic      = jsonStr(j, "suggestedTopic");
}

void parseSkillUpdateJson(const string& raw, int& scoreDelta, string& assessment)
{
    json j = safeParse(raw);
    if (j.empty()) return;
    scoreDelta = jsonInt(j, "scoreDelta");
    assessment = jsonStr(j, "assessment");
}

// ═══════════════════════════════════════════════════════════════════════════
// POPULATE SIMILARITY PANEL (MUST be before handleProblemPaste)
// ═══════════════════════════════════════════════════════════════════════════

void populateSimilarityPanel(SimilarityPanel& panel,
                              const vector<SimilarProblem>& similar)
{
    panel.problems.clear();
    for (const auto& sp : similar)
    {
        SimilarityPanel::Entry entry;
        entry.probId     = sp.probId;
        entry.title      = sp.title;
        entry.difficulty = sp.difficulty;
        entry.percent    = (int)(sp.similarityScore * 100.0f);
        panel.problems.push_back(entry);
    }
}

// ═══════════════════════════════════════════════════════════════════════════
// PROBLEM PASTE HELPER
// ═══════════════════════════════════════════════════════════════════════════

void handleProblemPaste(
    const string& input,
    BruteForcePanel& brute, OptimizedPanel& optimal,
    ComplexityPanel& complexity, RadarPanel& radar,
    EdgeCasesPanel& edges, TestCasesPanel& tests,
    SimilarityPanel& similarity, UniquenessPanel& uniqueness,
    HintPanel& hint, ExplainPanel& explain,
    vector<string>& cachedSimilarTitles,
    vector<SimilarProblem>& cachedSimilarResults,
    StageManager& stageManager,
    KnowledgeRetriever& kr,
    ReasoningEngine& reasoner,
    LLMGenerator& llm,
    UserProfileEngine& userEngine,
    const string& username,
    bool& problemPastedThisSession,
    const UserProfile*& profile)
{
    resetAllPanels(brute, optimal, complexity, radar,
                   edges, tests, similarity, uniqueness,
                   hint, explain);

    cachedSimilarTitles.clear();
    cachedSimilarResults.clear();
    stageManager.reset();

    ProblemData detected = kr.detectProblemFromQuery(input);

    int    detectedId    = detected.probId > 0 ? detected.probId : -1;
    string detectedTitle = detected.probId > 0 ? detected.title  : "Custom Problem";

    StageDecision pasteDecision = stageManager.onProblemPasted(
        detectedId, detectedTitle, input);

    if (detected.probId > 0)
    {
        cout << "[Detected] " << detected.title
             << " [" << detected.difficulty << "]\n";
    }
    else
    {
        cout << "[Custom Problem] " << detectedTitle << "\n";
        cout << "  Problem loaded: \"" << input << "\"\n";
    }

    // ── Similarity search ─────────────────────────
    cachedSimilarResults = kr.findSimilarProblems(input, 4);

    cachedSimilarTitles.clear();
    for (const auto& sp : cachedSimilarResults)
    {
        int pct = (int)(sp.similarityScore * 100.0f);
        cachedSimilarTitles.push_back(
            sp.title + " [" + sp.difficulty + "] ("
            + to_string(pct) + "%)");
    }

    stageManager.markSimilarityComputed();
    populateSimilarityPanel(similarity, cachedSimilarResults);

    if (!similarity.problems.empty())
    {
        cout << "[Similar Problems]\n";
        for (const auto& sp : similarity.problems)
            cout << "  #" << sp.probId << " " << sp.title
                 << " [" << sp.difficulty << "] ("
                 << sp.percent << "%)\n";
    }

    // ── Skill classification ──────────────────────
    if (pasteDecision.shouldClassifyProblem && llm.isReady())
    {
        PromptContext classifyCtx;
        classifyCtx.shouldClassifyProblem = true;
        classifyCtx.problemTitle     = detectedTitle;
        classifyCtx.problemStatement = input;
        classifyCtx.difficulty       = detected.difficulty;

        string classifyPrompt = reasoner.buildPrompt(classifyCtx);

        if (!classifyPrompt.empty())
        {
            LLMResult classifyResult = llm.generate(classifyPrompt);

            if (classifyResult.success)
            {
                string sugDiff, sugTopic;
                parseSkillClassifyJson(classifyResult.content,
                                        sugDiff, sugTopic);

                cout << "[Classification] " << sugDiff
                     << " / " << sugTopic << "\n";

                stageManager.confirmSkillMatrix(sugDiff, sugTopic);
            }
        }
    }

    // ── Start session ─────────────────────────────
    string sessionTopic = detected.probId > 0 ? detected.difficulty : "Custom";
    userEngine.startSession(username, sessionTopic, detectedId);
    problemPastedThisSession = true;

    profile = userEngine.getProfile(username);
}

// ═══════════════════════════════════════════════════════════════════════════
// BUILD PROMPT CONTEXT
// ═══════════════════════════════════════════════════════════════════════════

PromptContext buildPromptContext(
    const StageDecision& decision,
    const SessionContext& session,
    const UserProfile* profile,
    KnowledgeRetriever& kr,
    const vector<string>& similarTitles,
    const string& bruteCode,
    const string& optimalCode)
{
    PromptContext ctx;

    ctx.shouldGiveBothApproaches  = decision.shouldGiveBothApproaches;
    ctx.shouldGiveBruteApproach   = decision.shouldGiveBruteApproach;
    ctx.shouldGiveOptimalApproach = decision.shouldGiveOptimalApproach;
    ctx.shouldGiveBruteCode       = decision.shouldGiveBruteCode;
    ctx.shouldGiveOptimalCode     = decision.shouldGiveOptimalCode;
    ctx.shouldGiveSolve           = decision.shouldGiveSolve;
    ctx.shouldGiveExplanation     = decision.shouldGiveExplanation;
    ctx.shouldGiveHint            = decision.shouldGiveHint;
    ctx.shouldGiveComplexity      = decision.shouldGiveComplexity;
    ctx.shouldGiveTimeComplexity  = decision.shouldGiveTimeComplexity;
    ctx.shouldGiveSpaceComplexity = decision.shouldGiveSpaceComplexity;
    ctx.shouldGiveEdgeCases       = decision.shouldGiveEdgeCases;
    ctx.shouldGiveTestCases       = decision.shouldGiveTestCases;
    ctx.shouldGiveSimilar         = decision.shouldGiveSimilar;
    ctx.shouldClassifyProblem     = decision.shouldClassifyProblem;
    ctx.shouldUpdateSkillMatrix   = decision.shouldUpdateSkillMatrix;
    ctx.hintLevel                 = decision.hintLevel;

    ctx.problemId        = session.currentProblemId;
    ctx.problemTitle     = session.currentProblemTitle;
    ctx.problemStatement = session.currentProblemStatement;

    if (session.currentProblemId > 0)
    {
        ProblemData pd = kr.fetchProblemById(session.currentProblemId);
        ctx.difficulty         = pd.difficulty;
        ctx.examples           = pd.examples;
        ctx.constraints        = pd.constraints;
        ctx.problemDescription = pd.cleanContent;
    }

    if (profile)
    {
        ctx.skillLevel           = profile->skillLevel;
        ctx.weakAreas            = profile->weakAreas;
        switch (profile->skillLevel)
        {
            case SkillLevel::Master:       ctx.recommendedHintLimit = 2; break;
            case SkillLevel::Intermediate: ctx.recommendedHintLimit = 3; break;
            case SkillLevel::Beginner:     ctx.recommendedHintLimit = 5; break;
            default:                       ctx.recommendedHintLimit = 3; break;
        }
    }

    ctx.similarProblems     = similarTitles;
    ctx.bruteCode           = bruteCode;
    ctx.optimalCode         = optimalCode;
    ctx.suggestedDifficulty = session.suggestedDifficulty;
    ctx.suggestedTopic      = session.suggestedTopic;

    return ctx;
}

// ═══════════════════════════════════════════════════════════════════════════
// TEMPERATURE HELPER
// ═══════════════════════════════════════════════════════════════════════════

float getTemperature(const StageDecision& d)
{
    if (d.shouldGiveSolve || d.shouldGiveBruteCode || d.shouldGiveOptimalCode)
        return 0.0f;
    if (d.shouldGiveHint)
        return 0.4f;
    return 0.3f;
}

// ═══════════════════════════════════════════════════════════════════════════
// MAIN
// ═══════════════════════════════════════════════════════════════════════════

int main()
{
    cout << "═══════════════════════════════════════\n";
    cout << " AlgoForges Backend Engine\n";
    cout << "═══════════════════════════════════════\n\n";

    curl_global_init(CURL_GLOBAL_ALL);

    // ── Database ──────────────────────────────────────────────
    const char* connEnv = getenv("ALGOFORGES_DB_CONNSTR");
    if (!connEnv)
    {
        cerr << "[FATAL] ALGOFORGES_DB_CONNSTR not set.\n";
        curl_global_cleanup();
        return 1;
    }

    DBConnection db(connEnv);
    if (!db.connect())
    {
        cerr << "[FATAL] DB connection failed.\n";
        curl_global_cleanup();
        return 1;
    }

    // ── Importer ──────────────────────────────────────────────
    LeetCodeImporter importer;
    importer.runIfNeeded(db);

    // ── Engines ───────────────────────────────────────────────
    EmbeddingEngine embedder;
    IntentEngine intentEngine(embedder);
    KnowledgeRetriever kr(db, embedder);
    ReasoningEngine reasoner;
    StageManager stageManager;
    UserProfileEngine userEngine(db);

    const char* groqEnv = getenv("GROQ_API_KEY");
    string groqKey = groqEnv ? groqEnv : "";
    LLMGenerator llm(groqKey, false);

    cout << "[Setup] Loading problem cache...\n";
    kr.loadAllProblemsToCache();
    cout << "[Setup] Cache size: " << kr.getCacheSize() << "\n";

    // ── Login ─────────────────────────────────────────────────
    string username, password;

    cout << "Username: ";
    getline(cin, username);

    cout << "Password: ";
    getline(cin, password);

    if (userEngine.profileExists(username))
    {
        if (!userEngine.loginUser(username, password))
        {
            cerr << "Login failed.\n";
            db.disconnect();
            curl_global_cleanup();
            return 1;
        }
    }
    else
    {
        if (!userEngine.registerUser(username, password))
        {
            cerr << "Registration failed.\n";
            db.disconnect();
            curl_global_cleanup();
            return 1;
        }
    }

    const UserProfile* profile = userEngine.getProfile(username);

    // ── Panel Objects ─────────────────────────────────────────
    BruteForcePanel  brute;
    OptimizedPanel   optimal;
    ComplexityPanel  complexity;
    RadarPanel       radar;
    EdgeCasesPanel   edges;
    TestCasesPanel   tests;
    SimilarityPanel  similarity;
    UniquenessPanel  uniqueness;
    HintPanel        hint;
    ExplainPanel     explain;

    vector<string>         cachedSimilarTitles;
    vector<SimilarProblem> cachedSimilarResults;

    bool problemPastedThisSession = false;

    cout << "\nPaste a problem or type a query (exit to quit)\n";

    // ═════════════════════════════════════════════════════════
    // SESSION LOOP
    // ═════════════════════════════════════════════════════════

    while (true)
    {
        cout << "\n> ";

        string input;
        getline(cin, input);

        if (input == "exit" || input == "quit")
            break;

        if (input.empty())
            continue;

        // ── Detect intents ────────────────────────────────
        vector<IntentType> intents = intentEngine.detectIntents(input);

        bool hasIntent = !intents.empty() &&
            !(intents.size() == 1 && intents[0] == IntentType::Unknown);

        // ═══════════════════════════════════════════════════
        // PROBLEM PASTE DETECTION
        // ═══════════════════════════════════════════════════

        bool problemLoaded = stageManager.getSession().problemLoaded;

        bool looksLikeProblemPaste = false;

        if (!problemLoaded)
        {
            // No problem loaded — EVERYTHING is a problem paste
            if (!hasIntent)
                looksLikeProblemPaste = true;
            if (input.size() > 30)
                looksLikeProblemPaste = true;
        }
        else
        {
            // Problem IS loaded — only re-paste if no intent and long,
            // or if very long regardless of intent
            if (!hasIntent && input.size() > 30)
                looksLikeProblemPaste = true;
            if (input.size() > 200)
                looksLikeProblemPaste = true;
        }

        if (looksLikeProblemPaste)
        {
            handleProblemPaste(
                input, brute, optimal, complexity, radar,
                edges, tests, similarity, uniqueness, hint, explain,
                cachedSimilarTitles, cachedSimilarResults,
                stageManager, kr, reasoner, llm,
                userEngine, username,
                problemPastedThisSession, profile);
            continue;
        }

        // ── No intent — treat as new problem paste ────────
        if (!hasIntent)
        {
            handleProblemPaste(
                input, brute, optimal, complexity, radar,
                edges, tests, similarity, uniqueness, hint, explain,
                cachedSimilarTitles, cachedSimilarResults,
                stageManager, kr, reasoner, llm,
                userEngine, username,
                problemPastedThisSession, profile);
            continue;
        }

        // ═══════════════════════════════════════════════════
        // QUERY HANDLING (intent detected, problem loaded)
        // ═══════════════════════════════════════════════════

        StageDecision decision = stageManager.processIntents(intents);

        if (!decision.shouldCallLLM && decision.shouldAskUser)
        {
            if (decision.actionMessage == "NoProblemLoaded")
                cout << "Please paste a problem first.\n";
            else
                cout << decision.actionMessage << "\n";
            continue;
        }

        if (!decision.shouldCallLLM)
            continue;

        // ── Build prompt context ──────────────────────────
        const SessionContext& session = stageManager.getSession();

        PromptContext ctx = buildPromptContext(
            decision, session, profile, kr,
            cachedSimilarTitles,
            brute.code, optimal.code);

        string prompt = reasoner.buildPrompt(ctx);

        if (prompt.empty())
        {
            cerr << "[Error] ReasoningEngine returned empty prompt.\n";
            continue;
        }

        // ── Call LLM ──────────────────────────────────────
        float temp = getTemperature(decision);
        LLMResult result = llm.generate(prompt, temp);

        if (!result.success)
        {
            cerr << "[LLM Error] " << result.errorMsg << "\n";
            continue;
        }

        string rawResponse = result.content;

        // ── Record question ───────────────────────────────
        userEngine.recordQuestionAsked(
            username,
            session.currentProblemTitle,
            decision.actionMessage);

        if (decision.shouldGiveHint)
            userEngine.recordHintUsed(username);

        // ═══════════════════════════════════════════════════
        // PARSE & PRINT RESPONSE BASED ON MODE
        // ═══════════════════════════════════════════════════

        const string& mode = decision.actionMessage;

        if (mode == "Explain")
        {
            parseExplainJson(rawResponse, explain);
            cout << "\n[Explanation]\n" << explain.problemExplanation << "\n";

            if (!explain.bruteApproach.empty())
            {
                cout << "\n[Brute Approach] " << explain.bruteApproach << "\n";
                cout << "  Time: " << explain.bruteTime
                     << "  Space: " << explain.bruteSpace << "\n";
            }
            if (!explain.optimalApproach.empty())
            {
                cout << "\n[Optimal Approach] " << explain.optimalApproach << "\n";
                cout << "  Time: " << explain.optimalTime
                     << "  Space: " << explain.optimalSpace << "\n";
            }
            if (!explain.whyBruteLags.empty())
                cout << "\n[Why Brute Lags] " << explain.whyBruteLags << "\n";
        }
        else if (mode == "Hint")
        {
            parseHintJson(rawResponse, hint);
            cout << "\n[Hint - Brute]\n";
            if (!hint.bruteDataStructures.empty())
                cout << "  Data Structures: " << hint.bruteDataStructures << "\n";
            if (!hint.bruteTimeHint.empty())
                cout << "  Time Hint: " << hint.bruteTimeHint << "\n";
            if (!hint.bruteNudge.empty())
                cout << "  Nudge: " << hint.bruteNudge << "\n";
            cout << "[Hint - Optimal]\n";
            if (!hint.optimalDataStructures.empty())
                cout << "  Data Structures: " << hint.optimalDataStructures << "\n";
            if (!hint.optimalTimeHint.empty())
                cout << "  Time Hint: " << hint.optimalTimeHint << "\n";
            if (!hint.optimalNudge.empty())
                cout << "  Nudge: " << hint.optimalNudge << "\n";
        }
        else if (mode == "BothApproaches")
        {
            parseBothApproachesJson(rawResponse, brute, optimal);
            cout << "\n[Brute Force] " << brute.approach << "\n";
            cout << "  Time: " << brute.timeComplexity
                 << "  Space: " << brute.spaceComplexity << "\n";
            cout << "\n[Optimal] " << optimal.approach << "\n";
            cout << "  Time: " << optimal.timeComplexity
                 << "  Space: " << optimal.spaceComplexity << "\n";
        }
        else if (mode == "BruteApproach")
        {
            parseBruteApproachJson(rawResponse, brute);
            cout << "\n[Brute Force] " << brute.approach << "\n";
            cout << "  Time: " << brute.timeComplexity
                 << "  Space: " << brute.spaceComplexity << "\n";
        }
        else if (mode == "OptimalApproach")
        {
            parseOptimalApproachJson(rawResponse, optimal);
            cout << "\n[Optimal] " << optimal.approach << "\n";
            cout << "  Time: " << optimal.timeComplexity
                 << "  Space: " << optimal.spaceComplexity << "\n";
        }
        else if (mode == "Solve")
        {
            edges.cases.clear();
            parseSolveJson(rawResponse, optimal, complexity,
                           radar, edges, uniqueness);
            stageManager.setUserCode(optimal.code);

            cout << "\n[Optimal Code]\n" << optimal.code << "\n";
            cout << "  Time: " << optimal.timeComplexity
                 << "  Space: " << optimal.spaceComplexity << "\n";

            if (!complexity.paradigm.empty())
            {
                cout << "\n[Algorithm Info]\n";
                cout << "  Paradigm: " << complexity.paradigm << "\n";
                cout << "  Recursion: " << complexity.recursion << "\n";
                cout << "  Stable: " << complexity.stable << "\n";
                cout << "  In-Place: " << complexity.inPlace << "\n";
            }

            cout << "\n[Radar]\n";
            cout << "  Time: " << radar.time << "  Space: " << radar.space
                 << "  Clarity: " << radar.clarity << "  Optimal: " << radar.optimal
                 << "  Edges: " << radar.edges << "  Scale: " << radar.scale << "\n";

            if (!edges.cases.empty())
            {
                cout << "\n[Edge Cases]\n";
                for (const auto& c : edges.cases)
                    cout << "  - " << c.caseDesc << " | " << c.example
                         << " | " << c.reason << "\n";
            }

            cout << "\n[Uniqueness] " << uniqueness.score << "/100\n";

            if (session.currentProblemId > 0)
            {
                ProblemData pd = kr.fetchProblemById(session.currentProblemId);
                userEngine.recordProblemSolved(
                    username, session.currentProblemId, pd.difficulty);
            }
        }
        else if (mode == "BruteCode")
        {
            edges.cases.clear();
            parseBruteCodeJson(rawResponse, brute, complexity,
                               radar, uniqueness, edges);
            stageManager.setUserCode(brute.code);

            cout << "\n[Brute Force Code]\n" << brute.code << "\n";
            cout << "  Time: " << brute.timeComplexity
                 << "  Space: " << brute.spaceComplexity << "\n";

            if (!complexity.paradigm.empty())
            {
                cout << "\n[Algorithm Info]\n";
                cout << "  Paradigm: " << complexity.paradigm << "\n";
                cout << "  Recursion: " << complexity.recursion << "\n";
                cout << "  Stable: " << complexity.stable << "\n";
                cout << "  In-Place: " << complexity.inPlace << "\n";
            }

            cout << "\n[Radar]\n";
            cout << "  Time: " << radar.time << "  Space: " << radar.space
                 << "  Clarity: " << radar.clarity << "  Optimal: " << radar.optimal
                 << "  Edges: " << radar.edges << "  Scale: " << radar.scale << "\n";

            if (!edges.cases.empty())
            {
                cout << "\n[Edge Cases]\n";
                for (const auto& c : edges.cases)
                    cout << "  - " << c.caseDesc << " | " << c.example
                         << " | " << c.reason << "\n";
            }

            cout << "\n[Uniqueness] " << uniqueness.score << "/100\n";
        }
        else if (mode == "OptimalCode")
        {
            edges.cases.clear();
            parseOptimalCodeJson(rawResponse, optimal, complexity,
                                  radar, uniqueness, edges);
            stageManager.setUserCode(optimal.code);

            cout << "\n[Optimal Code]\n" << optimal.code << "\n";
            cout << "  Time: " << optimal.timeComplexity
                 << "  Space: " << optimal.spaceComplexity << "\n";

            if (!complexity.paradigm.empty())
            {
                cout << "\n[Algorithm Info]\n";
                cout << "  Paradigm: " << complexity.paradigm << "\n";
                cout << "  Recursion: " << complexity.recursion << "\n";
                cout << "  Stable: " << complexity.stable << "\n";
                cout << "  In-Place: " << complexity.inPlace << "\n";
            }

            cout << "\n[Radar]\n";
            cout << "  Time: " << radar.time << "  Space: " << radar.space
                 << "  Clarity: " << radar.clarity << "  Optimal: " << radar.optimal
                 << "  Edges: " << radar.edges << "  Scale: " << radar.scale << "\n";

            if (!edges.cases.empty())
            {
                cout << "\n[Edge Cases]\n";
                for (const auto& c : edges.cases)
                    cout << "  - " << c.caseDesc << " | " << c.example
                         << " | " << c.reason << "\n";
            }

            cout << "\n[Uniqueness] " << uniqueness.score << "/100\n";
        }
        else if (mode == "Complexity")
        {
            parseComplexityJson(rawResponse, complexity);
            cout << "\n[Complexity]\n";
            cout << "  Time: " << complexity.timeComplexity << "\n";
            cout << "  " << complexity.timeExplanation << "\n";
            cout << "  Space: " << complexity.spaceComplexity << "\n";
            cout << "  " << complexity.spaceExplanation << "\n";

            if (!complexity.paradigm.empty())
            {
                cout << "\n[Algorithm Info]\n";
                cout << "  Paradigm: " << complexity.paradigm << "\n";
                cout << "  Recursion: " << complexity.recursion << "\n";
                cout << "  Stable: " << complexity.stable << "\n";
                cout << "  In-Place: " << complexity.inPlace << "\n";
            }
        }
        else if (mode == "TimeComplexity")
        {
            parseTimeComplexityJson(rawResponse, complexity);
            cout << "\n[Time Complexity] " << complexity.timeComplexity << "\n";
            cout << "  " << complexity.timeExplanation << "\n";
        }
        else if (mode == "SpaceComplexity")
        {
            parseSpaceComplexityJson(rawResponse, complexity);
            cout << "\n[Space Complexity] " << complexity.spaceComplexity << "\n";
            cout << "  " << complexity.spaceExplanation << "\n";
        }
        else if (mode == "EdgeCases")
        {
            edges.cases.clear();
            parseEdgeCasesJson(rawResponse, edges);
            cout << "\n[Edge Cases]\n";
            for (const auto& c : edges.cases)
                cout << "  - " << c.caseDesc << " | " << c.example
                     << " | " << c.reason << "\n";
        }
        else if (mode == "TestCases")
        {
            tests.cases.clear();
            parseTestCasesJson(rawResponse, tests);
            cout << "\n[Test Cases]\n";
            for (const auto& t : tests.cases)
                cout << "  [" << t.type << "] Input: " << t.input
                     << "  Output: " << t.expectedOutput
                     << "  — " << t.description << "\n";
        }
        else if (mode == "MultiIntent")
        {
            json j = safeParse(rawResponse);
            if (!j.empty())
            {
                if (decision.shouldGiveExplanation && j.contains("problemExplanation"))
                {
                    parseExplainJson(rawResponse, explain);
                    cout << "\n[Explanation]\n" << explain.problemExplanation << "\n";
                    if (!explain.whyBruteLags.empty())
                        cout << "\n[Why Brute Lags] " << explain.whyBruteLags << "\n";
                }

                if (decision.shouldGiveBothApproaches && j.contains("bruteApproach"))
                {
                    parseBothApproachesJson(rawResponse, brute, optimal);
                    cout << "\n[Brute Force] " << brute.approach << "\n";
                    cout << "  Time: " << brute.timeComplexity
                         << "  Space: " << brute.spaceComplexity << "\n";
                    cout << "\n[Optimal] " << optimal.approach << "\n";
                    cout << "  Time: " << optimal.timeComplexity
                         << "  Space: " << optimal.spaceComplexity << "\n";
                }

                if (decision.shouldGiveBruteApproach && !decision.shouldGiveBothApproaches
                    && j.contains("bruteApproach"))
                {
                    parseBruteApproachJson(rawResponse, brute);
                    cout << "\n[Brute Force] " << brute.approach << "\n";
                    cout << "  Time: " << brute.timeComplexity
                         << "  Space: " << brute.spaceComplexity << "\n";
                }

                if (decision.shouldGiveOptimalApproach && !decision.shouldGiveBothApproaches
                    && j.contains("optimalApproach"))
                {
                    parseOptimalApproachJson(rawResponse, optimal);
                    cout << "\n[Optimal] " << optimal.approach << "\n";
                    cout << "  Time: " << optimal.timeComplexity
                         << "  Space: " << optimal.spaceComplexity << "\n";
                }

                if (decision.shouldGiveHint && j.contains("bruteHint"))
                {
                    parseHintJson(rawResponse, hint);
                    cout << "\n[Hint - Brute]\n";
                    if (!hint.bruteNudge.empty())
                        cout << "  Nudge: " << hint.bruteNudge << "\n";
                    cout << "[Hint - Optimal]\n";
                    if (!hint.optimalNudge.empty())
                        cout << "  Nudge: " << hint.optimalNudge << "\n";
                }

                if ((decision.shouldGiveSolve || decision.shouldGiveOptimalCode)
                    && j.contains("code"))
                {
                    edges.cases.clear();
                    parseOptimalCodeJson(rawResponse, optimal, complexity,
                                          radar, uniqueness, edges);
                    stageManager.setUserCode(optimal.code);
                    cout << "\n[Optimal Code]\n" << optimal.code << "\n";
                    cout << "  Time: " << optimal.timeComplexity
                         << "  Space: " << optimal.spaceComplexity << "\n";

                    cout << "\n[Radar]\n";
                    cout << "  Time: " << radar.time << "  Space: " << radar.space
                         << "  Clarity: " << radar.clarity << "  Optimal: " << radar.optimal
                         << "  Edges: " << radar.edges << "  Scale: " << radar.scale << "\n";

                    if (!edges.cases.empty())
                    {
                        cout << "\n[Edge Cases]\n";
                        for (const auto& c : edges.cases)
                            cout << "  - " << c.caseDesc << " | " << c.example << "\n";
                    }

                    cout << "\n[Uniqueness] " << uniqueness.score << "/100\n";
                }

                if (decision.shouldGiveBruteCode && j.contains("code"))
                {
                    edges.cases.clear();
                    parseBruteCodeJson(rawResponse, brute, complexity,
                                       radar, uniqueness, edges);
                    stageManager.setUserCode(brute.code);
                    cout << "\n[Brute Force Code]\n" << brute.code << "\n";
                    cout << "  Time: " << brute.timeComplexity
                         << "  Space: " << brute.spaceComplexity << "\n";

                    cout << "\n[Radar]\n";
                    cout << "  Time: " << radar.time << "  Space: " << radar.space
                         << "  Clarity: " << radar.clarity << "  Optimal: " << radar.optimal
                         << "  Edges: " << radar.edges << "  Scale: " << radar.scale << "\n";

                    if (!edges.cases.empty())
                    {
                        cout << "\n[Edge Cases]\n";
                        for (const auto& c : edges.cases)
                            cout << "  - " << c.caseDesc << " | " << c.example << "\n";
                    }

                    cout << "\n[Uniqueness] " << uniqueness.score << "/100\n";
                }

                if (decision.shouldGiveComplexity && j.contains("timeComplexity"))
                {
                    parseComplexityJson(rawResponse, complexity);
                    cout << "\n[Complexity]\n";
                    cout << "  Time: " << complexity.timeComplexity << "\n";
                    cout << "  Space: " << complexity.spaceComplexity << "\n";
                }

                if (decision.shouldGiveTimeComplexity
                    && !decision.shouldGiveComplexity
                    && j.contains("timeComplexity"))
                {
                    parseTimeComplexityJson(rawResponse, complexity);
                    cout << "\n[Time Complexity] " << complexity.timeComplexity << "\n";
                    cout << "  " << complexity.timeExplanation << "\n";
                }

                if (decision.shouldGiveSpaceComplexity
                    && !decision.shouldGiveComplexity
                    && j.contains("spaceComplexity"))
                {
                    parseSpaceComplexityJson(rawResponse, complexity);
                    cout << "\n[Space Complexity] " << complexity.spaceComplexity << "\n";
                    cout << "  " << complexity.spaceExplanation << "\n";
                }

                if (decision.shouldGiveEdgeCases && j.contains("edgeCases"))
                {
                    edges.cases.clear();
                    parseEdgeCasesJson(rawResponse, edges);
                    cout << "\n[Edge Cases]\n";
                    for (const auto& c : edges.cases)
                        cout << "  - " << c.caseDesc << " | " << c.example << "\n";
                }

                if (decision.shouldGiveTestCases && j.contains("testCases"))
                {
                    tests.cases.clear();
                    parseTestCasesJson(rawResponse, tests);
                    cout << "\n[Test Cases]\n";
                    for (const auto& t : tests.cases)
                        cout << "  [" << t.type << "] Input: " << t.input
                             << "  Output: " << t.expectedOutput << "\n";
                }

                cout << "\n[Multi-Intent Response Parsed]\n";
            }
        }

        profile = userEngine.getProfile(username);
    }

    // ═════════════════════════════════════════════════════════
    // SESSION END
    // ═════════════════════════════════════════════════════════

    if (problemPastedThisSession)
    {
        StageDecision endDecision = stageManager.onSessionEnd();

        if (endDecision.shouldCallLLM && endDecision.shouldUpdateSkillMatrix
            && llm.isReady())
        {
            const SessionContext& finalSession = stageManager.getSession();

            PromptContext updateCtx;
            updateCtx.shouldUpdateSkillMatrix = true;
            updateCtx.problemTitle        = finalSession.currentProblemTitle;
            updateCtx.suggestedDifficulty = finalSession.suggestedDifficulty;
            updateCtx.suggestedTopic      = finalSession.suggestedTopic;

            for (const auto& intent : finalSession.intentChain)
                updateCtx.intentChain.push_back(
                    intentEngine.intentToString(intent));

            string updatePrompt = reasoner.buildPrompt(updateCtx);

            if (!updatePrompt.empty())
            {
                LLMResult updateResult = llm.generate(updatePrompt);

                if (updateResult.success)
                {
                    int scoreDelta = 0;
                    string assessment;
                    parseSkillUpdateJson(updateResult.content,
                                          scoreDelta, assessment);

                    cout << "\n[Session Assessment] " << assessment
                         << " (score delta: " << scoreDelta << ")\n";
                }
            }
        }

        userEngine.endSession(username);
    }

    userEngine.printProfile(username);

    db.disconnect();
    curl_global_cleanup();

    cout << "\nSession ended.\n";

    return 0;
}