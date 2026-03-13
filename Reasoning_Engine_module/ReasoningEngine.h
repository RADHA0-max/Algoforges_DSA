#pragma once
#include <string>
#include "PromptContext.h"
#include "../State_Manager_module/StageDecision.h"
#include "../UserProfile_module/UserProfile.h"

class ReasoningEngine
{
private:

    // ── Prompt Length Limit ────────────────────────────────────
    static const int MAX_PROMPT_LENGTH = 20000;

    // ── Problem / Shared Section Builders ─────────────────────
    std::string getProblemSection(const PromptContext& ctx);
    std::string getSimilarProblemsSection(const PromptContext& ctx);
    std::string getCodeContextSection(const PromptContext& ctx);
    std::string getCoreInstruction();
    std::string getJsonHeader();

    // ── Skill-Level System Instruction ────────────────────────
    std::string getSkillInstruction(SkillLevel level);

    // ── Prompt Length Validation ──────────────────────────────
    std::string validatePromptLength(const std::string& prompt);

    // ── JSON Schema Strings ───────────────────────────────────
    std::string getExplainJsonInstruction();
    std::string getHintJsonInstruction(int hintLevel);

    std::string getBothApproachesJsonInstruction();
    std::string getBruteApproachJsonInstruction();
    std::string getOptimalApproachJsonInstruction();

    std::string getSolveJsonInstruction();
    std::string getBruteCodeJsonInstruction();
    std::string getOptimalCodeJsonInstruction();

    std::string getComplexityJsonInstruction();
    std::string getTimeComplexityJsonInstruction();
    std::string getSpaceComplexityJsonInstruction();

    std::string getEdgeCaseJsonInstruction();
    std::string getTestCaseJsonInstruction();

    // ── Skill Matrix JSON Schemas ─────────────────────────────
    std::string getSkillClassifyJsonInstruction();
    std::string getSkillUpdateJsonInstruction();

    // ── Single-Intent Prompt Builders ─────────────────────────
    std::string buildExplainPrompt          (const PromptContext& ctx);
    std::string buildHintPrompt             (const PromptContext& ctx);
    std::string buildBothApproachesPrompt   (const PromptContext& ctx);
    std::string buildBruteForceApproachPrompt(const PromptContext& ctx);
    std::string buildOptimalApproachPrompt  (const PromptContext& ctx);
    std::string buildSolvePrompt            (const PromptContext& ctx);
    std::string buildBruteForceCodePrompt   (const PromptContext& ctx);
    std::string buildOptimalCodePrompt      (const PromptContext& ctx);
    std::string buildComplexityPrompt       (const PromptContext& ctx);
    std::string buildTimeComplexityPrompt   (const PromptContext& ctx);
    std::string buildSpaceComplexityPrompt  (const PromptContext& ctx);
    std::string buildEdgeCasePrompt         (const PromptContext& ctx);
    std::string buildTestCasePrompt         (const PromptContext& ctx);

    // ── Skill Matrix Prompt Builders ──────────────────────────
    std::string buildSkillClassifyPrompt (const PromptContext& ctx);
    std::string buildSkillUpdatePrompt   (const PromptContext& ctx);

    // ── Multi-Intent Combined Prompt ──────────────────────────
    std::string buildCombinedPrompt(const PromptContext& ctx);

    // Helper: counts how many regular intent flags are active
    int countActiveFlags(const PromptContext& ctx);

public:
    ReasoningEngine() = default;

    // ── Main Entry Point ──────────────────────────────────────
    //   1. shouldClassifyProblem   → buildSkillClassifyPrompt
    //   2. shouldUpdateSkillMatrix → buildSkillUpdatePrompt
    //   3. 2+ flags active         → buildCombinedPrompt
    //   4. 1 flag active           → dedicated single builder
    //   5. 0 flags + mode string   → mode-string fallback
    //   6. complete fallback       → empty string
    std::string buildPrompt(const PromptContext& ctx);
};