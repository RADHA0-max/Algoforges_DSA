#pragma once
#include <string>
#include <vector>
#include <map>
#include <mutex>
#include "UserProfile.h"
#include "../Database_module/DBConnection.h"

class UserProfileEngine {

private:

    std::map<std::string, UserProfile> profiles;

    DBConnection& db;

    std::mutex profileMutex;

    // ── Internal helpers ──────────────────────────────────────────
    std::string hashPassword(const std::string& password,
                             const std::string& salt);
    std::string generateSalt();
    std::string getCurrentTimestamp();

    // FIX: Kept for defense-in-depth logging only — all DB calls now
    //      use PQexecParams() as primary injection defense.
    std::string escapeSQL(const std::string& input);

    // FIX: Safe integer parser — replaces raw std::stoi calls that
    //      crash on NULL or corrupt DB values.
    int safeStoi(const char* value, int defaultVal = 0);

    // FIX: Constant-time string comparison — prevents timing attacks
    //      on password hash verification.
    bool constantTimeCompare(const std::string& a, const std::string& b);

    // ── Skill recalculation ───────────────────────────────────────
    void recalculateSkillLevel(UserProfile& profile);
    void recalculateWeakAreas(UserProfile& profile);

    // ── DB operations ─────────────────────────────────────────────
    void createTablesIfNotExist();
    void loadProfileFromDB(const std::string& username);
    void saveProfileToDB(const UserProfile& profile);

public:

    explicit UserProfileEngine(DBConnection& dbConn);

    // ── Auth ──────────────────────────────────────────────────────
    bool registerUser(const std::string& username,
                      const std::string& password);

    bool loginUser(const std::string& username,
                   const std::string& password);

    // ── Profile access ────────────────────────────────────────────
    // FIX: Returns const pointer — prevents external modification
    //      that bypasses engine guards.
    const UserProfile* getProfile(const std::string& username);

    bool profileExists(const std::string& username);

    // ── Session lifecycle ─────────────────────────────────────────
    void startSession(const std::string& username,
                      const std::string& problemTopic,
                      int problemId);

    void endSession(const std::string& username);

    // ── In-session tracking ───────────────────────────────────────
    void recordHintUsed(const std::string& username);

    void recordProblemSolved(const std::string& username,
                             int               problemId,
                             const std::string& difficulty);

    void recordQuestionAsked(const std::string& username,
                             const std::string& problemTitle,
                             const std::string& mode);

    // ── Skill matrix ──────────────────────────────────────────────
    void updateSkillMatrix(const std::string& username,
                           const std::string& problemTitle,
                           const std::string& difficulty,
                           const std::string& topic,
                           bool               userOverrode);

    std::vector<SkillMatrixEntry> getSkillMatrixHistory(const std::string& username);

    // ── Notes ─────────────────────────────────────────────────────
    void        saveNote(const std::string& username,
                         const std::string& noteText);

    std::string loadNotes(const std::string& username);

    // ── Query helpers ─────────────────────────────────────────────
    SkillLevel               getSkillLevel(const std::string& username);
    std::vector<std::string> getWeakAreas(const std::string& username);
    int                      getRecommendedHintLimit(const std::string& username);

    // ── Display ───────────────────────────────────────────────────
    void        printProfile(const std::string& username);
    std::string skillLevelToString(SkillLevel level);
};