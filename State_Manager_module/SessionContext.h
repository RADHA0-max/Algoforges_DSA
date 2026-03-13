#pragma once
#include <string>
#include <vector>
#include "StagesTypes.h"
#include "../IntentEngine_module/IntentType.h"

struct SessionContext {

    // ── Problem Info ──────────────────────────────────────────
    int         currentProblemId;
    std::string currentProblemTitle;
    std::string currentProblemStatement;

    // ── Stage Tracking ────────────────────────────────────────
    Stage           currentStage;
    SolvingProgress solvingProgress;

    // ── Session Data ──────────────────────────────────────────
    int         hintLevel;
    std::string userCode;

    // Accumulates ALL intents fired this session (never overwritten).
    std::vector<IntentType> intentChain;

    // ── Similarity State ─────��────────────────────────────────
    bool similarityComputed;

    // ── Skill Matrix State ────────────────────────────────────
    std::string suggestedDifficulty;
    std::string suggestedTopic;
    bool        skillMatrixConfirmed;

    // FIX: Track whether session has ended to prevent double onSessionEnd()
    bool sessionEnded;

    // FIX: Track whether a problem has been loaded — prevents LLM calls
    //      with empty problem statements.
    bool problemLoaded;

    SessionContext()
        : currentProblemId(-1),
          currentProblemTitle(""),
          currentProblemStatement(""),
          currentStage(Stage::Idle),
          solvingProgress(SolvingProgress::NotStarted),
          hintLevel(0),
          userCode(""),
          similarityComputed(false),
          suggestedDifficulty(""),
          suggestedTopic(""),
          skillMatrixConfirmed(false),
          sessionEnded(false),
          problemLoaded(false)
    {}
};