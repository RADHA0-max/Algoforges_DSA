#pragma once

enum class Stage {
    Idle,
    ProblemSelected,
    ApproachMode,
    HintMode,
    SolvingMode,
    ExplainMode,
    ComplexityMode,
    TimeComplexityMode,
    SpaceComplexityMode,
    EdgeCaseMode,
    TestCaseMode,
    SkillMatrixMode
};

enum class SolvingProgress {
    NotStarted,

    BruteForceApproach,
    BruteForceHinted,
    BruteForceSolved,

    // FIX: Kept for future use but documented as currently unused.
    //      If you don't plan to implement a "Better" tier between
    //      BruteForce and Optimal, consider removing these entirely
    //      to avoid confusion.
    BetterApproach,       // UNUSED — reserved for future intermediate tier
    BetterHinted,         // UNUSED — reserved for future intermediate tier
    BetterSolved,         // UNUSED — reserved for future intermediate tier

    OptimalApproach,
    OptimalHinted,
    OptimalSolved
};

// ─────────────────────────────────────────────────────────────────
// FIX: Helper to compare solving progress numerically.
//      Used by multi-intent path to enforce "highest progress wins"
//      so that OptimalSolved is never downgraded to BruteForceSolved
//      depending on vector ordering.
// ─────────────────────────────────────────────────────────────────
inline int progressRank(SolvingProgress p)
{
    switch (p)
    {
        case SolvingProgress::NotStarted:         return 0;
        case SolvingProgress::BruteForceApproach: return 1;
        case SolvingProgress::BruteForceHinted:   return 2;
        case SolvingProgress::BruteForceSolved:   return 3;
        case SolvingProgress::BetterApproach:     return 4;
        case SolvingProgress::BetterHinted:       return 5;
        case SolvingProgress::BetterSolved:       return 6;
        case SolvingProgress::OptimalApproach:    return 7;
        case SolvingProgress::OptimalHinted:      return 8;
        case SolvingProgress::OptimalSolved:      return 9;
        default:                                   return 0;
    }
}