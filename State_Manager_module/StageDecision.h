#pragma once
#include <string>
#include "StagesTypes.h"

struct StageDecision {
    Stage           stage;
    SolvingProgress progress;
    std::string     actionMessage;

    // ── LLM Control ───────────────────────────────────────────
    bool shouldCallLLM;

    // ── Approach Flags ────────────────────────────────────────
    bool shouldGiveBothApproaches;
    bool shouldGiveBruteApproach;
    bool shouldGiveOptimalApproach;

    // ── Code Flags ────────────────────────────────────────────
    bool shouldGiveSolve;
    bool shouldGiveBruteCode;
    bool shouldGiveOptimalCode;

    // ── Explain Flag ──────────────────────────────────────────
    bool shouldGiveExplanation;

    // ── Hint Flag ─────────────────────────────────────────────
    bool shouldGiveHint;

    // ── Complexity Flags ──────────────────────────────────────
    bool shouldGiveComplexity;
    bool shouldGiveTimeComplexity;
    bool shouldGiveSpaceComplexity;

    // ── Edge / Test Flags ─────────────────────────────────────
    bool shouldGiveEdgeCases;
    bool shouldGiveTestCases;

    // ── Similarity Flag ───────────────────────────────────────
    bool shouldGiveSimilar;

    // ── Skill Matrix Flags ────────────────────────────────────
    bool shouldClassifyProblem;
    bool shouldUpdateSkillMatrix;

    // ── Clarification Flag ───────────────────────────���────────
    bool shouldAskUser;

    // ── Hint Level ────────────────────────────────────────────
    int hintLevel;

    // FIX: Added shouldResetPanels flag — tells main.cpp/UI to clear
    //      all panels before writing new data. Prevents stale data from
    //      previous requests leaking into the current response.
    bool shouldResetPanels;

    StageDecision()
        : stage(Stage::Idle),
          progress(SolvingProgress::NotStarted),
          actionMessage(""),
          shouldCallLLM(false),
          shouldGiveBothApproaches(false),
          shouldGiveBruteApproach(false),
          shouldGiveOptimalApproach(false),
          shouldGiveSolve(false),
          shouldGiveBruteCode(false),
          shouldGiveOptimalCode(false),
          shouldGiveExplanation(false),
          shouldGiveHint(false),
          shouldGiveComplexity(false),
          shouldGiveTimeComplexity(false),
          shouldGiveSpaceComplexity(false),
          shouldGiveEdgeCases(false),
          shouldGiveTestCases(false),
          shouldGiveSimilar(false),
          shouldClassifyProblem(false),
          shouldUpdateSkillMatrix(false),
          shouldAskUser(false),
          hintLevel(0),
          shouldResetPanels(false)
    {}
};