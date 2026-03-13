#pragma once
#include <string>
#include <vector>
#include "../State_Manager_module/StageDecision.h"
#include "../UserProfile_module/UserProfile.h"

// ─────────────────────────────────────────────────────────────────
// Holds everything the ReasoningEngine needs to build a prompt.
// Populated by main.cpp's buildPromptContext() before every LLM call.
// ─────────────────────────────────────────────────────────────────

struct PromptContext {

    // ── Mode (legacy fallback — flags are the primary routing signal) ──
    std::string mode;

    // ── Intent Flags ──────────────────────────────────────────────────
    bool shouldGiveBothApproaches;
    bool shouldGiveBruteApproach;
    bool shouldGiveOptimalApproach;
    bool shouldGiveBruteCode;
    bool shouldGiveOptimalCode;
    bool shouldGiveSolve;
    bool shouldGiveExplanation;
    bool shouldGiveHint;
    bool shouldGiveComplexity;
    bool shouldGiveTimeComplexity;
    bool shouldGiveSpaceComplexity;
    bool shouldGiveEdgeCases;
    bool shouldGiveTestCases;
    bool shouldGiveSimilar;

    // ── Skill Matrix Flags ────────────────────────────────────────────
    bool shouldClassifyProblem;
    bool shouldUpdateSkillMatrix;

    // ── Intent Chain (for skill matrix scoring on session end) ────────
    std::vector<std::string> intentChain;

    // ── User Profile ──────────────────────────────────────────────────
    SkillLevel               skillLevel;
    std::vector<std::string> weakAreas;
    int                      recommendedHintLimit;

    int hintLevel;

    // ── Problem Info ──────────────────────────────────────────────────
    int         problemId;
    std::string problemTitle;
    std::string problemStatement;
    std::string problemDescription;
    std::string difficulty;
    std::vector<std::string> topics;
    std::string examples;
    std::string constraints;

    // ── Similar Problems ──────────────────────────────────────────────
    std::vector<std::string> similarProblems;

    // ── Skill Classification Result ───────────────────────────────────
    std::string suggestedDifficulty;
    std::string suggestedTopic;

    // ── User Code (for analysis requests) ────────────────────────────
    std::string userCode;

    // ── Generated Code Memory ─────────────────────────────────────────
    std::string bruteCode;
    std::string optimalCode;

    // ── Constructor ───────────────────────────────────────────────────
    PromptContext()
        : mode(""),
          shouldGiveBothApproaches(false),
          shouldGiveBruteApproach(false),
          shouldGiveOptimalApproach(false),
          shouldGiveBruteCode(false),
          shouldGiveOptimalCode(false),
          shouldGiveSolve(false),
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
          skillLevel(SkillLevel::Beginner),
          recommendedHintLimit(3),
          hintLevel(0),
          problemId(-1),
          problemTitle(""),
          problemStatement(""),
          problemDescription(""),
          difficulty(""),
          examples(""),
          constraints(""),
          userCode(""),
          bruteCode(""),
          optimalCode(""),
          suggestedDifficulty(""),
          suggestedTopic("")
    {}
};