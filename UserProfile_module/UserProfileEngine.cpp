#include "UserProfileEngine.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <ctime>

// ═══════════════════════════════════════════════════════════════
// Constructor
// ═══════════════════════════════════════════════════════════════

UserProfileEngine::UserProfileEngine(DBConnection& dbConn)
    : db(dbConn)
{
    createTablesIfNotExist();
}

// ═══════════════════════════════════════════════════════════════
// Internal Helpers
// ═══════════════════════════════════════════════════════════════

std::string UserProfileEngine::escapeSQL(const std::string& input)
{
    std::string safe;
    safe.reserve(input.size());

    for (char c : input)
    {
        if (c == '\0') continue;
        if (c == '\'') safe += "''";
        else if (c == '\\') safe += "\\\\";
        else safe += c;
    }

    return safe;
}

int UserProfileEngine::safeStoi(const char* value, int defaultVal)
{
    if (!value || value[0] == '\0') return defaultVal;

    try
    {
        return std::stoi(value);
    }
    catch (const std::exception& e)
    {
        std::cerr << "[UserProfileEngine] safeStoi failed for '"
                  << value << "': " << e.what() << "\n";
        return defaultVal;
    }
}

std::string UserProfileEngine::getCurrentTimestamp()
{
    time_t now = time(nullptr);
    char buf[80];
    struct tm tstruct;

#ifdef _WIN32
    localtime_s(&tstruct, &now);
#else
    localtime_r(&now, &tstruct);
#endif

    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tstruct);
    return std::string(buf);
}

// ═══════════════════════════════════════════════════════════════
// Skill Recalculation
// ═══════════════════════════════════════════════════════════════

void UserProfileEngine::recalculateSkillLevel(UserProfile& profile)
{
    const int MIN_PROBLEMS_FOR_RANK = 3;

    if (profile.totalProblemsAttempted < MIN_PROBLEMS_FOR_RANK)
    {
        profile.skillLevel = SkillLevel::Beginner;
        return;
    }

    float weightedAttempts = (float)profile.easySolved * 1.0f
                           + (float)profile.mediumSolved * 2.0f
                           + (float)profile.hardSolved   * 3.0f;

    if (weightedAttempts <= 0.0f)
        weightedAttempts = (float)profile.totalProblemsAttempted;

    profile.averageHintsPerProblem =
        (float)profile.totalHintsUsed / weightedAttempts;

    if (profile.averageHintsPerProblem > 3.0f)
        profile.skillLevel = SkillLevel::Beginner;
    else if (profile.averageHintsPerProblem >= 1.0f)
        profile.skillLevel = SkillLevel::Intermediate;
    else
        profile.skillLevel = SkillLevel::Master;
}

void UserProfileEngine::recalculateWeakAreas(UserProfile& profile)
{
    profile.weakAreas.clear();
    profile.strongAreas.clear();

    for (auto& pair : profile.topicStats)
    {
        TopicStat& stat = pair.second;

        if (stat.problemsAttempted <= 0) continue;

        stat.struggleScore = (float)stat.hintsUsed / (float)stat.problemsAttempted;

        if (stat.struggleScore > 2.5f)
            profile.weakAreas.push_back(stat.topicName);
        else if (stat.struggleScore < 1.0f)
            profile.strongAreas.push_back(stat.topicName);
    }
}

// ═══════════════════════════════════════════════════════════════
// DB — Table Creation
// ═══════════════════════════════════════════════════════════════

void UserProfileEngine::createTablesIfNotExist()
{
    // NOTE: The users table already exists in your DB with different column names.
    //       CREATE TABLE IF NOT EXISTS will skip if it exists — that's fine.
    //       We add missing columns via ALTER TABLE instead.
    std::string usersTable = R"(
        CREATE TABLE IF NOT EXISTS users (
            user_id          SERIAL PRIMARY KEY,
            username         VARCHAR(100) UNIQUE NOT NULL,
            password_hash    TEXT         NOT NULL,
            password_salt    TEXT         NOT NULL DEFAULT '',
            created_at       TIMESTAMP   DEFAULT NOW(),
            last_login       TIMESTAMP   DEFAULT NOW(),
            skill_level      INT         DEFAULT 0,
            easy_solved      INT         NOT NULL DEFAULT 0,
            medium_solved    INT         NOT NULL DEFAULT 0,
            hard_solved      INT         NOT NULL DEFAULT 0,
            total_questions  INT         NOT NULL DEFAULT 0,
            total_hints      INT         NOT NULL DEFAULT 0,
            total_attempted  INT         NOT NULL DEFAULT 0,
            total_solved     INT         NOT NULL DEFAULT 0,
            total_sessions   INT         NOT NULL DEFAULT 0
        );
    )";

    std::string skillTable = R"(
        CREATE TABLE IF NOT EXISTS skill_matrix (
            id            SERIAL PRIMARY KEY,
            user_id       INT         NOT NULL REFERENCES users(user_id) ON DELETE CASCADE,
            problem_title VARCHAR(256) NOT NULL,
            difficulty    VARCHAR(16)  NOT NULL,
            topic         VARCHAR(64)  NOT NULL,
            solved_at     TIMESTAMP   NOT NULL,
            user_overrode BOOLEAN     NOT NULL DEFAULT FALSE
        );
    )";

    std::string topicTable = R"(
        CREATE TABLE IF NOT EXISTS topic_stats (
            id                SERIAL PRIMARY KEY,
            user_id           INT        NOT NULL REFERENCES users(user_id) ON DELETE CASCADE,
            topic_name        VARCHAR(64) NOT NULL,
            hints_used        INT        NOT NULL DEFAULT 0,
            problems_attempted INT       NOT NULL DEFAULT 0,
            UNIQUE(user_id, topic_name)
        );
    )";

    std::string notesTable = R"(
        CREATE TABLE IF NOT EXISTS user_notes (
            id         SERIAL PRIMARY KEY,
            user_id    INT         NOT NULL REFERENCES users(user_id) ON DELETE CASCADE,
            created_at TIMESTAMP   NOT NULL,
            note_text  TEXT        NOT NULL
        );
    )";

    std::string solvedTable = R"(
        CREATE TABLE IF NOT EXISTS solved_problems (
            user_id    INT NOT NULL REFERENCES users(user_id) ON DELETE CASCADE,
            problem_id INT NOT NULL,
            PRIMARY KEY (user_id, problem_id)
        );
    )";

    db.executeQuery(usersTable);
    db.executeQuery(skillTable);
    db.executeQuery(topicTable);
    db.executeQuery(notesTable);
    db.executeQuery(solvedTable);

    // Add missing columns to existing users table
    db.executeQuery("ALTER TABLE users ADD COLUMN IF NOT EXISTS easy_solved INT NOT NULL DEFAULT 0;");
    db.executeQuery("ALTER TABLE users ADD COLUMN IF NOT EXISTS medium_solved INT NOT NULL DEFAULT 0;");
    db.executeQuery("ALTER TABLE users ADD COLUMN IF NOT EXISTS hard_solved INT NOT NULL DEFAULT 0;");
    db.executeQuery("ALTER TABLE users ADD COLUMN IF NOT EXISTS total_questions INT NOT NULL DEFAULT 0;");
    db.executeQuery("ALTER TABLE users ADD COLUMN IF NOT EXISTS total_hints INT NOT NULL DEFAULT 0;");
    db.executeQuery("ALTER TABLE users ADD COLUMN IF NOT EXISTS total_attempted INT NOT NULL DEFAULT 0;");
    db.executeQuery("ALTER TABLE users ADD COLUMN IF NOT EXISTS total_solved INT NOT NULL DEFAULT 0;");
    db.executeQuery("ALTER TABLE users ADD COLUMN IF NOT EXISTS total_sessions INT NOT NULL DEFAULT 0;");
    db.executeQuery("ALTER TABLE users ADD COLUMN IF NOT EXISTS password_salt TEXT NOT NULL DEFAULT '';");
}

// ═══════════════════════════════════════════════════════════════
// DB — Load Profile
// ═══════════════════════════════════════════════════════════════

void UserProfileEngine::loadProfileFromDB(const std::string& username)
{
    const char* paramValues[1] = { username.c_str() };

    PGresult* res = PQexecParams(db.getConnection(),
        "SELECT user_id, password_hash, skill_level, "
        "easy_solved, medium_solved, hard_solved, "
        "total_questions, total_hints, total_attempted, "
        "total_solved, total_sessions, created_at, last_login "
        "FROM users WHERE username = $1 LIMIT 1",
        1, nullptr, paramValues, nullptr, nullptr, 0);

    if (!res || PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0)
    {
        std::cerr << "[UserProfileEngine] loadProfileFromDB: user not found: "
                  << username << "\n";
        if (res) PQclear(res);
        return;
    }

    UserProfile profile;
    profile.username      = username;
    profile.userId        = safeStoi(PQgetvalue(res, 0, 0), -1);
    profile.passwordHash  = PQgetvalue(res, 0, 1);
    profile.isLoaded      = true;

    int slInt = safeStoi(PQgetvalue(res, 0, 2), 0);
    if      (slInt == 2) profile.skillLevel = SkillLevel::Master;
    else if (slInt == 1) profile.skillLevel = SkillLevel::Intermediate;
    else                 profile.skillLevel = SkillLevel::Beginner;

    profile.easySolved             = safeStoi(PQgetvalue(res, 0, 3));
    profile.mediumSolved           = safeStoi(PQgetvalue(res, 0, 4));
    profile.hardSolved             = safeStoi(PQgetvalue(res, 0, 5));
    profile.totalQuestionsAsked    = safeStoi(PQgetvalue(res, 0, 6));
    profile.totalHintsUsed         = safeStoi(PQgetvalue(res, 0, 7));
    profile.totalProblemsAttempted = safeStoi(PQgetvalue(res, 0, 8));
    profile.totalProblemsSolved    = safeStoi(PQgetvalue(res, 0, 9));
    profile.totalSessions          = safeStoi(PQgetvalue(res, 0, 10));

    const char* caVal = PQgetvalue(res, 0, 11);
    profile.createdAt = caVal ? caVal : "";

    const char* llVal = PQgetvalue(res, 0, 12);
    profile.lastLogin = llVal ? llVal : "";

    PQclear(res);

    std::string uidStr = std::to_string(profile.userId);
    const char* uidParam[1] = { uidStr.c_str() };

    // Load skill matrix history
    PGresult* r2 = PQexecParams(db.getConnection(),
        "SELECT problem_title, difficulty, topic, solved_at, user_overrode "
        "FROM skill_matrix WHERE user_id = $1 ORDER BY solved_at DESC",
        1, nullptr, uidParam, nullptr, nullptr, 0);

    if (r2 && PQresultStatus(r2) == PGRES_TUPLES_OK)
    {
        int rows = PQntuples(r2);
        for (int i = 0; i < rows; i++)
        {
            SkillMatrixEntry e;
            e.problemTitle = PQgetvalue(r2, i, 0);
            e.difficulty   = PQgetvalue(r2, i, 1);
            e.topic        = PQgetvalue(r2, i, 2);
            e.solvedAt     = PQgetvalue(r2, i, 3);
            e.userOverrode = (std::string(PQgetvalue(r2, i, 4)) == "t");
            profile.skillMatrixHistory.push_back(e);
        }
    }
    if (r2) PQclear(r2);

    // Load per-topic stats
    PGresult* r3 = PQexecParams(db.getConnection(),
        "SELECT topic_name, hints_used, problems_attempted "
        "FROM topic_stats WHERE user_id = $1",
        1, nullptr, uidParam, nullptr, nullptr, 0);

    if (r3 && PQresultStatus(r3) == PGRES_TUPLES_OK)
    {
        int rows = PQntuples(r3);
        for (int i = 0; i < rows; i++)
        {
            TopicStat ts;
            ts.topicName         = PQgetvalue(r3, i, 0);
            ts.hintsUsed         = safeStoi(PQgetvalue(r3, i, 1));
            ts.problemsAttempted = safeStoi(PQgetvalue(r3, i, 2));
            profile.topicStats[ts.topicName] = ts;
        }
    }
    if (r3) PQclear(r3);

    // Load notes
    PGresult* r4 = PQexecParams(db.getConnection(),
        "SELECT created_at, note_text FROM user_notes "
        "WHERE user_id = $1 ORDER BY created_at ASC",
        1, nullptr, uidParam, nullptr, nullptr, 0);

    if (r4 && PQresultStatus(r4) == PGRES_TUPLES_OK)
    {
        int rows = PQntuples(r4);
        for (int i = 0; i < rows; i++)
            profile.notes.emplace_back(PQgetvalue(r4, i, 0), PQgetvalue(r4, i, 1));
    }
    if (r4) PQclear(r4);

    // Load solved problem IDs
    PGresult* r5 = PQexecParams(db.getConnection(),
        "SELECT problem_id FROM solved_problems WHERE user_id = $1",
        1, nullptr, uidParam, nullptr, nullptr, 0);

    if (r5 && PQresultStatus(r5) == PGRES_TUPLES_OK)
    {
        int rows = PQntuples(r5);
        for (int i = 0; i < rows; i++)
            profile.solvedProblemIds.push_back(safeStoi(PQgetvalue(r5, i, 0)));
    }
    if (r5) PQclear(r5);

    recalculateWeakAreas(profile);

    std::lock_guard<std::mutex> lock(profileMutex);
    profiles[username] = std::move(profile);
}

// ═══════════════════════════════════════════════════════════════
// DB — Save Profile
// ═══════════════════════════════════════════════════════════════

void UserProfileEngine::saveProfileToDB(const UserProfile& profile)
{
    if (!profile.isLoaded || profile.userId <= 0)
    {
        std::cerr << "[UserProfileEngine] saveProfileToDB: skipped — profile not loaded.\n";
        return;
    }

    std::string uidStr       = std::to_string(profile.userId);
    std::string slStr        = std::to_string((int)profile.skillLevel);
    std::string easyStr      = std::to_string(profile.easySolved);
    std::string mediumStr    = std::to_string(profile.mediumSolved);
    std::string hardStr      = std::to_string(profile.hardSolved);
    std::string questionsStr = std::to_string(profile.totalQuestionsAsked);
    std::string hintsStr     = std::to_string(profile.totalHintsUsed);
    std::string attemptedStr = std::to_string(profile.totalProblemsAttempted);
    std::string solvedStr    = std::to_string(profile.totalProblemsSolved);
    std::string sessionsStr  = std::to_string(profile.totalSessions);

    const char* p1[11] = {
        profile.lastLogin.c_str(), slStr.c_str(),
        easyStr.c_str(), mediumStr.c_str(), hardStr.c_str(),
        questionsStr.c_str(), hintsStr.c_str(), attemptedStr.c_str(),
        solvedStr.c_str(), sessionsStr.c_str(), uidStr.c_str()
    };

    PGresult* r1 = PQexecParams(db.getConnection(),
        "UPDATE users SET "
        "last_login=$1, skill_level=$2, easy_solved=$3, medium_solved=$4, "
        "hard_solved=$5, total_questions=$6, total_hints=$7, "
        "total_attempted=$8, total_solved=$9, total_sessions=$10 "
        "WHERE user_id=$11",
        11, nullptr, p1, nullptr, nullptr, 0);
    if (r1) PQclear(r1);

    // Upsert per-topic stats
    for (const auto& pair : profile.topicStats)
    {
        const TopicStat& ts = pair.second;
        std::string hStr = std::to_string(ts.hintsUsed);
        std::string aStr = std::to_string(ts.problemsAttempted);

        const char* p2[4] = {
            uidStr.c_str(), ts.topicName.c_str(),
            hStr.c_str(), aStr.c_str()
        };

        PGresult* r2 = PQexecParams(db.getConnection(),
            "INSERT INTO topic_stats (user_id, topic_name, hints_used, problems_attempted) "
            "VALUES ($1, $2, $3, $4) "
            "ON CONFLICT (user_id, topic_name) DO UPDATE SET "
            "hints_used = EXCLUDED.hints_used, "
            "problems_attempted = EXCLUDED.problems_attempted",
            4, nullptr, p2, nullptr, nullptr, 0);
        if (r2) PQclear(r2);
    }

    // Solved problem IDs
    for (int pid : profile.solvedProblemIds)
    {
        std::string pidStr = std::to_string(pid);
        const char* p3[2] = { uidStr.c_str(), pidStr.c_str() };

        PGresult* r3 = PQexecParams(db.getConnection(),
            "INSERT INTO solved_problems (user_id, problem_id) VALUES ($1, $2) "
            "ON CONFLICT DO NOTHING",
            2, nullptr, p3, nullptr, nullptr, 0);
        if (r3) PQclear(r3);
    }
}

// ═══════════════════════════════════════════════════════════════
// Auth — Simple Plain Text (No SHA256)
// ═══════════════════════════════════════════════════════════════

bool UserProfileEngine::registerUser(const std::string& username,
                                     const std::string& password)
{
    if (username.empty() || password.empty())
    {
        std::cerr << "[UserProfileEngine] registerUser: empty username or password.\n";
        return false;
    }

    // Check if user already exists
    const char* checkParam[1] = { username.c_str() };
    PGresult* check = PQexecParams(db.getConnection(),
        "SELECT user_id FROM users WHERE username = $1 LIMIT 1",
        1, nullptr, checkParam, nullptr, nullptr, 0);

    bool exists = (check && PQresultStatus(check) == PGRES_TUPLES_OK
                   && PQntuples(check) > 0);
    if (check) PQclear(check);

    if (exists)
    {
        std::cerr << "[UserProfileEngine] registerUser: username already taken.\n";
        return false;
    }

    // Simple insert — plain password, no hashing
    const char* insertParams[2] = {
        username.c_str(), password.c_str()
    };

    PGresult* res = PQexecParams(db.getConnection(),
        "INSERT INTO users (username, password_hash, password_salt, skill_level) "
        "VALUES ($1, $2, '', 0)",
        2, nullptr, insertParams, nullptr, nullptr, 0);

    bool ok = (res && PQresultStatus(res) == PGRES_COMMAND_OK);

    if (!ok)
    {
        std::cerr << "[UserProfileEngine] registerUser DB error: "
                  << PQerrorMessage(db.getConnection()) << "\n";
    }

    if (res) PQclear(res);

    if (ok)
    {
        loadProfileFromDB(username);
        std::cout << "[UserProfileEngine] User '" << username << "' registered.\n";
    }

    return ok;
}

bool UserProfileEngine::loginUser(const std::string& username,
                                  const std::string& password)
{
    if (username.empty() || password.empty()) return false;

    const char* param[1] = { username.c_str() };
    PGresult* res = PQexecParams(db.getConnection(),
        "SELECT password_hash FROM users WHERE username = $1 LIMIT 1",
        1, nullptr, param, nullptr, nullptr, 0);

    if (!res || PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0)
    {
        if (res) PQclear(res);
        std::cerr << "[UserProfileEngine] loginUser: user not found.\n";
        return false;
    }

    std::string storedPass = PQgetvalue(res, 0, 0);
    PQclear(res);

    // Simple plain text comparison
    if (storedPass != password)
    {
        std::cerr << "[UserProfileEngine] loginUser: wrong password.\n";
        return false;
    }

    loadProfileFromDB(username);

    {
        std::lock_guard<std::mutex> lock(profileMutex);
        if (profiles.count(username))
            profiles[username].lastLogin = getCurrentTimestamp();
    }

    {
        std::lock_guard<std::mutex> lock(profileMutex);
        if (profiles.count(username))
            saveProfileToDB(profiles[username]);
    }

    std::cout << "[UserProfileEngine] User '" << username << "' logged in.\n";
    return true;
}

// ═══════════════════════════════════════════════════════════════
// Profile Access
// ═══════════════════════════════════════════════════════════════

const UserProfile* UserProfileEngine::getProfile(const std::string& username)
{
    std::lock_guard<std::mutex> lock(profileMutex);
    if (!profiles.count(username)) return nullptr;
    return &profiles.at(username);
}

bool UserProfileEngine::profileExists(const std::string& username)
{
    {
        std::lock_guard<std::mutex> lock(profileMutex);
        if (profiles.count(username)) return true;
    }

    const char* param[1] = { username.c_str() };
    PGresult* res = PQexecParams(db.getConnection(),
        "SELECT user_id FROM users WHERE username = $1 LIMIT 1",
        1, nullptr, param, nullptr, nullptr, 0);

    bool found = (res && PQresultStatus(res) == PGRES_TUPLES_OK
                  && PQntuples(res) > 0);
    if (res) PQclear(res);

    if (found)
        loadProfileFromDB(username);

    return found;
}

// ═══════════════════════════════════════════════════════════════
// Session Lifecycle
// ═══════════════════════════════════════════════════════════════

void UserProfileEngine::startSession(const std::string& username,
                                     const std::string& problemTopic,
                                     int problemId)
{
    std::lock_guard<std::mutex> lock(profileMutex);

    if (!profiles.count(username)) return;

    UserProfile& p = profiles[username];

    p.hintsUsedThisSession  = 0;
    p.currentProblemTopic   = problemTopic;
    p.sessionActive         = true;

    if (problemId != p.currentSessionProblemId)
    {
        p.currentSessionProblemId = problemId;
        p.totalSessions++;
        p.totalProblemsAttempted++;

        if (!problemTopic.empty())
        {
            if (!p.topicStats.count(problemTopic))
                p.topicStats[problemTopic] = TopicStat(problemTopic);

            p.topicStats[problemTopic].problemsAttempted++;
        }
    }
}

void UserProfileEngine::endSession(const std::string& username)
{
    std::lock_guard<std::mutex> lock(profileMutex);

    if (!profiles.count(username)) return;

    UserProfile& p = profiles[username];

    if (!p.sessionActive)
    {
        std::cerr << "[UserProfileEngine] endSession: no active session for '"
                  << username << "'.\n";
        return;
    }

    recalculateSkillLevel(p);
    recalculateWeakAreas(p);
    saveProfileToDB(p);

    p.sessionActive           = false;
    p.currentProblemTopic     = "";
    p.currentSessionProblemId = -1;
    p.hintsUsedThisSession    = 0;

    std::cout << "[UserProfileEngine] Session ended for '" << username
              << "'. Skill: " << skillLevelToString(p.skillLevel) << "\n";
}

// ═══════════════════════════════════════════════════════════════
// In-Session Tracking
// ═══════════════════════════════════════════════════════════════

void UserProfileEngine::recordHintUsed(const std::string& username)
{
    std::lock_guard<std::mutex> lock(profileMutex);

    if (!profiles.count(username)) return;

    UserProfile& p = profiles[username];

    if (!p.sessionActive)
    {
        std::cerr << "[UserProfileEngine] recordHintUsed: no active session.\n";
        return;
    }

    p.totalHintsUsed++;
    p.hintsUsedThisSession++;

    const std::string& topic = p.currentProblemTopic;
    if (!topic.empty())
    {
        if (!p.topicStats.count(topic))
            p.topicStats[topic] = TopicStat(topic);

        p.topicStats[topic].hintsUsed++;
    }
}

void UserProfileEngine::recordProblemSolved(const std::string& username,
                                            int               problemId,
                                            const std::string& difficulty)
{
    std::lock_guard<std::mutex> lock(profileMutex);

    if (!profiles.count(username)) return;

    UserProfile& p = profiles[username];

    bool alreadySolved =
        std::find(p.solvedProblemIds.begin(),
                  p.solvedProblemIds.end(),
                  problemId) != p.solvedProblemIds.end();

    if (alreadySolved) return;

    p.solvedProblemIds.push_back(problemId);
    p.totalProblemsSolved++;

    if      (difficulty == "Easy")   p.easySolved++;
    else if (difficulty == "Medium") p.mediumSolved++;
    else if (difficulty == "Hard")   p.hardSolved++;

    recalculateSkillLevel(p);
}

void UserProfileEngine::recordQuestionAsked(const std::string& username,
                                            const std::string& /*problemTitle*/,
                                            const std::string& /*mode*/)
{
    std::lock_guard<std::mutex> lock(profileMutex);

    if (!profiles.count(username)) return;
    profiles[username].totalQuestionsAsked++;
}

// ═══════════════════════════════════════════════════════════════
// Skill Matrix
// ═══════════════════════════════════════════════════════════════

void UserProfileEngine::updateSkillMatrix(const std::string& username,
                                          const std::string& problemTitle,
                                          const std::string& difficulty,
                                          const std::string& topic,
                                          bool               userOverrode)
{
    std::lock_guard<std::mutex> lock(profileMutex);

    if (!profiles.count(username)) return;

    UserProfile& p = profiles[username];

    if (!p.isLoaded || p.userId <= 0)
    {
        std::cerr << "[UserProfileEngine] updateSkillMatrix: profile not loaded.\n";
        return;
    }

    SkillMatrixEntry entry;
    entry.problemTitle = problemTitle;
    entry.difficulty   = difficulty;
    entry.topic        = topic;
    entry.solvedAt     = getCurrentTimestamp();
    entry.userOverrode = userOverrode;

    p.skillMatrixHistory.push_back(entry);

    std::string uidStr = std::to_string(p.userId);
    const char* params[6] = {
        uidStr.c_str(), problemTitle.c_str(), difficulty.c_str(),
        topic.c_str(), entry.solvedAt.c_str(),
        userOverrode ? "TRUE" : "FALSE"
    };

    PGresult* res = PQexecParams(db.getConnection(),
        "INSERT INTO skill_matrix (user_id, problem_title, difficulty, topic, solved_at, user_overrode) "
        "VALUES ($1, $2, $3, $4, $5, $6)",
        6, nullptr, params, nullptr, nullptr, 0);
    if (res) PQclear(res);
}

std::vector<SkillMatrixEntry>
UserProfileEngine::getSkillMatrixHistory(const std::string& username)
{
    std::lock_guard<std::mutex> lock(profileMutex);

    if (!profiles.count(username)) return {};
    return profiles[username].skillMatrixHistory;
}

// ═══════════════════════════════════════════════════════════════
// Notes
// ═══════════════════════════════════════════════════════════════

void UserProfileEngine::saveNote(const std::string& username,
                                 const std::string& noteText)
{
    std::lock_guard<std::mutex> lock(profileMutex);

    if (!profiles.count(username) || noteText.empty()) return;

    UserProfile& p = profiles[username];

    std::string ts = getCurrentTimestamp();
    p.notes.emplace_back(ts, noteText);

    if (!p.isLoaded || p.userId <= 0) return;

    std::string uidStr = std::to_string(p.userId);
    const char* params[3] = { uidStr.c_str(), ts.c_str(), noteText.c_str() };

    PGresult* res = PQexecParams(db.getConnection(),
        "INSERT INTO user_notes (user_id, created_at, note_text) VALUES ($1, $2, $3)",
        3, nullptr, params, nullptr, nullptr, 0);
    if (res) PQclear(res);
}

std::string UserProfileEngine::loadNotes(const std::string& username)
{
    std::lock_guard<std::mutex> lock(profileMutex);

    if (!profiles.count(username)) return "";

    const UserProfile& p = profiles.at(username);
    std::string result;

    for (const NoteEntry& note : p.notes)
        result += "[" + note.timestamp + "] " + note.text + "\n";

    return result;
}

// ═══════════════════════════════════════════════════════════════
// Query Helpers
// ═══════════════════════════════════════════════════════════════

SkillLevel UserProfileEngine::getSkillLevel(const std::string& username)
{
    std::lock_guard<std::mutex> lock(profileMutex);
    if (!profiles.count(username)) return SkillLevel::Beginner;
    return profiles[username].skillLevel;
}

std::vector<std::string> UserProfileEngine::getWeakAreas(const std::string& username)
{
    std::lock_guard<std::mutex> lock(profileMutex);
    if (!profiles.count(username)) return {};
    return profiles[username].weakAreas;
}

int UserProfileEngine::getRecommendedHintLimit(const std::string& username)
{
    std::lock_guard<std::mutex> lock(profileMutex);
    if (!profiles.count(username)) return 3;

    switch (profiles[username].skillLevel)
    {
        case SkillLevel::Master:       return 2;
        case SkillLevel::Intermediate: return 3;
        case SkillLevel::Beginner:     return 5;
        default:                       return 3;
    }
}

// ═══════════════════════════════════════════════════════════════
// Display
// ═══════════════════════════════════════════════════════════════

void UserProfileEngine::printProfile(const std::string& username)
{
    std::lock_guard<std::mutex> lock(profileMutex);

    if (!profiles.count(username))
    {
        std::cout << "[UserProfileEngine] Profile not found: " << username << "\n";
        return;
    }

    const UserProfile& p = profiles.at(username);

    std::cout << "\n════════════════════════════════════════\n";
    std::cout << "  USER PROFILE: " << p.username << "\n";
    std::cout << "════════════════════════════════════════\n";
    std::cout << "  Skill Level  : " << skillLevelToString(p.skillLevel) << "\n";
    std::cout << "  Easy Solved  : " << p.easySolved   << "\n";
    std::cout << "  Medium Solved: " << p.mediumSolved << "\n";
    std::cout << "  Hard Solved  : " << p.hardSolved   << "\n";
    std::cout << "  Total Solved : " << p.totalProblemsSolved << "\n";
    std::cout << "  Hints Used   : " << p.totalHintsUsed << "\n";
    std::cout << "  Sessions     : " << p.totalSessions  << "\n";
    std::cout << "  Avg Hints/P  : " << p.averageHintsPerProblem << "\n";
    std::cout << "  Member Since : " << p.createdAt << "\n";
    std::cout << "  Last Login   : " << p.lastLogin  << "\n";

    if (!p.weakAreas.empty())
    {
        std::cout << "  Weak Topics  : ";
        for (const auto& t : p.weakAreas) std::cout << t << " ";
        std::cout << "\n";
    }

    if (!p.strongAreas.empty())
    {
        std::cout << "  Strong Topics: ";
        for (const auto& t : p.strongAreas) std::cout << t << " ";
        std::cout << "\n";
    }

    std::cout << "════════════════════════════════════════\n\n";
}

std::string UserProfileEngine::skillLevelToString(SkillLevel level)
{
    switch (level)
    {
        case SkillLevel::Master:       return "Master";
        case SkillLevel::Intermediate: return "Intermediate";
        case SkillLevel::Beginner:     return "Beginner";
        default:                       return "Beginner";
    }
}