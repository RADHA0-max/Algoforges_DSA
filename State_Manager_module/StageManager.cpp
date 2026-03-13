#include "StageManager.h"
#include <algorithm>
#include <iostream>

// ═══════════════════════════════════════════════════════════════════
// Constructor
// ═══════════════════════════════════════════════════════════════════

StageManager::StageManager()
{
    session = SessionContext();
}

// ═══════════════════════════════════════════════════════════════════
// Progress Advancement Helper
// ═══════════════════════════════════════════════════════════════════

// FIX: Enforces monotonic progress — OptimalSolved can never be
//      downgraded to BruteForceSolved regardless of intent order.
//      Multi-intent path calls this instead of direct assignment.
void StageManager::advanceProgress(SolvingProgress newProgress)
{
    if (progressRank(newProgress) > progressRank(session.solvingProgress))
        session.solvingProgress = newProgress;
}

// ═══════════════════════════════════════════════════════════════════
// Conflict Resolution Helper
// ═══════════════════════════════════════════════════════════════════

// FIX: Resolves contradictory intent combinations before applying them.
//      Without this, [Hint, Solve] would set both shouldGiveHint and
//      shouldGiveSolve — the LLM prompt would ask for a hint AND a full
//      solution simultaneously, producing confused output.
//
//      Rules:
//      - Solve/BruteCode/OptimalCode overrides Hint (answer > hint)
//      - Explain overrides Hint (explanation reveals approaches)
//      - If both BruteCode and OptimalCode present, keep both (valid combo)
//      - ComplexityAnalysis absorbs TimeComplexity and SpaceComplexity
std::vector<IntentType> StageManager::resolveConflicts(
    const std::vector<IntentType>& intents)
{
    std::vector<IntentType> resolved = intents;

    bool hasSolve = false;
    bool hasExplain = false;
    bool hasComplexity = false;

    for (const auto& intent : resolved)
    {
        if (intent == IntentType::Solve       ||
            intent == IntentType::BruteForceCode ||
            intent == IntentType::OptimalCode)
            hasSolve = true;

        if (intent == IntentType::Explain)
            hasExplain = true;

        if (intent == IntentType::ComplexityAnalysis)
            hasComplexity = true;
    }

    // Remove Hint if Solve or Explain is present — contradictory
    if (hasSolve || hasExplain)
    {
        resolved.erase(
            std::remove(resolved.begin(), resolved.end(), IntentType::Hint),
            resolved.end());
    }

    // Remove TimeComplexity/SpaceComplexity if ComplexityAnalysis is present — redundant
    if (hasComplexity)
    {
        resolved.erase(
            std::remove(resolved.begin(), resolved.end(), IntentType::TimeComplexity),
            resolved.end());
        resolved.erase(
            std::remove(resolved.begin(), resolved.end(), IntentType::SpaceComplexity),
            resolved.end());
    }

    return resolved;
}

// ═══════════════════════════════════════════════════════════════════
// Problem Paste Handler
// ═══════════════════════════════════════════════════════════════════

StageDecision StageManager::onProblemPasted(int                problemId,
                                             const std::string& problemTitle,
                                             const std::string& problemStatement)
{
    // Full session reset — clears ALL previous state
    session = SessionContext();

    session.currentProblemId        = problemId;
    session.currentProblemTitle     = problemTitle;
    session.currentProblemStatement = problemStatement;
    session.currentStage            = Stage::ProblemSelected;
    session.solvingProgress         = SolvingProgress::NotStarted;
    session.problemLoaded           = true;   // FIX: mark problem as loaded
    // similarityComputed stays false — set by markSimilarityComputed()

    StageDecision decision;
    decision.stage                 = Stage::ProblemSelected;
    decision.shouldCallLLM         = true;
    decision.shouldGiveSimilar     = true;
    decision.shouldClassifyProblem = true;
    decision.shouldResetPanels     = true;   // FIX: tell UI to clear all panels
    decision.actionMessage         = "ProblemPasted";

    return decision;
}

// ═══════════════════════════════════════════════════════════════════
// Session End
// ═══════════════════════════════════════════════════════════════════

StageDecision StageManager::onSessionEnd()
{
    StageDecision d;

    // FIX: Guard against calling onSessionEnd with no problem loaded.
    //      Without this, the LLM gets a skill update prompt with no topic,
    //      no intents, no problem — wastes an API call and returns garbage.
    if (!session.problemLoaded)
    {
        std::cerr << "[StageManager] onSessionEnd() called but no problem "
                     "was ever loaded — skipping skill matrix update.\n";
        d.shouldCallLLM = false;
        d.actionMessage = "SessionEnd_NoProblem";
        return d;
    }

    // FIX: Guard against double onSessionEnd() calls.
    //      Without this, the same intentChain is scored twice, applying
    //      scoreDelta to the user's skill matrix a second time.
    if (session.sessionEnded)
    {
        std::cerr << "[StageManager] onSessionEnd() called twice — "
                     "ignoring duplicate.\n";
        d.shouldCallLLM = false;
        d.actionMessage = "SessionEnd_Duplicate";
        return d;
    }

    // FIX: Guard against session end before skill matrix is confirmed.
    //      If the user never confirmed the topic, the skill update prompt
    //      has an empty topic — the LLM can't score into the right category.
    if (!session.skillMatrixConfirmed)
    {
        std::cerr << "[StageManager] WARNING: onSessionEnd() called but "
                     "skill matrix was never confirmed. Proceeding with "
                     "LLM-suggested values.\n";
        // Proceed anyway — suggestedDifficulty/suggestedTopic may still
        // have the LLM's initial classification values.
    }

    session.sessionEnded = true;

    d.stage                   = Stage::SkillMatrixMode;
    d.shouldCallLLM           = true;
    d.shouldUpdateSkillMatrix = true;
    d.actionMessage           = "SessionEnd";

    return d;
}

// ═══════════════════════════════════════════════════════════════════
// Single-Intent Handlers
// ═══════════════════════════════════════════════════════════════════

StageDecision StageManager::handleApproachIntent()
{
    StageDecision d;
    d.stage                    = Stage::ApproachMode;
    d.shouldCallLLM            = true;
    d.shouldGiveBothApproaches = true;
    d.shouldResetPanels        = true;   // FIX: reset panels before new data
    d.actionMessage            = "BothApproaches";

    session.currentStage = Stage::ApproachMode;

    // FIX: Update solvingProgress — user has seen approach-level content.
    //      Previously left unchanged, which could leave NotStarted even
    //      after the user explicitly asked for approaches.
    advanceProgress(SolvingProgress::BruteForceApproach);

    return d;
}

StageDecision StageManager::handleBruteApproachIntent()
{
    StageDecision d;
    d.stage                   = Stage::ApproachMode;
    d.shouldCallLLM           = true;
    d.shouldGiveBruteApproach = true;
    d.shouldResetPanels       = true;
    d.actionMessage           = "BruteApproach";

    session.currentStage = Stage::ApproachMode;
    advanceProgress(SolvingProgress::BruteForceApproach);

    return d;
}

StageDecision StageManager::handleOptimalApproachIntent()
{
    StageDecision d;
    d.stage                     = Stage::ApproachMode;
    d.shouldCallLLM             = true;
    d.shouldGiveOptimalApproach = true;
    d.shouldResetPanels         = true;
    d.actionMessage             = "OptimalApproach";

    session.currentStage = Stage::ApproachMode;
    advanceProgress(SolvingProgress::OptimalApproach);

    return d;
}

StageDecision StageManager::handleExplainIntent()
{
    StageDecision d;
    d.stage               = Stage::ExplainMode;
    d.shouldCallLLM       = true;
    d.shouldGiveExplanation = true;
    d.shouldResetPanels   = true;
    d.actionMessage       = "Explain";

    session.currentStage = Stage::ExplainMode;

    // FIX: Explain provides both brute and optimal approaches in the
    //      response, so the user has seen approach-level content.
    //      Previously left solvingProgress unchanged.
    advanceProgress(SolvingProgress::BruteForceApproach);

    return d;
}

StageDecision StageManager::handleHintIntent()
{
    StageDecision d;
    d.stage          = Stage::HintMode;
    d.shouldCallLLM  = true;
    d.shouldGiveHint = true;
    d.shouldResetPanels = true;
    d.actionMessage  = "Hint";

    // Capture current level into decision BEFORE incrementing
    d.hintLevel = session.hintLevel;

    // Now increment for next call
    session.hintLevel    = std::min(session.hintLevel + 1, 5);
    session.currentStage = Stage::HintMode;

    return d;
}

StageDecision StageManager::handleSolveIntent()
{
    StageDecision d;
    d.stage           = Stage::SolvingMode;
    d.shouldCallLLM   = true;
    d.shouldGiveSolve = true;
    d.shouldResetPanels = true;
    d.progress        = SolvingProgress::OptimalSolved;
    d.actionMessage   = "Solve";

    session.currentStage = Stage::SolvingMode;
    advanceProgress(SolvingProgress::OptimalSolved);

    return d;
}

StageDecision StageManager::handleBruteCodeIntent()
{
    StageDecision d;
    d.stage               = Stage::SolvingMode;
    d.shouldCallLLM       = true;
    d.shouldGiveBruteCode = true;
    d.shouldResetPanels   = true;
    d.progress            = SolvingProgress::BruteForceSolved;
    d.actionMessage       = "BruteCode";

    session.currentStage = Stage::SolvingMode;
    advanceProgress(SolvingProgress::BruteForceSolved);

    return d;
}

StageDecision StageManager::handleOptimalCodeIntent()
{
    StageDecision d;
    d.stage                 = Stage::SolvingMode;
    d.shouldCallLLM         = true;
    d.shouldGiveOptimalCode = true;
    d.shouldResetPanels     = true;
    d.progress              = SolvingProgress::OptimalSolved;
    d.actionMessage         = "OptimalCode";

    session.currentStage = Stage::SolvingMode;
    advanceProgress(SolvingProgress::OptimalSolved);

    return d;
}

StageDecision StageManager::handleComplexityIntent()
{
    StageDecision d;
    d.stage                = Stage::ComplexityMode;
    d.shouldCallLLM        = true;
    d.shouldGiveComplexity = true;
    d.shouldResetPanels    = true;
    d.actionMessage        = "Complexity";

    session.currentStage = Stage::ComplexityMode;

    return d;
}

StageDecision StageManager::handleTimeComplexityIntent()
{
    StageDecision d;
    d.stage                    = Stage::TimeComplexityMode;
    d.shouldCallLLM            = true;
    d.shouldGiveTimeComplexity = true;
    d.shouldResetPanels        = true;
    d.actionMessage            = "TimeComplexity";

    session.currentStage = Stage::TimeComplexityMode;

    return d;
}

StageDecision StageManager::handleSpaceComplexityIntent()
{
    StageDecision d;
    d.stage                     = Stage::SpaceComplexityMode;
    d.shouldCallLLM             = true;
    d.shouldGiveSpaceComplexity = true;
    d.shouldResetPanels         = true;
    d.actionMessage             = "SpaceComplexity";

    session.currentStage = Stage::SpaceComplexityMode;

    return d;
}

StageDecision StageManager::handleEdgeCaseIntent()
{
    StageDecision d;
    d.stage               = Stage::EdgeCaseMode;
    d.shouldCallLLM       = true;
    d.shouldGiveEdgeCases = true;
    d.shouldResetPanels   = true;
    d.actionMessage       = "EdgeCases";

    session.currentStage = Stage::EdgeCaseMode;

    return d;
}

StageDecision StageManager::handleTestCaseIntent()
{
    StageDecision d;
    d.stage               = Stage::TestCaseMode;
    d.shouldCallLLM       = true;
    d.shouldGiveTestCases = true;
    d.shouldResetPanels   = true;
    d.actionMessage       = "TestCases";

    session.currentStage = Stage::TestCaseMode;

    return d;
}

// ═══════════════════════════════════════════════════════════════════
// Apply Intent (multi-intent helper)
// ═══════════════════════════════════════════════════════════════════

void StageManager::applyIntent(IntentType intent, StageDecision& d)
{
    d.shouldCallLLM = true;

    switch (intent)
    {
        case IntentType::ApproachDiscussion:
            d.shouldGiveBothApproaches = true;
            advanceProgress(SolvingProgress::BruteForceApproach);
            break;

        case IntentType::BruteForceApproach:
            d.shouldGiveBruteApproach = true;
            advanceProgress(SolvingProgress::BruteForceApproach);
            break;

        case IntentType::OptimalApproach:
            d.shouldGiveOptimalApproach = true;
            advanceProgress(SolvingProgress::OptimalApproach);
            break;

        case IntentType::Explain:
            d.shouldGiveExplanation = true;
            advanceProgress(SolvingProgress::BruteForceApproach);
            break;

        case IntentType::Hint:
            d.shouldGiveHint  = true;
            d.hintLevel       = session.hintLevel;
            session.hintLevel = std::min(session.hintLevel + 1, 5);
            break;

        case IntentType::Solve:
            d.shouldGiveSolve = true;
            advanceProgress(SolvingProgress::OptimalSolved);
            break;

        case IntentType::BruteForceCode:
            d.shouldGiveBruteCode = true;
            advanceProgress(SolvingProgress::BruteForceSolved);
            break;

        case IntentType::OptimalCode:
            d.shouldGiveOptimalCode = true;
            advanceProgress(SolvingProgress::OptimalSolved);
            break;

        case IntentType::ComplexityAnalysis:
            d.shouldGiveComplexity = true;
            break;

        case IntentType::TimeComplexity:
            d.shouldGiveTimeComplexity = true;
            break;

        case IntentType::SpaceComplexity:
            d.shouldGiveSpaceComplexity = true;
            break;

        case IntentType::EdgeCaseCheck:
            d.shouldGiveEdgeCases = true;
            break;

        case IntentType::TestCaseRequest:
            d.shouldGiveTestCases = true;
            break;

        default:
            break;
    }
}

// ═══════════════════════════════════════════════════════════════════
// Process Intents — Main Entry Point
// ═══════════════════════════════════════════════════════════════════

StageDecision StageManager::processIntents(const std::vector<IntentType>& intents)
{
    // FIX: Guard against processing intents when no problem is loaded.
    //      Without this, the system fires an LLM call with an empty
    //      problem statement — wastes API call and returns nonsense.
    if (!session.problemLoaded)
    {
        std::cerr << "[StageManager] processIntents() called but no problem "
                     "is loaded. Asking user to paste a problem first.\n";
        StageDecision d;
        d.shouldAskUser = true;
        d.actionMessage = "NoProblemLoaded";
        return d;
    }

    // Append all intents to intentChain (accumulate, never overwrite)
    for (const auto& intent : intents)
        session.intentChain.push_back(intent);

    if (intents.empty())
    {
        StageDecision d;
        d.shouldAskUser = true;
        d.actionMessage = "Clarify";
        return d;
    }

    if (intents.size() == 1)
    {
        switch (intents[0])
        {
            case IntentType::ApproachDiscussion: return handleApproachIntent();
            case IntentType::BruteForceApproach: return handleBruteApproachIntent();
            case IntentType::OptimalApproach:    return handleOptimalApproachIntent();
            case IntentType::Explain:            return handleExplainIntent();
            case IntentType::Hint:               return handleHintIntent();
            case IntentType::Solve:              return handleSolveIntent();
            case IntentType::BruteForceCode:     return handleBruteCodeIntent();
            case IntentType::OptimalCode:        return handleOptimalCodeIntent();
            case IntentType::ComplexityAnalysis: return handleComplexityIntent();
            case IntentType::TimeComplexity:     return handleTimeComplexityIntent();
            case IntentType::SpaceComplexity:    return handleSpaceComplexityIntent();
            case IntentType::EdgeCaseCheck:      return handleEdgeCaseIntent();
            case IntentType::TestCaseRequest:    return handleTestCaseIntent();
            default:
            {
                StageDecision d;
                d.shouldAskUser = true;
                d.actionMessage = "Clarify";
                return d;
            }
        }
    }

    // ── Multi-intent path ─────────────────────────────────────

    // FIX: Resolve contradictory intents BEFORE applying them.
    //      e.g., [Hint, Solve] → Hint removed (Solve overrides).
    //      Without this, both shouldGiveHint and shouldGiveSolve are set,
    //      the LLM gets a prompt asking for a hint AND a full solution,
    //      and hintLevel is consumed even though the hint is never shown.
    std::vector<IntentType> resolved = resolveConflicts(intents);

    if (resolved.empty())
    {
        StageDecision d;
        d.shouldAskUser = true;
        d.actionMessage = "Clarify";
        return d;
    }

    // If conflict resolution reduced to single intent, use dedicated handler
    if (resolved.size() == 1)
    {
        switch (resolved[0])
        {
            case IntentType::ApproachDiscussion: return handleApproachIntent();
            case IntentType::BruteForceApproach: return handleBruteApproachIntent();
            case IntentType::OptimalApproach:    return handleOptimalApproachIntent();
            case IntentType::Explain:            return handleExplainIntent();
            case IntentType::Hint:               return handleHintIntent();
            case IntentType::Solve:              return handleSolveIntent();
            case IntentType::BruteForceCode:     return handleBruteCodeIntent();
            case IntentType::OptimalCode:        return handleOptimalCodeIntent();
            case IntentType::ComplexityAnalysis: return handleComplexityIntent();
            case IntentType::TimeComplexity:     return handleTimeComplexityIntent();
            case IntentType::SpaceComplexity:    return handleSpaceComplexityIntent();
            case IntentType::EdgeCaseCheck:      return handleEdgeCaseIntent();
            case IntentType::TestCaseRequest:    return handleTestCaseIntent();
            default:
            {
                StageDecision d;
                d.shouldAskUser = true;
                d.actionMessage = "Clarify";
                return d;
            }
        }
    }

    StageDecision d;
    d.shouldCallLLM    = true;
    d.shouldResetPanels = true;   // FIX: always reset panels on new request

    bool solve      = false;
    bool explain    = false;
    bool hint       = false;
    bool approach   = false;
    bool complexity = false;
    bool edgeOrTest = false;

    for (const auto& intent : resolved)
    {
        applyIntent(intent, d);

        if (intent == IntentType::Solve       ||
            intent == IntentType::BruteForceCode ||
            intent == IntentType::OptimalCode)
            solve = true;

        if (intent == IntentType::Explain)
            explain = true;

        if (intent == IntentType::Hint)
            hint = true;

        if (intent == IntentType::ApproachDiscussion ||
            intent == IntentType::BruteForceApproach  ||
            intent == IntentType::OptimalApproach)
            approach = true;

        if (intent == IntentType::ComplexityAnalysis ||
            intent == IntentType::TimeComplexity      ||
            intent == IntentType::SpaceComplexity)
            complexity = true;

        if (intent == IntentType::EdgeCaseCheck ||
            intent == IntentType::TestCaseRequest)
            edgeOrTest = true;
    }

    // Stage priority
    if      (solve)      d.stage = Stage::SolvingMode;
    else if (explain)    d.stage = Stage::ExplainMode;
    else if (approach)   d.stage = Stage::ApproachMode;
    else if (hint)       d.stage = Stage::HintMode;
    else if (complexity) d.stage = Stage::ComplexityMode;
    else if (edgeOrTest) d.stage = Stage::EdgeCaseMode;
    else                 d.stage = Stage::Idle;

    session.currentStage = d.stage;
    d.actionMessage = "MultiIntent";

    return d;
}

// ═══════════════════════════════════════════════════════════════════
// Skill Matrix
// ═══════════════════════════════════════════════════════════════════

void StageManager::confirmSkillMatrix(const std::string& difficulty,
                                       const std::string& topic)
{
    // FIX: Guard against double confirmation — log warning but still
    //      allow the override (user may legitimately want to change).
    if (session.skillMatrixConfirmed)
    {
        std::cerr << "[StageManager] WARNING: confirmSkillMatrix() called "
                     "again — overwriting previous values ("
                  << session.suggestedDifficulty << "/"
                  << session.suggestedTopic << " → "
                  << difficulty << "/" << topic << ").\n";
    }

    session.suggestedDifficulty  = difficulty;
    session.suggestedTopic       = topic;
    session.skillMatrixConfirmed = true;
}

// ═══════════════════════════════════════════════════════════════════
// Setters
// ═══════════════════════════════════════════════════════════════════

void StageManager::setCurrentProblem(int id, const std::string& title)
{
    session.currentProblemId    = id;
    session.currentProblemTitle = title;
}

void StageManager::setCurrentProblemStatement(const std::string& s)
{
    session.currentProblemStatement = s;
}

void StageManager::setUserCode(const std::string& code)
{
    session.userCode = code;
}

void StageManager::markSimilarityComputed()
{
    session.similarityComputed = true;
}

void StageManager::reset()
{
    session = SessionContext();
}

// ═══════════════════════════════════════════════════════════════════
// Getters
// ═══════════════════════════════════════════════════════════════════

Stage StageManager::getCurrentStage()
{
    return session.currentStage;
}

SolvingProgress StageManager::getSolvingProgress()
{
    return session.solvingProgress;
}

// FIX: Returns const reference — prevents external code from modifying
//      session state directly (e.g., resetting hintLevel, clearing
//      intentChain) and bypassing StageManager's guards.
const SessionContext& StageManager::getSession() const
{
    return session;
}

// FIX: Named explicitly to document that this is the mutable access path.
//      main.cpp needs mutable access to read/write codes for PromptContext.
//      If possible, replace with specific getters in the future.
SessionContext& StageManager::getSessionMutable()
{
    return session;
}

bool StageManager::hasProblemLoaded() const
{
    return session.problemLoaded;
}

std::string StageManager::getStageAsString()
{
    switch (session.currentStage)
    {
        case Stage::Idle:                return "Idle";
        case Stage::ProblemSelected:     return "ProblemSelected";
        case Stage::ApproachMode:        return "ApproachMode";
        case Stage::HintMode:            return "HintMode";
        case Stage::SolvingMode:         return "SolvingMode";
        case Stage::ExplainMode:         return "ExplainMode";
        case Stage::ComplexityMode:      return "ComplexityMode";
        case Stage::TimeComplexityMode:  return "TimeComplexityMode";
        case Stage::SpaceComplexityMode: return "SpaceComplexityMode";
        case Stage::EdgeCaseMode:        return "EdgeCaseMode";
        case Stage::TestCaseMode:        return "TestCaseMode";
        case Stage::SkillMatrixMode:     return "SkillMatrixMode";
        default:                          return "Unknown";
    }
}

std::string StageManager::getProgressAsString()
{
    switch (session.solvingProgress)
    {
        case SolvingProgress::NotStarted:         return "NotStarted";
        case SolvingProgress::BruteForceApproach: return "BruteForceApproach";
        case SolvingProgress::BruteForceHinted:   return "BruteForceHinted";
        case SolvingProgress::BruteForceSolved:   return "BruteForceSolved";
        case SolvingProgress::BetterApproach:     return "BetterApproach";
        case SolvingProgress::BetterHinted:       return "BetterHinted";
        case SolvingProgress::BetterSolved:       return "BetterSolved";
        case SolvingProgress::OptimalApproach:    return "OptimalApproach";
        case SolvingProgress::OptimalHinted:      return "OptimalHinted";
        case SolvingProgress::OptimalSolved:      return "OptimalSolved";
        default:                                   return "Unknown";
    }
}