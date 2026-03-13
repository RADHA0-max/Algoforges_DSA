#pragma once
#include <string>
#include <vector>
#include <map>

// ─────────────────────────────────────────────────────────────────
// SkillLevel
// ─────────────────────────────────────────────────────────────────

enum class SkillLevel {
    Beginner,
    Intermediate,
    Master
};

// ─────────────────────────────────────────────────────────────────
// TopicStat
// ─────────────────────────────────────────────────────────────────

struct TopicStat {
    std::string topicName;
    int hintsUsed;
    int problemsAttempted;
    float struggleScore;

    TopicStat()
        : topicName(""), hintsUsed(0), problemsAttempted(0), struggleScore(0.0f) {}

    explicit TopicStat(const std::string& name)
        : topicName(name), hintsUsed(0), problemsAttempted(0), struggleScore(0.0f) {}
};

// ───────────────────────────��─────────────────────────────────────
// NoteEntry
// ─────────────────────────────────────────────────────────────────

struct NoteEntry {
    std::string timestamp;
    std::string text;

    NoteEntry() : timestamp(""), text("") {}
    NoteEntry(const std::string& ts, const std::string& t)
        : timestamp(ts), text(t) {}
};

// ─────────────────────────────────────────────────────────────────
// SkillMatrixEntry
// ─────────────────────────────────────────────────────────────────

struct SkillMatrixEntry {
    std::string problemTitle;
    std::string difficulty;
    std::string topic;
    std::string solvedAt;
    bool        userOverrode;

    SkillMatrixEntry()
        : problemTitle(""), difficulty(""), topic(""),
          solvedAt(""), userOverrode(false) {}
};

// ─────────────────────────────────────────────────────────────────
// UserProfile
// ─────────────────────────────────────────────────────────────────

struct UserProfile {

    // ── Identity ──────────────────────────────────────────────────
    int         userId;
    std::string username;
    std::string passwordHash;

    // FIX: Store the per-user salt alongside the hash.
    //      Without a salt, two users with the same password get
    //      identical hashes — vulnerable to rainbow table attacks.
    std::string passwordSalt;

    std::string createdAt;
    std::string lastLogin;

    bool        isLoaded;

    // ── Skill ─────────────────────────────────────────────────────
    SkillLevel  skillLevel;

    // ── Counters ──────────────────────────────────────────────────
    int   easySolved;
    int   mediumSolved;
    int   hardSolved;
    int   totalQuestionsAsked;
    int   totalHintsUsed;
    int   totalProblemsAttempted;
    int   totalProblemsSolved;
    int   totalSessions;
    float averageHintsPerProblem;

    // ── Skill Matrix History ───────────────────────────────────────
    std::vector<SkillMatrixEntry> skillMatrixHistory;

    // ── Session State ─────────────────────────────────────────────
    int         hintsUsedThisSession;
    std::string currentProblemTopic;

    // FIX: Track the current session's problem ID to prevent
    //      totalProblemsAttempted from inflating on repeated
    //      startSession() calls for the same problem.
    int         currentSessionProblemId;

    // FIX: Track whether a session is currently active — prevents
    //      recordHintUsed() from corrupting topic stats after endSession().
    bool        sessionActive;

    // ── Per-Topic Stats ───────────────────────────────────────────
    std::map<std::string, TopicStat> topicStats;

    // ── Weak / Strong Areas ───────────────────────────────────────
    std::vector<std::string> weakAreas;
    std::vector<std::string> strongAreas;

    // ── Notes ─────────────────────────────────────────────────────
    std::vector<NoteEntry> notes;

    // ── Solved Problem IDs ────────────────────────────────────────
    std::vector<int> solvedProblemIds;

    // ── Constructor ───────────────────────────────────────────────
    UserProfile()
        : userId(-1),
          isLoaded(false),
          passwordSalt(""),
          skillLevel(SkillLevel::Beginner),
          easySolved(0),
          mediumSolved(0),
          hardSolved(0),
          totalQuestionsAsked(0),
          totalHintsUsed(0),
          totalProblemsAttempted(0),
          totalProblemsSolved(0),
          totalSessions(0),
          averageHintsPerProblem(0.0f),
          hintsUsedThisSession(0),
          currentSessionProblemId(-1),
          sessionActive(false)
    {}
};