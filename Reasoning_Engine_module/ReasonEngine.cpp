#include "ReasoningEngine.h"
#include <sstream>
#include <iostream>

// ═══════════════════════════════════════════════════════════════════
// Prompt Length Validation
// ═══════════════════════════════════════════════════════════════════

std::string ReasoningEngine::validatePromptLength(const std::string& prompt)
{
    if ((int)prompt.size() <= MAX_PROMPT_LENGTH)
        return prompt;

    std::cerr << "[ReasoningEngine] WARNING: Prompt length "
              << prompt.size() << " exceeds limit "
              << MAX_PROMPT_LENGTH << " — truncating.\n";

    std::string truncated = prompt.substr(0, MAX_PROMPT_LENGTH - 200);
    truncated += "\n\n[NOTE: The prompt was truncated due to length limits. "
                 "Work with the information provided above.]\n";
    return truncated;
}

// ═══════════════════════════════════════════════════════════════════
// Shared Section Builders
// ═══════════════════════════════════════════════════════════════════

std::string ReasoningEngine::getProblemSection(const PromptContext& ctx)
{
    std::stringstream ss;

    ss << "=== PROBLEM ===\n";
    ss << "Title: " << ctx.problemTitle << "\n\n";

    if (!ctx.difficulty.empty())
        ss << "Difficulty: " << ctx.difficulty << "\n\n";

    ss << "Problem Statement:\n" << ctx.problemStatement << "\n\n";

    if (!ctx.problemDescription.empty())
        ss << "Additional Description:\n" << ctx.problemDescription << "\n\n";

    if (!ctx.constraints.empty())
        ss << "Constraints:\n" << ctx.constraints << "\n\n";

    if (!ctx.examples.empty())
        ss << "Examples:\n" << ctx.examples << "\n\n";

    return ss.str();
}

std::string ReasoningEngine::getSimilarProblemsSection(const PromptContext& ctx)
{
    if (ctx.similarProblems.empty()) return "";

    std::stringstream ss;
    ss << "=== SIMILAR PROBLEMS (for reference only) ===\n";
    for (const auto& p : ctx.similarProblems)
        ss << "- " << p << "\n";
    ss << "\n";
    return ss.str();
}

std::string ReasoningEngine::getCodeContextSection(const PromptContext& ctx)
{
    std::stringstream ss;

    if (!ctx.userCode.empty())
    {
        ss << "=== USER'S CODE ===\n";
        ss << ctx.userCode << "\n\n";
    }
    else if (!ctx.optimalCode.empty())
    {
        ss << "=== GENERATED OPTIMAL CODE ===\n";
        ss << ctx.optimalCode << "\n\n";
    }
    else if (!ctx.bruteCode.empty())
    {
        ss << "=== GENERATED BRUTE CODE ===\n";
        ss << ctx.bruteCode << "\n\n";
    }

    return ss.str();
}

std::string ReasoningEngine::getCoreInstruction()
{
    return
        "You are an expert Data Structures and Algorithms assistant.\n\n"
        "Follow these rules strictly:\n"
        "1. First understand the problem fully.\n"
        "2. Identify the brute force approach and its complexity.\n"
        "3. Analyze the constraints carefully.\n"
        "4. Derive the optimal algorithm — it MUST be asymptotically "
           "faster than brute force.\n"
        "5. Reject any solution that violates the given constraints.\n"
        "6. Always justify your time and space complexity claims.\n"
        "7. Be deterministic and precise. Do NOT invent algorithms.\n\n";
}

// FIX: Explicitly tells LLM to NOT wrap JSON in markdown code fences.
std::string ReasoningEngine::getJsonHeader()
{
    return
        "CRITICAL: Return output ONLY as raw valid JSON.\n"
        "Do NOT wrap the JSON in markdown code fences (``` or ```json).\n"
        "Do NOT include any text, explanation, or commentary before or after the JSON.\n"
        "Start your response with { and end with }.\n\n";
}

std::string ReasoningEngine::getSkillInstruction(SkillLevel level)
{
    switch (level)
    {
        case SkillLevel::Master:
            return "The user is an advanced programmer. Be concise and technical. "
                   "Skip basic explanations.\n\n";
        case SkillLevel::Intermediate:
            return "The user has intermediate knowledge. Give clear explanations "
                   "with moderate detail.\n\n";
        case SkillLevel::Beginner:
        default:
            return "The user is a beginner. Explain thoroughly, use simple language, "
                   "and walk through the reasoning step by step.\n\n";
    }
}

// ═══════════════════════════════════════════════════════════════════
// JSON Schema Strings
// ═══════════════════════════════════════════════════════════════════

std::string ReasoningEngine::getExplainJsonInstruction()
{
    return
        "Return this exact JSON structure filled in:\n"
        "{\n"
        "  \"problemExplanation\": \"\",\n"
        "  \"bruteApproach\": \"\",\n"
        "  \"bruteTime\": \"\",\n"
        "  \"bruteSpace\": \"\",\n"
        "  \"optimalApproach\": \"\",\n"
        "  \"optimalTime\": \"\",\n"
        "  \"optimalSpace\": \"\",\n"
        "  \"whyBruteLags\": \"\"\n"
        "}\n";
}

std::string ReasoningEngine::getHintJsonInstruction(int hintLevel)
{
    std::stringstream ss;

    ss << "The user is on hint level " << hintLevel << " (0=first hint, 5=max).\n";

    if (hintLevel <= 1)
        ss << "Give only a very subtle nudge. Do NOT reveal the data structure or algorithm.\n\n";
    else if (hintLevel <= 3)
        ss << "You may hint at the data structure category. Do NOT reveal the full approach.\n\n";
    else
        ss << "Give a stronger hint. You may suggest the algorithm family but NOT the full solution.\n\n";

    ss <<
        "Return this exact JSON structure filled in:\n"
        "{\n"
        "  \"bruteHint\": {\n"
        "    \"dataStructures\": \"\",\n"
        "    \"timeComplexityHint\": \"\",\n"
        "    \"nudge\": \"\"\n"
        "  },\n"
        "  \"optimalHint\": {\n"
        "    \"dataStructures\": \"\",\n"
        "    \"timeComplexityHint\": \"\",\n"
        "    \"nudge\": \"\"\n"
        "  }\n"
        "}\n";

    return ss.str();
}

std::string ReasoningEngine::getBothApproachesJsonInstruction()
{
    return
        "Provide BOTH the brute force AND optimal approaches.\n"
        "The brute force MUST be less efficient than the optimal.\n"
        "They MUST differ in time or space complexity.\n\n"
        "Return this exact JSON structure filled in:\n"
        "{\n"
        "  \"bruteApproach\": \"\",\n"
        "  \"bruteTime\": \"\",\n"
        "  \"bruteSpace\": \"\",\n"
        "  \"optimalApproach\": \"\",\n"
        "  \"optimalTime\": \"\",\n"
        "  \"optimalSpace\": \"\"\n"
        "}\n";
}

std::string ReasoningEngine::getBruteApproachJsonInstruction()
{
    return
        "The user asked for the BRUTE FORCE approach only.\n"
        "This MUST be the naive, less efficient approach.\n"
        "Do NOT provide the optimal approach.\n"
        "Do NOT give the most efficient solution — give the straightforward naive one.\n\n"
        "Return this exact JSON structure filled in:\n"
        "{\n"
        "  \"bruteApproach\": \"\",\n"
        "  \"bruteTime\": \"\",\n"
        "  \"bruteSpace\": \"\"\n"
        "}\n";
}

std::string ReasoningEngine::getOptimalApproachJsonInstruction()
{
    return
        "The user asked for the OPTIMAL approach only.\n"
        "This MUST be the most efficient known algorithm.\n"
        "Do NOT describe the brute force approach.\n\n"
        "Return this exact JSON structure filled in:\n"
        "{\n"
        "  \"optimalApproach\": \"\",\n"
        "  \"optimalTime\": \"\",\n"
        "  \"optimalSpace\": \"\"\n"
        "}\n";
}

std::string ReasoningEngine::getSolveJsonInstruction()
{
    return
        "Generate the OPTIMAL solution code — the MOST EFFICIENT approach.\n"
        "This must be the best known algorithm with the best time and space complexity.\n"
        "Do NOT provide the brute force solution. Only the optimal.\n\n"
        "Return this exact JSON structure filled in:\n"
        "{\n"
        "  \"code\": \"\",\n"
        "  \"approach\": \"\",\n"
        "  \"time\": \"\",\n"
        "  \"space\": \"\",\n"
        "  \"paradigm\": \"\",\n"
        "  \"recursion\": \"yes or no\",\n"
        "  \"stable\": \"yes or no or N/A\",\n"
        "  \"inPlace\": \"yes or no\",\n"
        "  \"uniqueness\": 0,\n"
        "  \"radar\": {\n"
        "    \"time\": 0,\n"
        "    \"space\": 0,\n"
        "    \"clarity\": 0,\n"
        "    \"optimal\": 0,\n"
        "    \"edges\": 0,\n"
        "    \"scale\": 0\n"
        "  },\n"
        "  \"edgeCases\": []\n"
        "}\n\n"
        "IMPORTANT — Fill these fields with ACTUAL values, NOT zeros:\n"
        "- uniqueness: integer 1-100. How  much palgarism free is this solution?\n"
        "  10-30 = very common textbook solution (e.g., two sum with hash map)\n"
        "  30-50 = standard but requires some insight\n"
        "  50-70 = moderately unique approach\n"
        "  70-90 = creative or non-obvious technique\n"
        "  90-100 = highly novel approach\n"
        "  NEVER return 0. Minimum is 10.\n\n"
        "- radar values: integers 1-100. Rate the solution quality:\n"
        "  time: how good is the time complexity (100 = best possible)\n"
        "  space: how good is the space complexity (100 = O(1))\n"
        "  clarity: how readable/clean is the code (100 = very clear)\n"
        "  optimal: is this the best known approach (100 = yes)\n"
        "  edges: how well does it handle edge cases (100 = handles all)\n"
        "  scale: how well does it scale to large inputs (100 = excellent)\n"
        "  NEVER return all zeros. Each value must be between 10-100.\n\n"
        "- edgeCases: include at least 3 edge cases.\n"
        "  Each: {\"case\": \"\", \"example\": \"\", \"reason\": \"\"}.\n";
}

std::string ReasoningEngine::getBruteCodeJsonInstruction()
{
    return
        "Generate the BRUTE FORCE solution code.\n"
        "This MUST be the naive, straightforward, LESS EFFICIENT approach.\n"
        "It MUST differ from the optimal solution in either time or space complexity.\n"
        "Rules for brute force:\n"
        "- If the optimal uses a hash map → brute force MUST use nested loops.\n"
        "- If the optimal uses iteration with O(1) space → brute force MUST use recursion with O(n) stack space.\n"
        "- If the optimal uses two pointers → brute force MUST use extra array/list storage.\n"
        "- If the optimal uses binary search O(log n) → brute force MUST use linear scan O(n).\n"
        "- If the optimal is O(n) → brute force MUST be O(n^2) or use O(n) extra space.\n"
        "The brute force MUST have strictly worse time OR space complexity than optimal.\n"
        "Do NOT return the optimal solution disguised as brute force.\n"
        "Do NOT return the same code as optimal with different variable names.\n\n"
        "Return this exact JSON structure filled in:\n"
        "{\n"
        "  \"code\": \"\",\n"
        "  \"approach\": \"\",\n"
        "  \"time\": \"\",\n"
        "  \"space\": \"\",\n"
        "  \"paradigm\": \"\",\n"
        "  \"recursion\": \"yes or no\",\n"
        "  \"stable\": \"yes or no or N/A\",\n"
        "  \"inPlace\": \"yes or no\",\n"
        "  \"uniqueness\": 0,\n"
        "  \"radar\": {\n"
        "    \"time\": 0,\n"
        "    \"space\": 0,\n"
        "    \"clarity\": 0,\n"
        "    \"optimal\": 0,\n"
        "    \"edges\": 0,\n"
        "    \"scale\": 0\n"
        "  },\n"
        "  \"edgeCases\": []\n"
        "}\n\n"
        "IMPORTANT — Fill these fields with ACTUAL values, NOT zeros:\n"
        "- uniqueness: integer 1-100. How much palgarism free is this solution?\n"
        "  10-30 = very common naive approach (e.g., nested loops)\n"
        "  30-50 = standard brute force with some structure\n"
        "  50-70 = less obvious brute force\n"
        "  NEVER return 0. Minimum is 10.\n\n"
        "- radar values: integers 1-100. Rate the brute force solution:\n"
        "  time: how good is the time complexity (brute force is usually 20-40)\n"
        "  space: how good is the space complexity (100 = O(1))\n"
        "  clarity: how readable/clean is the code (brute is usually 70-90)\n"
        "  optimal: is this the best approach (brute force = 10-30)\n"
        "  edges: how well does it handle edge cases (50-80 typical)\n"
        "  scale: how well does it scale (brute force = 10-30)\n"
          "- edgeCases: You MUST include at least 3 edge cases. Do NOT leave as empty [].\n"
        "  Each edge case: {\"case\": \"\", \"example\": \"\", \"reason\": \"\"}.\n"
        "  Examples of edge cases: empty array, single element, all negatives,\n"
        "  all same values, very large input, minimum/maximum values.\n";
        "  NEVER return all zeros. Each value must be between 10-100.\n\n";
}
std::string ReasoningEngine::getOptimalCodeJsonInstruction()
{
    return
        "Generate the OPTIMAL solution code — the MOST EFFICIENT approach possible.\n"
        "This MUST be the best known algorithm for this problem.\n"
        "Rules for optimal:\n"
        "- Use the best possible time complexity for this problem.\n"
        "- Use the minimum possible space complexity.\n"
        "- If a hash map gives O(n) vs nested loops O(n^2) → use hash map.\n"
        "- If iteration gives O(1) space vs recursion O(n) space → use iteration.\n"
        "- If two pointers gives O(1) space → use two pointers.\n"
        "- If binary search gives O(log n) → use binary search.\n"
        "The optimal MUST have strictly better time OR space complexity than brute force.\n"
        "Do NOT return the brute force solution as optimal.\n\n"
        "Return this exact JSON structure filled in:\n"
        "{\n"
        "  \"code\": \"\",\n"
        "  \"approach\": \"\",\n"
        "  \"time\": \"\",\n"
        "  \"space\": \"\",\n"
        "  \"paradigm\": \"\",\n"
        "  \"recursion\": \"yes or no\",\n"
        "  \"stable\": \"yes or no or N/A\",\n"
        "  \"inPlace\": \"yes or no\",\n"
        "  \"uniqueness\": 0,\n"
        "  \"radar\": {\n"
        "    \"time\": 0,\n"
        "    \"space\": 0,\n"
        "    \"clarity\": 0,\n"
        "    \"optimal\": 0,\n"
        "    \"edges\": 0,\n"
        "    \"scale\": 0\n"
        "  },\n"
        "  \"edgeCases\": []\n"
        "}\n\n"
        "IMPORTANT — Fill these fields with ACTUAL values, NOT zeros:\n"
        "- uniqueness: integer 1-100. How much palgarism is this solution?\n"
        "  10-30 = very common textbook solution\n"
        "  30-50 = standard but requires insight\n"
        "  50-70 = moderately unique approach\n"
        "  70-90 = creative or non-obvious technique\n"
        "  90-100 = highly novel approach\n"
        "  NEVER return 0. Minimum is 10.\n\n"
        "- radar values: integers 1-100. Rate the optimal solution:\n"
        "  time: how good is the time complexity (optimal is usually 80-100)\n"
        "  space: how good is the space complexity (100 = O(1))\n"
        "  clarity: how readable/clean is the code (60-90 typical)\n"
        "  optimal: is this the best approach (optimal = 90-100)\n"
        "  edges: how well does it handle edge cases (70-95 typical)\n"
        "  scale: how well does it scale (optimal = 80-100)\n"
         "- edgeCases: You MUST include at least 3 edge cases. Do NOT leave as empty [].\n"
        "  Each edge case: {\"case\": \"\", \"example\": \"\", \"reason\": \"\"}.\n"
        "  Examples of edge cases: empty array, single element, all negatives,\n"
        "  all same values, very large input, minimum/maximum values.\n";
        "  NEVER return all zeros. Each value must be between 10-100.\n\n";
}

std::string ReasoningEngine::getComplexityJsonInstruction()
{
    return
        "Return this exact JSON structure filled in:\n"
        "{\n"
        "  \"timeComplexity\": \"\",\n"
        "  \"timeExplanation\": \"\",\n"
        "  \"spaceComplexity\": \"\",\n"
        "  \"spaceExplanation\": \"\",\n"
        "  \"paradigm\": \"\",\n"
        "  \"recursion\": \"yes or no or N/A\",\n"
        "  \"stable\": \"yes or no \",\n"
        "  \"inPlace\": \"yes or no\"\n"
        "}\n";
}

std::string ReasoningEngine::getTimeComplexityJsonInstruction()
{
    return
        "The user asked for TIME COMPLEXITY only. Do NOT provide space complexity.\n\n"
        "Return this exact JSON structure filled in:\n"
        "{\n"
        "  \"timeComplexity\": \"\",\n"
        "  \"timeExplanation\": \"\"\n"
        "}\n";
}

std::string ReasoningEngine::getSpaceComplexityJsonInstruction()
{
    return
        "The user asked for SPACE COMPLEXITY only. Do NOT provide time complexity.\n\n"
        "Return this exact JSON structure filled in:\n"
        "{\n"
        "  \"spaceComplexity\": \"\",\n"
        "  \"spaceExplanation\": \"\"\n"
        "}\n";
}

std::string ReasoningEngine::getEdgeCaseJsonInstruction()
{
    return
        "Return this exact JSON structure filled in:\n"
        "{\n"
        "  \"edgeCases\": [\n"
        "    {\"case\": \"\", \"example\": \"\", \"reason\": \"\"}\n"
        "  ]\n"
        "}\n\n"
        "Include all meaningful edge cases. Each must be distinct from the "
        "provided examples. Minimum 3, maximum 8.\n";
}

std::string ReasoningEngine::getTestCaseJsonInstruction()
{
    return
        "Return exactly 4 test cases as this exact JSON structure:\n"
        "{\n"
        "  \"testCases\": [\n"
        "    {\"input\": \"\", \"output\": \"\", \"explanation\": \"\", "
             "\"type\": \"Normal or Edge or Negative or Stress\"}\n"
        "  ]\n"
        "}\n\n"
        "Include exactly 4 test cases with these types:\n"
        "  1. type: \"Normal\"   — a standard valid input\n"
        "  2. type: \"Edge\"     — boundary or edge case\n"
        "  3. type: \"Negative\" — invalid, empty, or minimum input\n"
        "  4. type: \"Stress\"   — large input to test performance\n";
}

std::string ReasoningEngine::getSkillClassifyJsonInstruction()
{
    return
        "Classify this problem based on its content.\n\n"
        "Return this exact JSON structure filled in:\n"
        "{\n"
        "  \"suggestedDifficulty\": \"Easy or Medium or Hard\",\n"
        "  \"suggestedTopic\": \"\",\n"
        "  \"topicReason\": \"\"\n"
        "}\n";
}

std::string ReasoningEngine::getSkillUpdateJsonInstruction()
{
    return
        "Based on the user's intent chain for this problem, estimate their "
        "performance. Use this fixed scoring scale:\n"
        "- [Hint, Approach, Solve] sequence → struggled → scoreDelta = -10\n"
        "- [Approach, Solve] sequence → needed guidance → scoreDelta = -5\n"
        "- [Solve] alone → confident → scoreDelta = +8\n"
        "- [EdgeCases or Complexity only] → very confident → scoreDelta = +5\n"
        "- [Hint only, many hints] → very stuck → scoreDelta = -15\n\n"
        "Return this exact JSON structure filled in:\n"
        "{\n"
        "  \"scoreDelta\": 0,\n"
        "  \"assessment\": \"\"\n"
        "}\n";
}

// ═══════════════════════════════════════════════════════════════════
// Single-Intent Prompt Builders
// ═══════════════════════════════════════════════════════════════════

std::string ReasoningEngine::buildExplainPrompt(const PromptContext& ctx)
{
    std::stringstream ss;
    ss << getCoreInstruction();
    ss << getSkillInstruction(ctx.skillLevel);
    ss << getProblemSection(ctx);
    ss << getJsonHeader();
    ss << getExplainJsonInstruction();
    if (ctx.shouldGiveSimilar)
        ss << getSimilarProblemsSection(ctx);
    return validatePromptLength(ss.str());
}

std::string ReasoningEngine::buildHintPrompt(const PromptContext& ctx)
{
    std::stringstream ss;

    ss << "You are a DSA tutor. Your ONLY job is to give hints — "
          "NOT to solve the problem.\n"
          "Do NOT reveal the algorithm, data structure name, or any code. "
          "Only nudge the user's thinking.\n\n";

    ss << getSkillInstruction(ctx.skillLevel);
    ss << getProblemSection(ctx);

    if (ctx.shouldGiveSimilar)
        ss << getSimilarProblemsSection(ctx);

    ss << getJsonHeader();
    ss << getHintJsonInstruction(ctx.hintLevel);

    return validatePromptLength(ss.str());
}

std::string ReasoningEngine::buildBothApproachesPrompt(const PromptContext& ctx)
{
    std::stringstream ss;
    ss << getCoreInstruction();
    ss << getSkillInstruction(ctx.skillLevel);
    ss << getProblemSection(ctx);
    ss << getJsonHeader();
    ss << getBothApproachesJsonInstruction();
    if (ctx.shouldGiveSimilar)
        ss << getSimilarProblemsSection(ctx);
    return validatePromptLength(ss.str());
}

std::string ReasoningEngine::buildBruteForceApproachPrompt(const PromptContext& ctx)
{
    std::stringstream ss;
    ss << getCoreInstruction();
    ss << getSkillInstruction(ctx.skillLevel);
    ss << getProblemSection(ctx);
    ss << getJsonHeader();
    ss << getBruteApproachJsonInstruction();
    if (ctx.shouldGiveSimilar)
        ss << getSimilarProblemsSection(ctx);
    return validatePromptLength(ss.str());
}

std::string ReasoningEngine::buildOptimalApproachPrompt(const PromptContext& ctx)
{
    std::stringstream ss;
    ss << getCoreInstruction();
    ss << getSkillInstruction(ctx.skillLevel);
    ss << getProblemSection(ctx);
    ss << getJsonHeader();
    ss << getOptimalApproachJsonInstruction();
    if (ctx.shouldGiveSimilar)
        ss << getSimilarProblemsSection(ctx);
    return validatePromptLength(ss.str());
}

std::string ReasoningEngine::buildSolvePrompt(const PromptContext& ctx)
{
    std::stringstream ss;
    ss << getCoreInstruction();
    ss << getProblemSection(ctx);
    ss << getJsonHeader();
    ss << getSolveJsonInstruction();
    if (ctx.shouldGiveSimilar)
        ss << getSimilarProblemsSection(ctx);
    return validatePromptLength(ss.str());
}

std::string ReasoningEngine::buildBruteForceCodePrompt(const PromptContext& ctx)
{
    std::stringstream ss;
    ss << getCoreInstruction();
    ss << getProblemSection(ctx);
    ss << getJsonHeader();
    ss << getBruteCodeJsonInstruction();
    if (ctx.shouldGiveSimilar)
        ss << getSimilarProblemsSection(ctx);
    return validatePromptLength(ss.str());
}

std::string ReasoningEngine::buildOptimalCodePrompt(const PromptContext& ctx)
{
    std::stringstream ss;
    ss << getCoreInstruction();
    ss << getProblemSection(ctx);
    ss << getJsonHeader();
    ss << getOptimalCodeJsonInstruction();
    if (ctx.shouldGiveSimilar)
        ss << getSimilarProblemsSection(ctx);
    return validatePromptLength(ss.str());
}

std::string ReasoningEngine::buildComplexityPrompt(const PromptContext& ctx)
{
    std::stringstream ss;
    ss << getCoreInstruction();
    ss << getProblemSection(ctx);
    ss << getCodeContextSection(ctx);
    ss << getJsonHeader();
    ss << getComplexityJsonInstruction();
    return validatePromptLength(ss.str());
}

std::string ReasoningEngine::buildTimeComplexityPrompt(const PromptContext& ctx)
{
    std::stringstream ss;
    ss << getCoreInstruction();
    ss << getProblemSection(ctx);
    ss << getCodeContextSection(ctx);
    ss << getJsonHeader();
    ss << getTimeComplexityJsonInstruction();
    return validatePromptLength(ss.str());
}

std::string ReasoningEngine::buildSpaceComplexityPrompt(const PromptContext& ctx)
{
    std::stringstream ss;
    ss << getCoreInstruction();
    ss << getProblemSection(ctx);
    ss << getCodeContextSection(ctx);
    ss << getJsonHeader();
    ss << getSpaceComplexityJsonInstruction();
    return validatePromptLength(ss.str());
}

std::string ReasoningEngine::buildEdgeCasePrompt(const PromptContext& ctx)
{
    std::stringstream ss;
    ss << getCoreInstruction();
    ss << getProblemSection(ctx);
    ss << getCodeContextSection(ctx);
    ss << getJsonHeader();
    ss << getEdgeCaseJsonInstruction();
    return validatePromptLength(ss.str());
}

std::string ReasoningEngine::buildTestCasePrompt(const PromptContext& ctx)
{
    std::stringstream ss;
    ss << getCoreInstruction();
    ss << getProblemSection(ctx);
    ss << getJsonHeader();
    ss << getTestCaseJsonInstruction();
    return validatePromptLength(ss.str());
}

// ═══════════════════════════════════════════════════════════════════
// Skill Matrix Prompt Builders
// ═══════════════════════════════════════════════════════════════════

std::string ReasoningEngine::buildSkillClassifyPrompt(const PromptContext& ctx)
{
    std::stringstream ss;
    ss << "You are a DSA problem classifier.\n\n";
    ss << getProblemSection(ctx);
    ss << getJsonHeader();
    ss << getSkillClassifyJsonInstruction();
    return validatePromptLength(ss.str());
}

std::string ReasoningEngine::buildSkillUpdatePrompt(const PromptContext& ctx)
{
    std::stringstream ss;
    ss << "You are a DSA performance evaluator.\n\n";
    ss << "Problem: " << ctx.problemTitle << "\n";
    ss << "Difficulty: " << ctx.suggestedDifficulty << "\n";
    ss << "Topic: " << ctx.suggestedTopic << "\n\n";

    ss << "User Intent Chain (in order):\n";
    if (ctx.intentChain.empty())
    {
        ss << "  (no intents recorded)\n";
    }
    else
    {
        for (const auto& intent : ctx.intentChain)
            ss << "  - " << intent << "\n";
    }
    ss << "\n";

    ss << getJsonHeader();
    ss << getSkillUpdateJsonInstruction();
    return validatePromptLength(ss.str());
}

// ═══════════════════════════════════════════════════════════════════
// Multi-Intent Combined Prompt
// ═══════════════════════════════════════════════════════════════════

std::string ReasoningEngine::buildCombinedPrompt(const PromptContext& ctx)
{
    std::stringstream ss;
    ss << getCoreInstruction();
    ss << getSkillInstruction(ctx.skillLevel);
    ss << getProblemSection(ctx);
    ss << getCodeContextSection(ctx);

    ss << "The user has requested multiple outputs at once.\n";
    ss << getJsonHeader();

    ss << "Return this exact JSON structure filled in:\n{\n";

    bool needsComma = false;
    auto comma = [&]() -> std::string {
        if (needsComma) return ",\n";
        return "";
    };

    if (ctx.shouldGiveExplanation)
    {
        ss << comma();
        ss << "  \"problemExplanation\": \"\",\n"
              "  \"bruteApproach\": \"\",\n"
              "  \"bruteTime\": \"\",\n"
              "  \"bruteSpace\": \"\",\n"
              "  \"optimalApproach\": \"\",\n"
              "  \"optimalTime\": \"\",\n"
              "  \"optimalSpace\": \"\",\n"
              "  \"whyBruteLags\": \"\"";
        needsComma = true;
    }

    if (!ctx.shouldGiveExplanation)
    {
        if (ctx.shouldGiveBothApproaches ||
            (ctx.shouldGiveBruteApproach && ctx.shouldGiveOptimalApproach))
        {
            ss << comma();
            ss << "  \"bruteApproach\": \"\",\n"
                  "  \"bruteTime\": \"\",\n"
                  "  \"bruteSpace\": \"\",\n"
                  "  \"optimalApproach\": \"\",\n"
                  "  \"optimalTime\": \"\",\n"
                  "  \"optimalSpace\": \"\"";
            needsComma = true;
        }
        else
        {
            if (ctx.shouldGiveBruteApproach)
            {
                ss << comma();
                ss << "  \"bruteApproach\": \"\",\n"
                      "  \"bruteTime\": \"\",\n"
                      "  \"bruteSpace\": \"\"";
                needsComma = true;
            }
            if (ctx.shouldGiveOptimalApproach)
            {
                ss << comma();
                ss << "  \"optimalApproach\": \"\",\n"
                      "  \"optimalTime\": \"\",\n"
                      "  \"optimalSpace\": \"\"";
                needsComma = true;
            }
        }
    }

    if (ctx.shouldGiveHint)
    {
        ss << comma();
        ss << "  \"bruteHint\": {\"dataStructures\": \"\", \"timeComplexityHint\": \"\", \"nudge\": \"\"},\n"
              "  \"optimalHint\": {\"dataStructures\": \"\", \"timeComplexityHint\": \"\", \"nudge\": \"\"}";
        needsComma = true;
    }

    if (ctx.shouldGiveSolve || ctx.shouldGiveOptimalCode)
    {
        ss << comma();
        ss << "  \"code\": \"\",\n"
              "  \"approach\": \"\",\n"
              "  \"time\": \"\",\n"
              "  \"space\": \"\",\n"
              "  \"paradigm\": \"\",\n"
              "  \"recursion\": \"yes or no\",\n"
              "  \"stable\": \"yes or no or N/A\",\n"
              "  \"inPlace\": \"yes or no\",\n"
              "  \"uniqueness\": 0,\n"
              "  \"radar\": {\"time\": 0, \"space\": 0, \"clarity\": 0, "
                             "\"optimal\": 0, \"edges\": 0, \"scale\": 0}";
        needsComma = true;
    }
    else if (ctx.shouldGiveBruteCode)
    {
        ss << comma();
        ss << "  \"code\": \"\",\n"
              "  \"approach\": \"\",\n"
              "  \"time\": \"\",\n"
              "  \"space\": \"\",\n"
              "  \"paradigm\": \"\",\n"
              "  \"recursion\": \"yes or no\",\n"
              "  \"stable\": \"yes or no or N/A\",\n"
              "  \"inPlace\": \"yes or no\",\n"
              "  \"uniqueness\": 0,\n"
              "  \"radar\": {\"time\": 0, \"space\": 0, \"clarity\": 0, "
                             "\"optimal\": 0, \"edges\": 0, \"scale\": 0}";
        needsComma = true;
    }

    if (ctx.shouldGiveComplexity)
    {
        ss << comma();
        ss << "  \"timeComplexity\": \"\",\n"
              "  \"timeExplanation\": \"\",\n"
              "  \"spaceComplexity\": \"\",\n"
              "  \"spaceExplanation\": \"\"";
        needsComma = true;
    }
    else
    {
        if (ctx.shouldGiveTimeComplexity)
        {
            ss << comma();
            ss << "  \"timeComplexity\": \"\",\n"
                  "  \"timeExplanation\": \"\"";
            needsComma = true;
        }
        if (ctx.shouldGiveSpaceComplexity)
        {
            ss << comma();
            ss << "  \"spaceComplexity\": \"\",\n"
                  "  \"spaceExplanation\": \"\"";
            needsComma = true;
        }
    }

    if (ctx.shouldGiveEdgeCases)
    {
        ss << comma();
        ss << "  \"edgeCases\": []";
        needsComma = true;
    }

    if (ctx.shouldGiveTestCases)
    {
        ss << comma();
        ss << "  \"testCases\": []";
        needsComma = true;
    }

    ss << "\n}\n\n";

    ss << "Fill every field completely.\n";

    if (ctx.shouldGiveEdgeCases)
        ss << "For edgeCases array, each item: "
              "{\"case\": \"\", \"example\": \"\", \"reason\": \"\"}. "
              "Minimum 3, maximum 8.\n";

    if (ctx.shouldGiveTestCases)
        ss << "For testCases array, each item: "
              "{\"input\": \"\", \"output\": \"\", \"explanation\": \"\", "
              "\"type\": \"Normal or Edge or Negative or Stress\"}. "
              "Include exactly 4: 1 Normal, 1 Edge, 1 Negative, 1 Stress.\n";

    if (ctx.shouldGiveSimilar)
        ss << getSimilarProblemsSection(ctx);

    return validatePromptLength(ss.str());
}

// ═══════════════════════════════════════════════════════════════════
// Active Flag Counter
// ═══════════════════════════════════════════════════════════════════

int ReasoningEngine::countActiveFlags(const PromptContext& ctx)
{
    int count = 0;
    if (ctx.shouldGiveBothApproaches)  count++;
    if (ctx.shouldGiveBruteApproach)   count++;
    if (ctx.shouldGiveOptimalApproach) count++;
    if (ctx.shouldGiveBruteCode)       count++;
    if (ctx.shouldGiveOptimalCode)     count++;
    if (ctx.shouldGiveSolve)           count++;
    if (ctx.shouldGiveExplanation)     count++;
    if (ctx.shouldGiveHint)            count++;
    if (ctx.shouldGiveComplexity)      count++;
    if (ctx.shouldGiveTimeComplexity)  count++;
    if (ctx.shouldGiveSpaceComplexity) count++;
    if (ctx.shouldGiveEdgeCases)       count++;
    if (ctx.shouldGiveTestCases)       count++;
    return count;
}

// ═══════════════════════════════════════════════════════════════════
// Main Entry Point
// ═══════════════════════════════════════════════════════════════════

std::string ReasoningEngine::buildPrompt(const PromptContext& ctx)
{
    if (ctx.shouldClassifyProblem)
        return buildSkillClassifyPrompt(ctx);

    if (ctx.shouldUpdateSkillMatrix)
        return buildSkillUpdatePrompt(ctx);

    int activeFlags = countActiveFlags(ctx);

    if (activeFlags >= 2)
        return buildCombinedPrompt(ctx);

    if (ctx.shouldGiveExplanation)     return buildExplainPrompt(ctx);
    if (ctx.shouldGiveHint)            return buildHintPrompt(ctx);
    if (ctx.shouldGiveSolve)           return buildSolvePrompt(ctx);
    if (ctx.shouldGiveOptimalCode)     return buildOptimalCodePrompt(ctx);
    if (ctx.shouldGiveBruteCode)       return buildBruteForceCodePrompt(ctx);
    if (ctx.shouldGiveBothApproaches)  return buildBothApproachesPrompt(ctx);
    if (ctx.shouldGiveBruteApproach)   return buildBruteForceApproachPrompt(ctx);
    if (ctx.shouldGiveOptimalApproach) return buildOptimalApproachPrompt(ctx);
    if (ctx.shouldGiveComplexity)      return buildComplexityPrompt(ctx);
    if (ctx.shouldGiveTimeComplexity)  return buildTimeComplexityPrompt(ctx);
    if (ctx.shouldGiveSpaceComplexity) return buildSpaceComplexityPrompt(ctx);
    if (ctx.shouldGiveEdgeCases)       return buildEdgeCasePrompt(ctx);
    if (ctx.shouldGiveTestCases)       return buildTestCasePrompt(ctx);

    if (!ctx.mode.empty())
    {
        if (ctx.mode == "explain")          return buildExplainPrompt(ctx);
        if (ctx.mode == "hint")             return buildHintPrompt(ctx);
        if (ctx.mode == "solve")            return buildSolvePrompt(ctx);
        if (ctx.mode == "bruteCode")        return buildBruteForceCodePrompt(ctx);
        if (ctx.mode == "optimalCode")      return buildOptimalCodePrompt(ctx);
        if (ctx.mode == "approach")         return buildBothApproachesPrompt(ctx);
        if (ctx.mode == "bruteApproach")    return buildBruteForceApproachPrompt(ctx);
        if (ctx.mode == "optimalApproach")  return buildOptimalApproachPrompt(ctx);
        if (ctx.mode == "complexity")       return buildComplexityPrompt(ctx);
        if (ctx.mode == "timeComplexity")   return buildTimeComplexityPrompt(ctx);
        if (ctx.mode == "spaceComplexity")  return buildSpaceComplexityPrompt(ctx);
        if (ctx.mode == "edgeCases")        return buildEdgeCasePrompt(ctx);
        if (ctx.mode == "testCases")        return buildTestCasePrompt(ctx);
    }

    std::cerr << "[ReasoningEngine] WARNING: buildPrompt() called with zero "
                 "active flags and no mode string. Returning empty.\n";
    return "";
}