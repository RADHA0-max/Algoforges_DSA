#include "LeetCodeImporter.h"
#include <curl/curl.h>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <chrono>
#include "json.hpp"

using json = nlohmann::json;

// ═══════════════════════════════════════════════════════════════
// CURL Write Callback
// ═══════════════════════════════════════════════════════════════

static size_t WriteCallback(void* contents,
                            size_t size,
                            size_t nmemb,
                            std::string* output)
{
    size_t totalSize = size * nmemb;
    output->append(static_cast<char*>(contents), totalSize);
    return totalSize;
}

// ═══════════════════════════════════════════════════════════════
// Constructor / Destructor
// ═══════════════════════════════════════════════════════════════

LeetCodeImporter::LeetCodeImporter()
    : curlInitialized(false)
{
    // FIX: curl_global_init must be called once before any curl_easy_init.
    //      Without this, behavior is undefined — may work by accident
    //      on some platforms but crash or leak on others.
    CURLcode res = curl_global_init(CURL_GLOBAL_ALL);
    if (res != CURLE_OK)
    {
        std::cerr << "[LeetCodeImporter] FATAL: curl_global_init failed: "
                  << curl_easy_strerror(res) << "\n";
    }
    else
    {
        curlInitialized = true;
    }
}

LeetCodeImporter::~LeetCodeImporter()
{
    if (curlInitialized)
    {
        curl_global_cleanup();
        curlInitialized = false;
    }
}

// ═══════════════════════════════════════════════════════════════
// Table Creation
// ═══════════════════════════════════════════════════════════════

// FIX: Creates the leetcode_problems table if it doesn't exist.
//      Without this, a fresh database would fail every INSERT with
//      "relation does not exist" and silently skip all 3864 problems.
void LeetCodeImporter::createTableIfNotExist(DBConnection& db)
{
    std::string sql = R"(
        CREATE TABLE IF NOT EXISTS leetcode_problems (
            problem_id   INT PRIMARY KEY,
            title        VARCHAR(256) NOT NULL,
            slug         VARCHAR(256) NOT NULL,
            difficulty   VARCHAR(16)  NOT NULL DEFAULT 'Unknown',
            topics       TEXT         NOT NULL DEFAULT '',
            created_at   TIMESTAMP    NOT NULL DEFAULT NOW()
        );
    )";

    PGresult* res = db.executeQuery(sql);
    if (res) PQclear(res);
}

// ═══════════════════════════════════════════════════════════════
// Empty Check
// ═══════════════════════════════════════════════════════════════

// FIX: Checks whether the database needs importing.
//      The architecture requires: "If database is empty → run importer"
//      Previously there was no way for main.cpp to determine this.
bool LeetCodeImporter::shouldImport(DBConnection& db)
{
    if (!db.isConnected())
    {
        std::cerr << "[LeetCodeImporter] DB not connected — cannot check.\n";
        return false;
    }

    // Ensure table exists first
    createTableIfNotExist(db);

    PGresult* res = db.executeQuery(
        "SELECT COUNT(*) FROM leetcode_problems;");

    if (!res || PQresultStatus(res) != PGRES_TUPLES_OK || PQntuples(res) == 0)
    {
        if (res) PQclear(res);
        return true;   // Can't check — assume import needed
    }

    int count = 0;
    const char* val = PQgetvalue(res, 0, 0);
    if (val && val[0] != '\0')
    {
        try { count = std::stoi(val); }
        catch (...) { count = 0; }
    }
    PQclear(res);

    if (count == 0)
    {
        std::cout << "[LeetCodeImporter] Database is empty — import needed.\n";
        return true;
    }

    std::cout << "[LeetCodeImporter] Database has " << count
              << " problems — import not needed.\n";
    return false;
}

// ═══════════════════════════════════════════════════════════════
// Fetch Problem List (with Retry)
// ═══════════════════════════════════════════════════════════════

std::string LeetCodeImporter::fetchProblemList()
{
    if (!curlInitialized)
    {
        std::cerr << "[LeetCodeImporter] CURL not initialized.\n";
        return "";
    }

    const int MAX_RETRIES = 3;
    const int RETRY_DELAY_MS = 3000;

    for (int attempt = 1; attempt <= MAX_RETRIES; attempt++)
    {
        CURL* curl = curl_easy_init();

        if (!curl)
        {
            std::cerr << "[LeetCodeImporter] curl_easy_init failed "
                      << "(attempt " << attempt << "/" << MAX_RETRIES << ").\n";

            if (attempt < MAX_RETRIES)
                std::this_thread::sleep_for(std::chrono::milliseconds(RETRY_DELAY_MS));

            continue;
        }

        std::string responseData;

        curl_easy_setopt(curl, CURLOPT_URL,
            "https://leetcode.com/api/problems/all/");

        curl_easy_setopt(curl, CURLOPT_USERAGENT,
            "Mozilla/5.0 (compatible; AlgoForges/1.0)");

        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 60L);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);

        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &responseData);

        // FIX: Cross-platform CA certificate handling.
        //      The hardcoded "C:\\curl\\cacert.pem" only works on ONE
        //      Windows machine. On Linux/macOS, let the system handle it.
#ifdef _WIN32
        // On Windows, try common locations or let curl find it
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
        // Let curl use its built-in CA bundle or system store
        // If you need a specific path, use an environment variable:
        const char* caPath = std::getenv("CURL_CA_BUNDLE");
        if (caPath)
            curl_easy_setopt(curl, CURLOPT_CAINFO, caPath);
#else
        // Linux/macOS — system CA store works automatically
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
#endif

        std::cout << "[LeetCodeImporter] Fetching problems from LeetCode "
                  << "(attempt " << attempt << "/" << MAX_RETRIES << ")...\n";

        CURLcode res = curl_easy_perform(curl);

        if (res != CURLE_OK)
        {
            std::cerr << "[LeetCodeImporter] curl error: "
                      << curl_easy_strerror(res) << "\n";

            curl_easy_cleanup(curl);

            if (attempt < MAX_RETRIES)
            {
                std::cerr << "[LeetCodeImporter] Retrying in "
                          << RETRY_DELAY_MS << "ms...\n";
                std::this_thread::sleep_for(
                    std::chrono::milliseconds(RETRY_DELAY_MS));
            }

            continue;
        }

        long httpCode = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
        curl_easy_cleanup(curl);

        // FIX: Handle rate limiting (429) and server errors (5xx) with retry
        if (httpCode == 429 || httpCode >= 500)
        {
            std::cerr << "[LeetCodeImporter] HTTP " << httpCode
                      << " — retryable error.\n";

            if (attempt < MAX_RETRIES)
            {
                int delay = RETRY_DELAY_MS * attempt;   // exponential-ish backoff
                std::cerr << "[LeetCodeImporter] Retrying in "
                          << delay << "ms...\n";
                std::this_thread::sleep_for(
                    std::chrono::milliseconds(delay));
            }

            continue;
        }

        if (httpCode != 200)
        {
            std::cerr << "[LeetCodeImporter] HTTP request failed. Code: "
                      << httpCode << "\n";
            return "";
        }

        std::cout << "[LeetCodeImporter] Response size: "
                  << responseData.size() << " bytes.\n";

        return responseData;
    }

    std::cerr << "[LeetCodeImporter] FATAL: All fetch attempts failed.\n";
    return "";
}

// ═══════════════════════════════════════════════════════════════
// Import to Database (Parameterized + Batched)
// ═══════════════════════════════════════════════════════════════

bool LeetCodeImporter::importToDatabase(DBConnection& db,
                                        const std::string& jsonData)
{
    if (!db.isConnected())
    {
        std::cerr << "[LeetCodeImporter] Database not connected.\n";
        return false;
    }

    // Ensure table exists
    createTableIfNotExist(db);

    // ── Parse JSON ────────────────────────────────────────────────
    json root;

    try
    {
        root = json::parse(jsonData);
    }
    catch (const json::parse_error& e)
    {
        // FIX: Catch specific exception — don't swallow std::bad_alloc
        //      or other critical errors.
        std::cerr << "[LeetCodeImporter] JSON parse error: "
                  << e.what() << "\n";
        return false;
    }

    if (!root.contains("stat_status_pairs"))
    {
        std::cerr << "[LeetCodeImporter] Invalid JSON structure — "
                     "missing 'stat_status_pairs'.\n";
        return false;
    }

    auto problems = root["stat_status_pairs"];

    int total    = (int)problems.size();
    int inserted = 0;
    int skipped  = 0;
    int existing = 0;

    std::cout << "[LeetCodeImporter] Total problems in API: " << total << "\n";

    // ── Begin transaction for batch performance ───────────────────
    // FIX: Wrap all inserts in a single transaction — 3864 individual
    //      commits on a remote Neon database could take minutes.
    //      A single transaction reduces this to seconds.
    PGresult* beginRes = db.executeQuery("BEGIN;");
    if (beginRes) PQclear(beginRes);

    for (auto& item : problems)
    {
        if (!item.contains("stat"))
        {
            skipped++;
            continue;
        }

        auto stat = item["stat"];

        int problemId = stat.value("frontend_question_id", 0);
        std::string title = stat.value("question__title", "");
        std::string slug  = stat.value("question__title_slug", "");

        if (problemId == 0 || title.empty())
        {
            skipped++;
            continue;
        }

        int diffLevel = 0;
        if (item.contains("difficulty") && item["difficulty"].contains("level"))
            diffLevel = item["difficulty"].value("level", 0);

        std::string difficulty =
            diffLevel == 1 ? "Easy" :
            diffLevel == 2 ? "Medium" :
            diffLevel == 3 ? "Hard" : "Unknown";

        // FIX: Parameterized query — prevents SQL injection from
        //      malformed LeetCode titles (third-party data).
        std::string pidStr = std::to_string(problemId);

        const char* paramValues[4] = {
            pidStr.c_str(),
            title.c_str(),
            slug.c_str(),
            difficulty.c_str()
        };

        PGresult* res = db.executeParams(
            "INSERT INTO leetcode_problems (problem_id, title, slug, difficulty) "
            "VALUES ($1::int, $2, $3, $4) "
            "ON CONFLICT (problem_id) DO NOTHING",
            4, paramValues);

        if (res)
        {
            // FIX: Check actual rows affected to get accurate insert count.
            //      ON CONFLICT DO NOTHING returns PGRES_COMMAND_OK with
            //      "0" affected rows when the row already exists.
            const char* affected = PQcmdTuples(res);
            if (affected && affected[0] == '1')
                inserted++;
            else
                existing++;

            PQclear(res);
        }
        else
        {
            skipped++;
        }

        // Progress feedback every 500 problems
        if ((inserted + existing + skipped) % 500 == 0)
        {
            std::cout << "  [" << (inserted + existing + skipped)
                      << "/" << total << "] processed...\n";
        }
    }

    // ── Commit transaction ────────────────────────────────────────
    PGresult* commitRes = db.executeQuery("COMMIT;");
    if (commitRes) PQclear(commitRes);

    std::cout << "\n[LeetCodeImporter] Import complete:\n";
    std::cout << "  New:      " << inserted << "\n";
    std::cout << "  Existing: " << existing << "\n";
    std::cout << "  Skipped:  " << skipped  << "\n";

    return true;
}

// ═══════════════════════════════════════════════════════════════
// Convenience: Check + Fetch + Import
// ═══════════════════════════════════════════════════════════════

// FIX: Single entry point for main.cpp — checks if import is needed,
//      fetches from API, and imports. Matches the architecture requirement:
//      "If database is empty → run importer → fetch → store"
bool LeetCodeImporter::runIfNeeded(DBConnection& db)
{
    if (!shouldImport(db))
        return true;   // Already populated — success

    std::string jsonData = fetchProblemList();

    if (jsonData.empty())
    {
        std::cerr << "[LeetCodeImporter] Failed to fetch problem list.\n";
        return false;
    }

    return importToDatabase(db, jsonData);
}