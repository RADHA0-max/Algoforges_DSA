// ═══════════════════════════════════════════════════════════════════
//  AppBridge.cpp — Frontend ↔ Backend Integration Layer
//  AlgoForges — Strategic Command Center
//
//  Drop this file in: engine/AppBridge.cpp
// ═══════════════════════════════════════════════════════════════════

#include "AppBridge.h"
#include <cstdlib>
#include <curl/curl.h>

// ═══════════════════════════════════════════════════════════════════
//  CONSTRUCTOR / DESTRUCTOR
// ═══════════════════════════════════════════════════════════════════

AppBridge::AppBridge()
{
    m_initStatus = "Created.";
}

AppBridge::~AppBridge()
{
    shutdown();
}

// ═══════════════════════════════════════════════════════════════════
//  LIFECYCLE
// ═══════════════════════════════════════════════════════════════════

bool AppBridge::initialize()
{
    m_initStatus = "Initializing curl...";
    curl_global_init(CURL_GLOBAL_ALL);

    // ── Database ──────────────────────────────────────────────
    m_initStatus = "Connecting to database...";
    const char* connEnv = std::getenv("ALGOFORGES_DB_CONNSTR");
    if (!connEnv)
    {
        m_initStatus = "FATAL: ALGOFORGES_DB_CONNSTR not set.";
        std::cerr << "[AppBridge] " << m_initStatus << "\n";
        return false;
    }

    m_db = std::make_unique<DBConnection>(connEnv);
    if (!m_db->connect())
    {
        m_initStatus = "FATAL: Database connection failed.";
        std::cerr << "[AppBridge] " << m_initStatus << "\n";
        return false;
    }
    m_initStatus = "Database connected.";

    // ── Importer ──────────────────────────────────────────────
    m_initStatus = "Checking LeetCode import...";
    m_importer = std::make_unique<LeetCodeImporter>();
    m_importer->runIfNeeded(*m_db);

    // ── Embedding Engine ──────────────────────────────────────
    m_initStatus = "Loading ONNX embedding model...";
    m_embedder = std::make_unique<EmbeddingEngine>();
    if (!m_embedder->isReady())
    {
        m_initStatus = "WARNING: Embedding engine not ready (model missing?).";
        std::cerr << "[AppBridge] " << m_initStatus << "\n";
    }
    else
    {
        m_initStatus = "Embedding model loaded.";
    }

    // ── Intent Engine ─────────────────────────────────────────
    m_initStatus = "Initializing intent engine...";
    m_intentEngine = std::make_unique<IntentEngine>(*m_embedder);

    // ── Knowledge Retriever ───────────────────────────────────
    m_initStatus = "Loading problem cache...";
    m_kr = std::make_unique<KnowledgeRetriever>(*m_db, *m_embedder);
    m_kr->loadAllProblemsToCache();
    m_initStatus = "Problem cache loaded (" +
                   std::to_string(m_kr->getCacheSize()) + " problems).";

    // ── Reasoning Engine ──────────────────────────────────────
    m_reasoner = std::make_unique<ReasoningEngine>();

    // ── Stage Manager ─────────────────────────────────────────
    m_stageManager = std::make_unique<StageManager>();

    // ── LLM Generator ─────────────────────────────────────────
    m_initStatus = "Configuring LLM...";
    const char* groqEnv = std::getenv("GROQ_API_KEY");
    std::string groqKey = groqEnv ? groqEnv : "";
    m_llm = std::make_unique<LLMGenerator>(groqKey, false);

    if (!m_llm->isReady())
    {
        m_initStatus = "WARNING: GROQ_API_KEY not set — LLM calls will fail.";
        std::cerr << "[AppBridge] " << m_initStatus << "\n";
    }

    // ── User Profile Engine ───────────────────────────────────
    m_initStatus = "Initializing user profile engine...";
    m_userEngine = std::make_unique<UserProfileEngine>(*m_db);

    m_ready = true;
    m_initStatus = "All systems online.";
    std::cout << "[AppBridge] " << m_initStatus << "\n";
    return true;
}

void AppBridge::shutdown()
{
    if (m_worker.joinable())
        m_worker.join();

    if (m_problemPastedThisSession && !m_username.empty())
    {
        m_userEngine->endSession(m_username);
        m_problemPastedThisSession = false;
    }

    if (m_db)
        m_db->disconnect();

    curl_global_cleanup();
    m_ready = false;
}

std::string AppBridge::getInitStatus() const
{
    return m_initStatus;
}

// ═══════════════════════════════════════════════════════════════════
//  AUTH
// ═══════════════════════════════════════════════════════════════════

bool AppBridge::login(const std::string& username, const std::string& password)
{
    m_authError.clear();

    if (!m_ready)
    {
        m_authError = "System not initialized.";
        return false;
    }

    if (username.empty() || password.empty())
    {
        m_authError = "Username and password required.";
        return false;
    }

    if (m_userEngine->profileExists(username))
    {
        if (!m_userEngine->loginUser(username, password))
        {
            m_authError = "Invalid password.";
            return false;
        }
    }
    else
    {
        m_authError = "User not found. Please register first.";
        return false;
    }

    m_username = username;
    return true;
}

bool AppBridge::registerUser(const std::string& username, const std::string& password)
{
    m_authError.clear();

    if (!m_ready)
    {
        m_authError = "System not initialized.";
        return false;
    }

    if (username.empty() || password.empty())
    {
        m_authError = "Username and password required.";
        return false;
    }

    if (m_userEngine->profileExists(username))
    {
        m_authError = "Username already taken.";
        return false;
    }

    if (!m_userEngine->registerUser(username, password))
    {
        m_authError = "Registration failed (database error).";
        return false;
    }

    m_username = username;
    return true;
}

// ═══════════════════════════════════════════════════════════════════
//  ASYNC SUBMIT
// ═══════════════════════════════════════════════════════════════════

void AppBridge::submitProblem(const std::string& problemText)
{
    if (m_processing.load()) return;

    {
        std::lock_guard<std::mutex> lock(m_panelMutex);
        m_panelData.isLoading       = true;
        m_panelData.loadingProgress = 0.f;
        m_panelData.statusText      = "Analyzing problem...";
        m_panelData.errorMessage.clear();
    }

    m_processing = true;

    if (m_worker.joinable())
        m_worker.join();

    m_worker = std::thread(&AppBridge::processInBackground, this,
                           problemText, true);
}

void AppBridge::submitQuery(const std::string& queryText)
{
    if (m_processing.load()) return;

    {
        std::lock_guard<std::mutex> lock(m_panelMutex);
        m_panelData.isLoading       = true;
        m_panelData.loadingProgress = 0.f;
        m_panelData.statusText      = "Processing query...";
        m_panelData.errorMessage.clear();
    }

    m_processing = true;

    if (m_worker.joinable())
        m_worker.join();

    m_worker = std::thread(&AppBridge::processInBackground, this,
                           queryText, false);
}

PanelData AppBridge::getPanelData()
{
    std::lock_guard<std::mutex> lock(m_panelMutex);
    return m_panelData;
}

// ═══════════════════════════════════════════════════════════════════
//  BACKGROUND WORKER
// ═══════════════════════════════════════════════════════════════════

void AppBridge::processInBackground(std::string input, bool isProblemPaste)
{
    PanelData result;

    try
    {
        if (isProblemPaste)
        {
            handleProblemPaste(input, result);
        }
        else
        {
            std::vector<IntentType> intents = m_intentEngine->detectIntents(input);

            bool hasIntent = !intents.empty() &&
                !(intents.size() == 1 && intents[0] == IntentType::Unknown);

            bool problemLoaded = m_stageManager->hasProblemLoaded();

            bool looksLikeProblemPaste = false;
            if (!problemLoaded)
            {
                if (!hasIntent || input.size() > 30)
                    looksLikeProblemPaste = true;
            }
            else
            {
                if (!hasIntent && input.size() > 30)
                    looksLikeProblemPaste = true;
                if (input.size() > 200)
                    looksLikeProblemPaste = true;
            }

            if (looksLikeProblemPaste || !hasIntent)
                handleProblemPaste(input, result);
            else
                handleQuery(input, result);
        }

        snapshotProfile(result);

        result.isLoading  = false;
        result.statusText = "Ready.";
    }
    catch (const std::exception& e)
    {
        result.isLoading     = false;
        result.errorMessage  = std::string("Error: ") + e.what();
        result.statusText    = "Error occurred.";
        std::cerr << "[AppBridge] Exception: " << e.what() << "\n";
    }

    {
        std::lock_guard<std::mutex> lock(m_panelMutex);
        m_panelData = result;
    }

    m_processing = false;
}

// ═══════════════════════════════════════════════════════════════════
//  PROBLEM PASTE HANDLER
// ═══════════════════════════════════════════════════════════════════

void AppBridge::handleProblemPaste(const std::string& input, PanelData& out)
{
    out.clear();
    out.isLoading  = true;
    out.statusText = "Detecting problem...";

    m_cachedSimilarTitles.clear();
    m_cachedSimilarResults.clear();
    m_stageManager->reset();

    ProblemData detected = m_kr->detectProblemFromQuery(input);

    int         detectedId    = detected.probId > 0 ? detected.probId : -1;
    std::string detectedTitle = detected.probId > 0 ? detected.title  : "Custom Problem";

    out.detectedProblemId  = detectedId;
    out.detectedTitle      = detectedTitle;
    out.detectedDifficulty = detected.difficulty;
    out.isCustomProblem    = (detected.probId <= 0);

    StageDecision pasteDecision = m_stageManager->onProblemPasted(
        detectedId, detectedTitle, input);

    // ── Similarity search ─────────────────────────────────────
    out.statusText = "Finding similar problems...";
    m_cachedSimilarResults = m_kr->findSimilarProblems(input, 4);

    m_cachedSimilarTitles.clear();
    for (const auto& sp : m_cachedSimilarResults)
    {
        int pct = (int)(sp.similarityScore * 100.0f);
        m_cachedSimilarTitles.push_back(
            sp.title + " [" + sp.difficulty + "] (" +
            std::to_string(pct) + "%)");

        PanelData::SimilarEntry entry;
        entry.probId     = sp.probId;
        entry.title      = sp.title;
        entry.difficulty = sp.difficulty;
        entry.percent    = pct;
        out.similarProblems.push_back(entry);
    }

    m_stageManager->markSimilarityComputed();

    // ── Skill classification via LLM ──────────────────────────
    if (pasteDecision.shouldClassifyProblem && m_llm->isReady())
    {
        out.statusText = "Classifying problem difficulty...";

        PromptContext classifyCtx;
        classifyCtx.shouldClassifyProblem = true;
        classifyCtx.problemTitle          = detectedTitle;
        classifyCtx.problemStatement      = input;
        classifyCtx.difficulty            = detected.difficulty;

        std::string classifyPrompt = m_reasoner->buildPrompt(classifyCtx);
        if (!classifyPrompt.empty())
        {
            LLMResult classifyResult = m_llm->generate(classifyPrompt);
            if (classifyResult.success)
            {
                std::string sugDiff, sugTopic;
                parseSkillClassify(classifyResult.content, sugDiff, sugTopic);
                m_stageManager->confirmSkillMatrix(sugDiff, sugTopic);
            }
        }
    }

    // ── Start session ─────────────────────────────────────────
    std::string sessionTopic = detected.probId > 0 ? detected.difficulty : "Custom";
    m_userEngine->startSession(m_username, sessionTopic, detectedId);
    m_problemPastedThisSession = true;

    out.actionMessage = "ProblemPasted";
    out.statusText    = "Problem loaded. Ask a question!";
}

// ═══════════════════════════════════════════════════════════════════
//  QUERY HANDLER
// ═══════════════════════════════════════════════════════════════════

void AppBridge::handleQuery(const std::string& input, PanelData& out)
{
    {
        std::lock_guard<std::mutex> lock(m_panelMutex);
        out = m_panelData;
    }
    out.isLoading = true;
    out.errorMessage.clear();

    // ── Detect intents ────────────────────────────────────────
    out.statusText = "Detecting intent...";
    std::vector<IntentType> intents = m_intentEngine->detectIntents(input);

    bool hasIntent = !intents.empty() &&
        !(intents.size() == 1 && intents[0] == IntentType::Unknown);

    if (!hasIntent)
    {
        out.errorMessage = "I couldn't understand that. Try: 'give me a hint', "
                           "'solve this', 'explain the approach', etc.";
        return;
    }

    // ── Process intents ───────────────────────────────────────
    out.statusText = "Processing intents...";
    StageDecision decision = m_stageManager->processIntents(intents);

    if (!decision.shouldCallLLM && decision.shouldAskUser)
    {
        out.errorMessage = (decision.actionMessage == "NoProblemLoaded")
            ? "Please paste a problem first."
            : decision.actionMessage;
        return;
    }

    if (!decision.shouldCallLLM) return;

    // ── Build prompt ──────────────────────────────────────────
    out.statusText = "Building prompt...";
    PromptContext ctx    = buildPromptContext(decision);
    std::string   prompt = m_reasoner->buildPrompt(ctx);

    if (prompt.empty())
    {
        out.errorMessage = "Failed to build prompt.";
        return;
    }

    // ── Call LLM ──────────────────────────────────────────────
    out.statusText      = "Waiting for AI response...";
    out.loadingProgress = 0.4f;

    LLMResult result = m_llm->generate(prompt, getTemperature(decision));

    if (!result.success)
    {
        out.errorMessage = "LLM Error: " + result.errorMsg;
        return;
    }

    out.loadingProgress = 0.8f;

    // ── Record question ───────────────────────────────────────
    const SessionContext& session = m_stageManager->getSession();
    m_userEngine->recordQuestionAsked(
        m_username, session.currentProblemTitle, decision.actionMessage);

    if (decision.shouldGiveHint)
        m_userEngine->recordHintUsed(m_username);

    // ── Parse response ────────────────────────────────────────
    out.statusText    = "Parsing response...";
    out.actionMessage = decision.actionMessage;
    const std::string& mode = decision.actionMessage;
    const std::string& raw  = result.content;

    if      (mode == "Explain")         parseExplainJson(raw, out);
    else if (mode == "Hint")            parseHintJson(raw, out);
    else if (mode == "BothApproaches")  parseBothApproaches(raw, out);
    else if (mode == "BruteApproach")   parseBruteApproach(raw, out);
    else if (mode == "OptimalApproach") parseOptimalApproach(raw, out);
    else if (mode == "Solve") {
        out.edgeCases.clear();
        parseSolveJson(raw, out);
        m_stageManager->setUserCode(out.optimalCode);
        if (session.currentProblemId > 0) {
            ProblemData pd = m_kr->fetchProblemById(session.currentProblemId);
            m_userEngine->recordProblemSolved(m_username,
                session.currentProblemId, pd.difficulty);
        }
    }
    else if (mode == "BruteCode") {
        out.edgeCases.clear();
        parseBruteCodeJson(raw, out);
        m_stageManager->setUserCode(out.bruteCode);
    }
    else if (mode == "OptimalCode") {
        out.edgeCases.clear();
        parseOptimalCodeJson(raw, out);
        m_stageManager->setUserCode(out.optimalCode);
    }
    else if (mode == "Complexity")      parseComplexityJson(raw, out);
    else if (mode == "TimeComplexity")  parseTimeComplexity(raw, out);
    else if (mode == "SpaceComplexity") parseSpaceComplexity(raw, out);
    else if (mode == "EdgeCases") {
        out.edgeCases.clear();
        parseEdgeCasesJson(raw, out);
    }
    else if (mode == "TestCases") {
        out.testCases.clear();
        parseTestCasesJson(raw, out);
    }
    else if (mode == "MultiIntent")
    {
        json j = safeParse(raw);
        if (!j.empty())
        {
            if (decision.shouldGiveExplanation   && j.contains("problemExplanation"))
                parseExplainJson(raw, out);
            if (decision.shouldGiveBothApproaches && j.contains("bruteApproach"))
                parseBothApproaches(raw, out);
            else if (decision.shouldGiveBruteApproach && j.contains("bruteApproach"))
                parseBruteApproach(raw, out);
            else if (decision.shouldGiveOptimalApproach && j.contains("optimalApproach"))
                parseOptimalApproach(raw, out);
            if (decision.shouldGiveHint && j.contains("bruteHint"))
                parseHintJson(raw, out);
            if ((decision.shouldGiveSolve || decision.shouldGiveOptimalCode)
                && j.contains("code")) {
                out.edgeCases.clear();
                parseOptimalCodeJson(raw, out);
                m_stageManager->setUserCode(out.optimalCode);
            }
            if (decision.shouldGiveBruteCode && j.contains("code")) {
                out.edgeCases.clear();
                parseBruteCodeJson(raw, out);
                m_stageManager->setUserCode(out.bruteCode);
            }
            if (decision.shouldGiveComplexity && j.contains("timeComplexity"))
                parseComplexityJson(raw, out);
            if (decision.shouldGiveTimeComplexity && !decision.shouldGiveComplexity
                && j.contains("timeComplexity"))
                parseTimeComplexity(raw, out);
            if (decision.shouldGiveSpaceComplexity && !decision.shouldGiveComplexity
                && j.contains("spaceComplexity"))
                parseSpaceComplexity(raw, out);
            if (decision.shouldGiveEdgeCases && j.contains("edgeCases")) {
                out.edgeCases.clear();
                parseEdgeCasesJson(raw, out);
            }
            if (decision.shouldGiveTestCases && j.contains("testCases")) {
                out.testCases.clear();
                parseTestCasesJson(raw, out);
            }
        }
    }

    out.loadingProgress = 1.0f;
}

// ═══════════════════════════════════════════════════════════════════
//  SESSION END
// ═══════════════════════════════════════════════════════════════════

void AppBridge::endSession()
{
    if (!m_problemPastedThisSession || m_username.empty()) return;

    if (m_worker.joinable())
        m_worker.join();

    StageDecision endDecision = m_stageManager->onSessionEnd();

    if (endDecision.shouldCallLLM && endDecision.shouldUpdateSkillMatrix
        && m_llm->isReady())
    {
        const SessionContext& finalSession = m_stageManager->getSession();

        PromptContext updateCtx;
        updateCtx.shouldUpdateSkillMatrix = true;
        updateCtx.problemTitle            = finalSession.currentProblemTitle;
        updateCtx.suggestedDifficulty     = finalSession.suggestedDifficulty;
        updateCtx.suggestedTopic          = finalSession.suggestedTopic;

        for (const auto& intent : finalSession.intentChain)
            updateCtx.intentChain.push_back(
                m_intentEngine->intentToString(intent));

        std::string updatePrompt = m_reasoner->buildPrompt(updateCtx);
        if (!updatePrompt.empty())
            m_llm->generate(updatePrompt);  // fire and forget
    }

    m_userEngine->endSession(m_username);
    m_problemPastedThisSession = false;
}

// ═══════════════════════════════════════════════════════════════════
//  NOTES
// ═══════════════════════════════════════════════════════════════════

void AppBridge::saveNote(const std::string& noteText)
{
    if (!m_username.empty())
        m_userEngine->saveNote(m_username, noteText);
}

std::string AppBridge::loadNotes()
{
    if (m_username.empty()) return "";
    return m_userEngine->loadNotes(m_username);
}

// ═══════════════════════════════════════════════════════════════════
//  PROMPT CONTEXT BUILDER
// ═══════════════════════════════════════════════════════════════════

PromptContext AppBridge::buildPromptContext(const StageDecision& decision)
{
    const SessionContext& session = m_stageManager->getSession();
    const UserProfile*    profile = m_userEngine->getProfile(m_username);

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
        ProblemData pd         = m_kr->fetchProblemById(session.currentProblemId);
        ctx.difficulty         = pd.difficulty;
        ctx.examples           = pd.examples;
        ctx.constraints        = pd.constraints;
        ctx.problemDescription = pd.cleanContent;
    }

    if (profile)
    {
        ctx.skillLevel = profile->skillLevel;
        ctx.weakAreas  = profile->weakAreas;
        switch (profile->skillLevel)
        {
            case SkillLevel::Master:       ctx.recommendedHintLimit = 2; break;
            case SkillLevel::Intermediate: ctx.recommendedHintLimit = 3; break;
            case SkillLevel::Beginner:     ctx.recommendedHintLimit = 5; break;
            default:                       ctx.recommendedHintLimit = 3; break;
        }
    }

    ctx.similarProblems     = m_cachedSimilarTitles;
    ctx.suggestedDifficulty = session.suggestedDifficulty;
    ctx.suggestedTopic      = session.suggestedTopic;

    {
        std::lock_guard<std::mutex> lock(m_panelMutex);
        ctx.bruteCode   = m_panelData.bruteCode;
        ctx.optimalCode = m_panelData.optimalCode;
    }

    return ctx;
}

float AppBridge::getTemperature(const StageDecision& d)
{
    if (d.shouldGiveSolve || d.shouldGiveBruteCode || d.shouldGiveOptimalCode)
        return 0.0f;
    if (d.shouldGiveHint)
        return 0.4f;
    return 0.3f;
}

void AppBridge::snapshotProfile(PanelData& out)
{
    const UserProfile* p = m_userEngine->getProfile(m_username);
    if (!p) return;

    switch (p->skillLevel)
    {
        case SkillLevel::Master:       out.skillLevelStr = "Master";       break;
        case SkillLevel::Intermediate: out.skillLevelStr = "Intermediate"; break;
        default:                       out.skillLevelStr = "Beginner";     break;
    }

    out.easySolved    = p->easySolved;
    out.mediumSolved  = p->mediumSolved;
    out.hardSolved    = p->hardSolved;
    out.totalSolved   = p->totalProblemsSolved;
    out.totalHints    = p->totalHintsUsed;
    out.totalSessions = p->totalSessions;
    out.weakAreas     = p->weakAreas;
    out.strongAreas   = p->strongAreas;
}

// ═══════════════════════════════════════════════════════════════════
//  JSON HELPERS
// ═══════════════════════════════════════════════════════════════════

std::string AppBridge::jsonStr(const json& j, const std::string& key,
                               const std::string& def)
{
    if (j.contains(key) && j[key].is_string())
        return j[key].get<std::string>();
    return def;
}

int AppBridge::jsonInt(const json& j, const std::string& key, int def)
{
    if (j.contains(key) && j[key].is_number())
        return j[key].get<int>();
    return def;
}

json AppBridge::safeParse(const std::string& raw)
{
    std::string cleaned = raw;

    {
        size_t start = cleaned.find("```");
        if (start != std::string::npos)
        {
            size_t contentStart = cleaned.find('\n', start);
            if (contentStart != std::string::npos) contentStart++;
            else contentStart = start + 3;
            size_t end = cleaned.rfind("```");
            if (end != std::string::npos && end > start)
                cleaned = cleaned.substr(contentStart, end - contentStart);
            else
                cleaned = cleaned.substr(contentStart);
        }
    }

    while (!cleaned.empty() &&
           (cleaned.front()==' '||cleaned.front()=='\n'||cleaned.front()=='\r'))
        cleaned.erase(cleaned.begin());
    while (!cleaned.empty() &&
           (cleaned.back()==' '||cleaned.back()=='\n'||cleaned.back()=='\r'))
        cleaned.pop_back();

    try { return json::parse(cleaned); }
    catch (const json::parse_error&)
    {
        size_t first = cleaned.find('{');
        size_t last  = cleaned.rfind('}');
        if (first != std::string::npos && last != std::string::npos && last > first)
        {
            try { return json::parse(cleaned.substr(first, last-first+1)); }
            catch (...) {}
        }
        return json();
    }
}

// ═══════════════════════════════════════════════════════════════════
//  JSON PARSERS
// ═══════════════════════════════════════════════════════════════════

void AppBridge::parseExplainJson(const std::string& raw, PanelData& out)
{
    json j = safeParse(raw); if (j.empty()) return;
    out.problemExplanation = jsonStr(j, "problemExplanation");
    out.bruteApproach      = jsonStr(j, "bruteApproach");
    out.bruteTime          = jsonStr(j, "bruteTime");
    out.bruteSpace         = jsonStr(j, "bruteSpace");
    out.optimalApproach    = jsonStr(j, "optimalApproach");
    out.optimalTime        = jsonStr(j, "optimalTime");
    out.optimalSpace       = jsonStr(j, "optimalSpace");
    out.whyBruteLags       = jsonStr(j, "whyBruteLags");
}

void AppBridge::parseHintJson(const std::string& raw, PanelData& out)
{
    json j = safeParse(raw); if (j.empty()) return;
    if (j.contains("bruteHint") && j["bruteHint"].is_object()) {
        auto& bh = j["bruteHint"];
        out.bruteHintDS    = jsonStr(bh, "dataStructures");
        out.bruteHintTime  = jsonStr(bh, "timeComplexityHint");
        out.bruteHintNudge = jsonStr(bh, "nudge");
    }
    if (j.contains("optimalHint") && j["optimalHint"].is_object()) {
        auto& oh = j["optimalHint"];
        out.optimalHintDS    = jsonStr(oh, "dataStructures");
        out.optimalHintTime  = jsonStr(oh, "timeComplexityHint");
        out.optimalHintNudge = jsonStr(oh, "nudge");
    }
}

void AppBridge::parseBothApproaches(const std::string& raw, PanelData& out)
{
    json j = safeParse(raw); if (j.empty()) return;
    out.bruteApproach   = jsonStr(j, "bruteApproach");
    out.bruteTime       = jsonStr(j, "bruteTime");
    out.bruteSpace      = jsonStr(j, "bruteSpace");
    out.optimalApproach = jsonStr(j, "optimalApproach");
    out.optimalTime     = jsonStr(j, "optimalTime");
    out.optimalSpace    = jsonStr(j, "optimalSpace");
}

void AppBridge::parseBruteApproach(const std::string& raw, PanelData& out)
{
    json j = safeParse(raw); if (j.empty()) return;
    out.bruteApproach = jsonStr(j, "bruteApproach");
    out.bruteTime     = jsonStr(j, "bruteTime");
    out.bruteSpace    = jsonStr(j, "bruteSpace");
}

void AppBridge::parseOptimalApproach(const std::string& raw, PanelData& out)
{
    json j = safeParse(raw); if (j.empty()) return;
    out.optimalApproach = jsonStr(j, "optimalApproach");
    out.optimalTime     = jsonStr(j, "optimalTime");
    out.optimalSpace    = jsonStr(j, "optimalSpace");
}

void AppBridge::parseSolveJson(const std::string& raw, PanelData& out)
{
    json j = safeParse(raw); if (j.empty()) return;
    out.optimalCode     = jsonStr(j, "code");
    out.optimalApproach = jsonStr(j, "approach");
    out.optimalTime     = jsonStr(j, "time");
    out.optimalSpace    = jsonStr(j, "space");
    out.paradigm        = jsonStr(j, "paradigm");
    out.recursion       = jsonStr(j, "recursion");
    out.stable          = jsonStr(j, "stable");
    out.inPlace         = jsonStr(j, "inPlace");
    out.uniquenessScore = jsonInt(j, "uniqueness");
    if (j.contains("radar") && j["radar"].is_object()) {
        auto& r = j["radar"];
        out.radarTime    = jsonInt(r, "time");
        out.radarSpace   = jsonInt(r, "space");
        out.radarClarity = jsonInt(r, "clarity");
        out.radarOptimal = jsonInt(r, "optimal");
        out.radarEdges   = jsonInt(r, "edges");
        out.radarScale   = jsonInt(r, "scale");
    }
    if (j.contains("edgeCases") && j["edgeCases"].is_array()) {
        for (auto& ec : j["edgeCases"]) {
            PanelData::EdgeCaseEntry e;
            e.caseDesc = jsonStr(ec, "case");
            e.example  = jsonStr(ec, "example");
            e.reason   = jsonStr(ec, "reason");
            e.present  = true;
            e.critical = e.reason.find("overflow") != std::string::npos
                      || e.reason.find("empty")    != std::string::npos;
            out.edgeCases.push_back(e);
        }
    }
}

void AppBridge::parseBruteCodeJson(const std::string& raw, PanelData& out)
{
    json j = safeParse(raw); if (j.empty()) return;
    out.bruteCode      = jsonStr(j, "code");
    out.bruteApproach  = jsonStr(j, "approach");
    out.bruteTime      = jsonStr(j, "time");
    out.bruteSpace     = jsonStr(j, "space");
    out.paradigm       = jsonStr(j, "paradigm");
    out.recursion      = jsonStr(j, "recursion");
    out.stable         = jsonStr(j, "stable");
    out.inPlace        = jsonStr(j, "inPlace");
    out.uniquenessScore = jsonInt(j, "uniqueness");
    if (j.contains("radar") && j["radar"].is_object()) {
        auto& r = j["radar"];
        out.radarTime    = jsonInt(r, "time");
        out.radarSpace   = jsonInt(r, "space");
        out.radarClarity = jsonInt(r, "clarity");
        out.radarOptimal = jsonInt(r, "optimal");
        out.radarEdges   = jsonInt(r, "edges");
        out.radarScale   = jsonInt(r, "scale");
    }
    if (j.contains("edgeCases") && j["edgeCases"].is_array()) {
        for (auto& ec : j["edgeCases"]) {
            PanelData::EdgeCaseEntry e;
            e.caseDesc = jsonStr(ec, "case");
            e.example  = jsonStr(ec, "example");
            e.reason   = jsonStr(ec, "reason");
            e.present  = true;
            out.edgeCases.push_back(e);
        }
    }
}

void AppBridge::parseOptimalCodeJson(const std::string& raw, PanelData& out)
{
    json j = safeParse(raw); if (j.empty()) return;
    out.optimalCode     = jsonStr(j, "code");
    out.optimalApproach = jsonStr(j, "approach");
    out.optimalTime     = jsonStr(j, "time");
    out.optimalSpace    = jsonStr(j, "space");
    out.paradigm        = jsonStr(j, "paradigm");
    out.recursion       = jsonStr(j, "recursion");
    out.stable          = jsonStr(j, "stable");
    out.inPlace         = jsonStr(j, "inPlace");
    out.uniquenessScore = jsonInt(j, "uniqueness");
    if (j.contains("radar") && j["radar"].is_object()) {
        auto& r = j["radar"];
        out.radarTime    = jsonInt(r, "time");
        out.radarSpace   = jsonInt(r, "space");
        out.radarClarity = jsonInt(r, "clarity");
        out.radarOptimal = jsonInt(r, "optimal");
        out.radarEdges   = jsonInt(r, "edges");
        out.radarScale   = jsonInt(r, "scale");
    }
    if (j.contains("edgeCases") && j["edgeCases"].is_array()) {
        for (auto& ec : j["edgeCases"]) {
            PanelData::EdgeCaseEntry e;
            e.caseDesc = jsonStr(ec, "case");
            e.example  = jsonStr(ec, "example");
            e.reason   = jsonStr(ec, "reason");
            e.present  = true;
            out.edgeCases.push_back(e);
        }
    }
}

void AppBridge::parseComplexityJson(const std::string& raw, PanelData& out)
{
    json j = safeParse(raw); if (j.empty()) return;
    out.timeComplexity   = jsonStr(j, "timeComplexity");
    out.timeExplanation  = jsonStr(j, "timeExplanation");
    out.spaceComplexity  = jsonStr(j, "spaceComplexity");
    out.spaceExplanation = jsonStr(j, "spaceExplanation");
    out.paradigm         = jsonStr(j, "paradigm");
    out.recursion        = jsonStr(j, "recursion");
    out.stable           = jsonStr(j, "stable");
    out.inPlace          = jsonStr(j, "inPlace");
}

void AppBridge::parseTimeComplexity(const std::string& raw, PanelData& out)
{
    json j = safeParse(raw); if (j.empty()) return;
    out.timeComplexity  = jsonStr(j, "timeComplexity");
    out.timeExplanation = jsonStr(j, "timeExplanation");
}

void AppBridge::parseSpaceComplexity(const std::string& raw, PanelData& out)
{
    json j = safeParse(raw); if (j.empty()) return;
    out.spaceComplexity  = jsonStr(j, "spaceComplexity");
    out.spaceExplanation = jsonStr(j, "spaceExplanation");
}

void AppBridge::parseEdgeCasesJson(const std::string& raw, PanelData& out)
{
    json j = safeParse(raw); if (j.empty()) return;
    if (j.contains("edgeCases") && j["edgeCases"].is_array()) {
        for (auto& ec : j["edgeCases"]) {
            PanelData::EdgeCaseEntry e;
            e.caseDesc = jsonStr(ec, "case");
            e.example  = jsonStr(ec, "example");
            e.reason   = jsonStr(ec, "reason");
            e.present  = true;
            out.edgeCases.push_back(e);
        }
    }
}

void AppBridge::parseTestCasesJson(const std::string& raw, PanelData& out)
{
    json j = safeParse(raw); if (j.empty()) return;
    if (j.contains("testCases") && j["testCases"].is_array()) {
        for (auto& tc : j["testCases"]) {
            PanelData::TestCaseEntry e;
            e.input          = jsonStr(tc, "input");
            e.expectedOutput = jsonStr(tc, "output");
            e.explanation    = jsonStr(tc, "explanation");
            e.type           = jsonStr(tc, "type", "Normal");
            out.testCases.push_back(e);
        }
    }
}

void AppBridge::parseSkillClassify(const std::string& raw,
                                   std::string& diff, std::string& topic)
{
    json j = safeParse(raw); if (j.empty()) return;
    diff  = jsonStr(j, "suggestedDifficulty");
    topic = jsonStr(j, "suggestedTopic");
}