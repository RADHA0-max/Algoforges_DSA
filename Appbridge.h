#pragma once
// ═══════════════════════════════════════════════════════════════════
//  AppBridge.h — Frontend ↔ Backend Integration Layer
//  AlgoForges — Strategic Command Center
//
//  Drop this file in: engine/AppBridge.h
//
//  This is the ONLY file that AlgoForgesUI.h and main.cpp need
//  to #include to access ALL backend functionality.
// ═══════════════════════════════════════════════════════════════════

#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>
#include <memory>
#include <functional>
#include <iostream>

// ── Backend modules ───────────────────────────────────────────────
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
#include "LLMGenerator_module/LLMGenerator.h"
#include "UserProfile_module/UserProfileEngine.h"
#include "UserProfile_module/UserProfile.h"
#include "Importer_module/json.hpp"

using json = nlohmann::json;

// ═══════════════════════════════════════════════════════════════════
//  PanelData — Everything the GUI needs, in one struct
//  The GUI reads this every frame. The worker thread writes it.
// ═══════════════════════════════════════════════════════════════════

struct PanelData {

    // ── Brute Force Panel ─────────────────────────────────────
    std::string bruteApproach;
    std::string bruteCode;
    std::string bruteTime;
    std::string bruteSpace;

    // ── Optimized Panel ───────────────────────────────────────
    std::string optimalApproach;
    std::string optimalCode;
    std::string optimalTime;
    std::string optimalSpace;

    // ── Complexity Panel ──────────────────────────────────────
    std::string timeComplexity;
    std::string timeExplanation;
    std::string spaceComplexity;
    std::string spaceExplanation;
    std::string paradigm;
    std::string recursion;
    std::string stable;
    std::string inPlace;

    // ── Radar Panel (0–100 each) ──────────────────────────────
    int radarTime     = 0;
    int radarSpace    = 0;
    int radarClarity  = 0;
    int radarOptimal  = 0;
    int radarEdges    = 0;
    int radarScale    = 0;

    // ── Uniqueness Panel (0–100) ──────────────────────────────
    int uniquenessScore = 0;

    // ── Edge Cases Panel ──────────────────────────────────────
    struct EdgeCaseEntry {
        std::string caseDesc;
        std::string example;
        std::string reason;
        bool        critical = false;
        bool        present  = false;
    };
    std::vector<EdgeCaseEntry> edgeCases;

    // ── Test Cases Panel ──────────────────────────────────────
    struct TestCaseEntry {
        std::string input;
        std::string expectedOutput;
        std::string explanation;
        std::string type;  // "Normal", "Edge", "Stress"
    };
    std::vector<TestCaseEntry> testCases;

    // ── Similarity Panel ──────────────────────────────────────
    struct SimilarEntry {
        int         probId   = 0;
        std::string title;
        std::string difficulty;
        int         percent  = 0;  // 0–100
    };
    std::vector<SimilarEntry> similarProblems;

    // ── Hint Panel ────────────────────────────────────────────
    std::string bruteHintDS;
    std::string bruteHintTime;
    std::string bruteHintNudge;
    std::string optimalHintDS;
    std::string optimalHintTime;
    std::string optimalHintNudge;

    // ── Explain Panel ─────────────────────────────────────────
    std::string problemExplanation;
    std::string whyBruteLags;
    // (bruteApproach / optimalApproach reused from above)

    // ── User Profile Summary (updated after each action) ──────
    std::string skillLevelStr;     // "Beginner" / "Intermediate" / "Master"
    int         easySolved   = 0;
    int         mediumSolved = 0;
    int         hardSolved   = 0;
    int         totalSolved  = 0;
    int         totalHints   = 0;
    int         totalSessions = 0;
    std::vector<std::string> weakAreas;
    std::vector<std::string> strongAreas;

    // ── Difficulty Breakdown (for proficiency panel) ──────────
    int easyTotal   = 50;
    int mediumTotal = 60;
    int hardTotal   = 30;

    // ── Detected Problem Info ─────────────────────────────────
    int         detectedProblemId = -1;
    std::string detectedTitle;
    std::string detectedDifficulty;
    bool        isCustomProblem = true;

    // ── Status / Loading ──────────────────────────────────────
    std::string actionMessage;
    bool        isLoading = false;
    float       loadingProgress = 0.f;
    std::string errorMessage;
    std::string statusText;

    // ── Reset ─────────────────────────────────────────────────
    void clear() { *this = PanelData(); }
};

// ═══════════════════════════════════════════════════════════════════
//  AppBridge — The single integration class
// ═══════════════════════════════════════════════════════════════════

class AppBridge {
public:

    AppBridge();
    ~AppBridge();

    AppBridge(const AppBridge&)            = delete;
    AppBridge& operator=(const AppBridge&) = delete;

    // ══════════════════════════════════════════════════════════
    //  LIFECYCLE
    // ══════════════════════════════════════════════════════════
    bool        initialize();
    void        shutdown();
    bool        isReady() const { return m_ready; }
    std::string getInitStatus() const;

    // ══════════════════════════════════════════════════════════
    //  AUTH
    // ══════════════════════════════════════════════════════════
    bool        login(const std::string& username, const std::string& password);
    bool        registerUser(const std::string& username, const std::string& password);
    std::string getAuthError() const { return m_authError; }
    std::string getUsername()  const { return m_username; }
    bool        isLoggedIn()   const { return !m_username.empty(); }

    // ══════════════════════════════════════════════════════════
    //  PROBLEM + QUERY  (async)
    // ══════════════════════════════════════════════════════════
    void      submitProblem(const std::string& problemText);
    void      submitQuery  (const std::string& queryText);
    bool      isProcessing() const { return m_processing.load(); }
    PanelData getPanelData();

    // ══════════════════════════════════════════════════════════
    //  SESSION
    // ══════════════════════════════════════════════════════════
    void endSession();

    // ══════════════════════════════════════════════════════════
    //  NOTES
    // ══════════════════════════════════════════════════════════
    void        saveNote (const std::string& noteText);
    std::string loadNotes();

private:

    // ── Backend engine instances ──────────────────────────────
    std::unique_ptr<DBConnection>       m_db;
    std::unique_ptr<LeetCodeImporter>   m_importer;
    std::unique_ptr<EmbeddingEngine>    m_embedder;
    std::unique_ptr<IntentEngine>       m_intentEngine;
    std::unique_ptr<KnowledgeRetriever> m_kr;
    std::unique_ptr<ReasoningEngine>    m_reasoner;
    std::unique_ptr<StageManager>       m_stageManager;
    std::unique_ptr<LLMGenerator>       m_llm;
    std::unique_ptr<UserProfileEngine>  m_userEngine;

    // ── State ─────────────────────────────────────────────────
    std::string m_username;
    std::string m_authError;
    bool        m_ready   = false;
    bool        m_problemPastedThisSession = false;
    std::string m_initStatus;

    std::vector<std::string>    m_cachedSimilarTitles;
    std::vector<SimilarProblem> m_cachedSimilarResults;

    // ── Async machinery ───────────────────────────────────────
    std::thread       m_worker;
    std::atomic<bool> m_processing{false};
    std::mutex        m_panelMutex;
    PanelData         m_panelData;

    // ── Internal helpers ──────────────────────────────────────
    void processInBackground(std::string input, bool isProblemPaste);
    void handleProblemPaste (const std::string& input, PanelData& out);
    void handleQuery        (const std::string& input, PanelData& out);
    PromptContext buildPromptContext(const StageDecision& decision);
    float         getTemperature   (const StageDecision& d);
    void          snapshotProfile  (PanelData& out);

    // ── JSON helpers ──────────────────────────────────────────
    static std::string jsonStr(const json& j, const std::string& key,
                               const std::string& def = "");
    static int         jsonInt(const json& j, const std::string& key,
                               int def = 0);
    static json        safeParse(const std::string& raw);

    void parseExplainJson     (const std::string& raw, PanelData& out);
    void parseHintJson        (const std::string& raw, PanelData& out);
    void parseBothApproaches  (const std::string& raw, PanelData& out);
    void parseBruteApproach   (const std::string& raw, PanelData& out);
    void parseOptimalApproach (const std::string& raw, PanelData& out);
    void parseSolveJson       (const std::string& raw, PanelData& out);
    void parseBruteCodeJson   (const std::string& raw, PanelData& out);
    void parseOptimalCodeJson (const std::string& raw, PanelData& out);
    void parseComplexityJson  (const std::string& raw, PanelData& out);
    void parseTimeComplexity  (const std::string& raw, PanelData& out);
    void parseSpaceComplexity (const std::string& raw, PanelData& out);
    void parseEdgeCasesJson   (const std::string& raw, PanelData& out);
    void parseTestCasesJson   (const std::string& raw, PanelData& out);
    void parseSkillClassify   (const std::string& raw,
                               std::string& diff, std::string& topic);
};