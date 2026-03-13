#pragma once
#include <string>
#include "../Database_module/DBConnection.h"

class LeetCodeImporter
{
public:
    LeetCodeImporter();
    ~LeetCodeImporter();

    // FIX: Check whether the database needs importing.
    //      Returns true if leetcode_problems table is empty or missing.
    bool shouldImport(DBConnection& db);

    // Fetches the full problem list from LeetCode API.
    // FIX: Retry logic, portable CA cert handling, curl_global_init.
    std::string fetchProblemList();

    // Parses JSON and imports problems into the database.
    // FIX: Creates table if not exists, uses parameterized queries,
    //      batched inserts, accurate insert counting.
    bool importToDatabase(DBConnection& db,
                          const std::string& jsonData);

    // FIX: Convenience method — checks, fetches, and imports in one call.
    //      This is what main.cpp should call on startup.
    bool runIfNeeded(DBConnection& db);

private:
    // FIX: Track curl global init state
    bool curlInitialized;

    // FIX: Create the leetcode_problems table if it doesn't exist.
    void createTableIfNotExist(DBConnection& db);
};