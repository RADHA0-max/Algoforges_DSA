#pragma once
#include <vector>
#include <string>
#include "StagesTypes.h"
#include "SessionContext.h"
#include "StageDecision.h"
#include "../IntentEngine_module/IntentType.h"

class StageManager
{
private:
    SessionContext session;

    // ── Intent Handlers (single-intent) ───────────────────────
    StageDecision handleApproachIntent();
    StageDecision handleBruteApproachIntent();
    StageDecision handleOptimalApproachIntent();
    StageDecision handleHintIntent();
    StageDecision handleExplainIntent();
    StageDecision handleSolveIntent();
    StageDecision handleBruteCodeIntent();
    StageDecision handleOptimalCodeIntent();
    StageDecision handleComplexityIntent();
    StageDecision handleTimeComplexityIntent();
    StageDecision handleSpaceComplexityIntent();
    StageDecision handleEdgeCaseIntent();
    StageDecision handleTestCaseIntent();

    // ── Multi-Intent Helpers ──────────────────────────────────
    void applyIntent(IntentType intent, StageDecision& decision);

    // FIX: Resolves contradictory intents before applying them.
    //      e.g., [Hint, Solve] → removes Hint (Solve overrides it).
    std::vector<IntentType> resolveConflicts(const std::vector<IntentType>& intents);

    // FIX: Updates solvingProgress only if the new value is higher than current.
    //      Prevents OptimalSolved from being downgraded to BruteForceSolved
    //      when multi-intent vector ordering changes.
    void advanceProgress(SolvingProgress newProgress);

public:
    StageManager();

    // ── Main Entry Point ──────────────────────────────────────
    StageDecision processIntents(const std::vector<IntentType>& intents);

    // ── Problem Paste ─────────────────────────────────────────
    StageDecision onProblemPasted(int problemId,
                                  const std::string& problemTitle,
                                  const std::string& problemStatement);

    // ── Session End ───────────────────────────────────────────
    StageDecision onSessionEnd();

    // ── Setters ───────────────────────────────────────────────
    void setCurrentProblem(int id, const std::string& title);
    void setCurrentProblemStatement(const std::string& statement);
    void setUserCode(const std::string& code);
    void confirmSkillMatrix(const std::string& difficulty, const std::string& topic);
    void markSimilarityComputed();
    void reset();

    // ── Getters ───────────────────────────────────────────────
    Stage           getCurrentStage();
    SolvingProgress getSolvingProgress();

    // FIX: Returns const reference — prevents external code from
    //      bypassing StageManager guards by modifying session directly.
    const SessionContext& getSession() const;

    // FIX: Returns mutable reference ONLY for main.cpp to read codes
    //      for PromptContext building. Named explicitly to document intent.
    SessionContext& getSessionMutable();

    std::string getStageAsString();
    std::string getProgressAsString();

    // FIX: Exposes whether a problem is loaded — lets main.cpp guard
    //      against firing processIntents before a problem is pasted.
    bool hasProblemLoaded() const;
};