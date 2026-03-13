#pragma once

enum class IntentType {
    // ── Vague requests (no brute/optimal specified) ──
    Solve,                // "give me code", "write solution"      → optimal code + all panels
    ApproachDiscussion,   // "give me approach", "how to solve"    → both brute + optimal approach

    // ── Specific approach requests ──
    BruteForceApproach,   // "brute force approach", "naive approach" → brute panel only
    OptimalApproach,      // "optimal approach", "best approach"      → optimal panel only

    // ── Specific code requests ──
    BruteForceCode,       // "brute force code", "naive solution code" → brute panel only
    OptimalCode,          // "optimal code", "best solution code"      → optimal panel only

    // ── Explanation ──
    Explain,              // "explain this problem" → problem explanation + both approaches + why brute lags

    // ── Hint ──
    Hint,                 // "give me a hint" → data structures + time complexity hints in both panels

    // ── Complexity ──
    ComplexityAnalysis,   // "give me complexity" → both time + space in complexity panel
    TimeComplexity,       // "give me time complexity" → time only in complexity panel
    SpaceComplexity,      // "give me space complexity" → space only in complexity panel

    // ── Edge Cases ──
    EdgeCaseCheck,        // "give me edge cases" → edge cases panel only

    // ── Test Cases ──
    TestCaseRequest,      // "give me test cases" → 4 best test cases in test cases panel

    Unknown
};