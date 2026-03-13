#include "KnowledgeRetriever.h"
#include <iostream>
#include <algorithm>
#include <cmath>
#include <sstream>

// ═══════════════════════════════════════════════════════════════
// Constructor / Destructor
// ═══════════════════════════════════════════════════════════════

KnowledgeRetriever::KnowledgeRetriever(DBConnection& dbConn,
                                       EmbeddingEngine& embedder)
    : db(dbConn), embeddingEngine(embedder), cacheLoaded(false)
{}

KnowledgeRetriever::~KnowledgeRetriever() {}

// ═══════════════════════════════════════════════════════════════
// Safe Integer Parser
// ═══════════════════════════════════════════════════════════════

int KnowledgeRetriever::safeStoi(const char* value, int defaultVal)
{
    if (!value || value[0] == '\0') return defaultVal;

    try
    {
        return std::stoi(value);
    }
    catch (const std::exception& e)
    {
        std::cerr << "[KnowledgeRetriever] safeStoi failed for '"
                  << value << "': " << e.what() << "\n";
        return defaultVal;
    }
}

// ═══════════════════════════════════════════════════════════════
// HTML / Text Helpers
// ═══════════════════════════════════════════════════════════════

std::string KnowledgeRetriever::stripHTML(const std::string& html)
{
    std::string result;
    result.reserve(html.size());
    bool inTag = false;

    for (size_t i = 0; i < html.size(); i++)
    {
        char c = html[i];

        if (c == '<')
        {
            inTag = true;
            result += ' ';
            continue;
        }

        if (c == '>')
        {
            inTag = false;
            continue;
        }

        if (inTag) continue;

        if (c == '&')
        {
            if (i + 3 < html.size() && html.substr(i, 4) == "&lt;")
                { result += '<'; i += 3; }
            else if (i + 3 < html.size() && html.substr(i, 4) == "&gt;")
                { result += '>'; i += 3; }
            else if (i + 4 < html.size() && html.substr(i, 5) == "&amp;")
                { result += '&'; i += 4; }
            else if (i + 5 < html.size() && html.substr(i, 6) == "&nbsp;")
                { result += ' '; i += 5; }
            else if (i + 5 < html.size() && html.substr(i, 6) == "&quot;")
                { result += '"'; i += 5; }
            else if (i + 5 < html.size() && html.substr(i, 6) == "&apos;")
                { result += '\''; i += 5; }
            else if (i + 1 < html.size() && html[i + 1] == '#')
            {
                size_t semicolon = html.find(';', i);
                if (semicolon != std::string::npos && semicolon - i < 10)
                {
                    std::string numStr = html.substr(i + 2, semicolon - i - 2);
                    int codepoint = 0;
                    try
                    {
                        if (!numStr.empty() && (numStr[0] == 'x' || numStr[0] == 'X'))
                            codepoint = std::stoi(numStr.substr(1), nullptr, 16);
                        else
                            codepoint = std::stoi(numStr);
                    }
                    catch (...) { codepoint = 0; }

                    if (codepoint > 0 && codepoint < 128)
                        result += (char)codepoint;
                    else
                        result += ' ';

                    i = semicolon;
                }
                else
                {
                    result += c;
                }
            }
            else
            {
                result += c;
            }
        }
        else
        {
            result += c;
        }
    }

    std::string cleaned;
    cleaned.reserve(result.size());
    bool lastSpace = false;

    for (char c : result)
    {
        if (c == '\n' || c == '\r' || c == '\t') c = ' ';
        if (c == ' ' && lastSpace) continue;
        lastSpace = (c == ' ');
        cleaned += c;
    }

    return cleaned;
}

std::string KnowledgeRetriever::extractExamples(const std::string& content)
{
    size_t pos = content.find("Example");
    if (pos == std::string::npos) return "";

    size_t end = content.find("Constraints", pos);

    if (end == std::string::npos)
        end = content.find("Follow-up", pos);

    if (end == std::string::npos)
        end = content.find("Note:", pos);

    if (end == std::string::npos)
        end = std::min(pos + 1000, content.size());

    if (end > content.size())
        end = content.size();

    return content.substr(pos, end - pos);
}

std::string KnowledgeRetriever::extractConstraints(const std::string& content)
{
    size_t start = content.find("Constraints");
    if (start == std::string::npos) return "";

    size_t end = content.find("Follow-up", start);

    if (end == std::string::npos)
        end = content.find("Note:", start);

    if (end == std::string::npos)
        end = std::min(start + 800, content.size());

    if (end > content.size())
        end = content.size();

    return content.substr(start, end - start);
}

// ═══════════════════════════════════════════════════════════════
// Fetch By ID
// ═══════════════════════════════════════════════════════════════

ProblemData KnowledgeRetriever::fetchProblemById(int probId)
{
    {
        std::lock_guard<std::mutex> lock(cacheMutex);
        auto it = problemCache.find(probId);
        if (it != problemCache.end() && !it->second.content.empty())
            return it->second;
    }

    ProblemData problem;
    if (!db.isConnected()) return problem;

    std::string idStr = std::to_string(probId);
    const char* paramValues[1] = { idStr.c_str() };

    PGresult* res = db.executeParams(
        "SELECT problem_id, title, slug, difficulty, content "
        "FROM leetcode_problems WHERE problem_id = $1",
        1, paramValues);

    if (res && PQresultStatus(res) == PGRES_TUPLES_OK && PQntuples(res) > 0)
    {
        problem.probId       = probId;
        problem.title        = PQgetvalue(res, 0, 1);
        problem.slug         = PQgetvalue(res, 0, 2);
        problem.difficulty   = PQgetvalue(res, 0, 3);
        problem.content      = PQgetvalue(res, 0, 4) ? PQgetvalue(res, 0, 4) : "";
        problem.cleanContent = stripHTML(problem.content);
        problem.examples     = extractExamples(problem.cleanContent);
        problem.constraints  = extractConstraints(problem.cleanContent);

        std::lock_guard<std::mutex> lock(cacheMutex);

        if (problemCache.count(probId) && !problemCache[probId].embedding.empty())
            problem.embedding = problemCache[probId].embedding;

        problemCache[probId] = problem;
    }

    if (res) PQclear(res);
    return problem;
}

// ═══════════════════════════════════════════════════════════════
// Fetch By Title
// ═══════════════════════════════════════════════════════════════

ProblemData KnowledgeRetriever::fetchProblemByTitle(const std::string& title)
{
    ProblemData problem;
    if (!db.isConnected()) return problem;

    const char* paramValues[1] = { title.c_str() };

    PGresult* res = db.executeParams(
        "SELECT problem_id, title, slug, difficulty, content "
        "FROM leetcode_problems WHERE LOWER(title) = LOWER($1)",
        1, paramValues);

    if (res && PQresultStatus(res) == PGRES_TUPLES_OK && PQntuples(res) > 0)
    {
        problem.probId       = safeStoi(PQgetvalue(res, 0, 0), -1);
        problem.title        = PQgetvalue(res, 0, 1);
        problem.slug         = PQgetvalue(res, 0, 2);
        problem.difficulty   = PQgetvalue(res, 0, 3);
        problem.content      = PQgetvalue(res, 0, 4) ? PQgetvalue(res, 0, 4) : "";
        problem.cleanContent = stripHTML(problem.content);
        problem.examples     = extractExamples(problem.cleanContent);
        problem.constraints  = extractConstraints(problem.cleanContent);

        std::lock_guard<std::mutex> lock(cacheMutex);

        if (problemCache.count(problem.probId) &&
            !problemCache[problem.probId].embedding.empty())
            problem.embedding = problemCache[problem.probId].embedding;

        problemCache[problem.probId] = problem;
    }

    if (res) PQclear(res);
    return problem;
}

// ═══════════════════════════════════════════════════════════════
// Load All Problems To Cache (Metadata Only)
// ═══════════════════════════════════════════════════════════════

void KnowledgeRetriever::loadAllProblemsToCache()
{
    if (!db.isConnected()) return;

    std::cout << "[KnowledgeRetriever] Loading problems from DB into cache...\n";

    PGresult* res = db.executeQuery(
        "SELECT problem_id, title, slug, difficulty "
        "FROM leetcode_problems ORDER BY problem_id");

    if (!res || PQresultStatus(res) != PGRES_TUPLES_OK)
    {
        std::cerr << "[KnowledgeRetriever] loadAllProblemsToCache failed.\n";
        if (res) PQclear(res);
        return;
    }

    int count = PQntuples(res);

    {
        std::lock_guard<std::mutex> lock(cacheMutex);

        for (int i = 0; i < count; i++)
        {
            ProblemData p;
            p.probId     = safeStoi(PQgetvalue(res, i, 0), -1);
            p.title      = PQgetvalue(res, i, 1);
            p.slug       = PQgetvalue(res, i, 2);
            p.difficulty = PQgetvalue(res, i, 3);

            if (p.probId > 0)
                problemCache[p.probId] = p;
        }
    }

    PQclear(res);
    cacheLoaded = true;

    std::cout << "[KnowledgeRetriever] Cache ready: " << count
              << " problems loaded (metadata only).\n";
}

// ═══════════════════════════════════════════════════════════════
// Generate & Store Embeddings — Checkpoint Safe
// ═══════════════════════════════════════════════════════════════

void KnowledgeRetriever::generateAndStoreEmbeddings()
{
    if (!db.isConnected()) return;

    if (!embeddingEngine.isReady())
    {
        std::cerr << "[KnowledgeRetriever] EmbeddingEngine not ready — "
                     "cannot generate embeddings.\n";
        return;
    }

    PGresult* res = db.executeQuery(
        "SELECT problem_id, title FROM leetcode_problems "
        "WHERE embedding IS NULL ORDER BY problem_id");

    if (!res || PQresultStatus(res) != PGRES_TUPLES_OK)
    {
        std::cerr << "[KnowledgeRetriever] Failed to fetch problems for embedding.\n";
        if (res) PQclear(res);
        return;
    }

    int total = PQntuples(res);

    if (total == 0)
    {
        std::cout << "[KnowledgeRetriever] All embeddings already generated.\n";
        PQclear(res);
        return;
    }

    PGresult* countRes = db.executeQuery(
        "SELECT COUNT(*) FROM leetcode_problems");
    int grandTotal = 3864;
    if (countRes && PQresultStatus(countRes) == PGRES_TUPLES_OK)
        grandTotal = safeStoi(PQgetvalue(countRes, 0, 0), 3864);
    if (countRes) PQclear(countRes);

    int alreadyDone = grandTotal - total;
    std::cout << "[KnowledgeRetriever] Generating embeddings for " << total
              << " problems (+" << alreadyDone << " already done)...\n";

    for (int i = 0; i < total; i++)
    {
        int         pid   = safeStoi(PQgetvalue(res, i, 0), -1);
        std::string title = PQgetvalue(res, i, 1);

        if (pid <= 0) continue;

        std::vector<float> emb = embeddingEngine.generateEmbedding(title);

        bool allZero = true;
        for (float v : emb)
        {
            if (v != 0.0f) { allZero = false; break; }
        }

        if (allZero)
        {
            std::cerr << "  [SKIP] problem " << pid
                      << ": zero embedding (engine error)\n";
            continue;
        }

        std::ostringstream oss;
        oss << "[";
        for (size_t j = 0; j < emb.size(); j++)
        {
            oss << emb[j];
            if (j + 1 < emb.size()) oss << ",";
        }
        oss << "]";
        std::string vecStr = oss.str();
        std::string pidStr = std::to_string(pid);

        const char* params[2] = { vecStr.c_str(), pidStr.c_str() };

        PGresult* upd = db.executeParams(
            "UPDATE leetcode_problems SET embedding = $1::vector "
            "WHERE problem_id = $2",
            2, params);

        if (!upd || PQresultStatus(upd) != PGRES_COMMAND_OK)
            std::cerr << "  [FAIL] problem " << pid << "\n";

        if (upd) PQclear(upd);

        int current = alreadyDone + i + 1;
        if (current % 100 == 0 || current == grandTotal)
            std::cout << "  [" << current << "/" << grandTotal << "] done\n";
    }

    PQclear(res);
    std::cout << "[KnowledgeRetriever] Embedding generation complete.\n";
}

// ═══════════════════════════════════════════════════════════════
// Similarity Search
// ═══════════════════════════════════════════════════════════════

std::vector<SimilarProblem> KnowledgeRetriever::findSimilarProblems(
    const std::string& query, int topN)
{
    std::vector<SimilarProblem> results;

    if (!db.isConnected())
    {
        std::cerr << "[KnowledgeRetriever] DB not connected for similarity search.\n";
        return results;
    }

    if (!embeddingEngine.isReady())
    {
        std::cerr << "[KnowledgeRetriever] EmbeddingEngine not ready — "
                     "cannot search.\n";
        return results;
    }

    std::vector<float> queryEmb = embeddingEngine.generateEmbedding(query);

    bool allZero = true;
    for (float v : queryEmb)
    {
        if (v != 0.0f) { allZero = false; break; }
    }

    if (allZero)
    {
        std::cerr << "[KnowledgeRetriever] Query embedding is zero — "
                     "cannot search.\n";
        return results;
    }

    std::ostringstream oss;
    oss << "[";
    for (size_t i = 0; i < queryEmb.size(); i++)
    {
        oss << queryEmb[i];
        if (i + 1 < queryEmb.size()) oss << ",";
    }
    oss << "]";
    std::string vecStr = oss.str();
    std::string topNStr = std::to_string(topN);

    const char* params[2] = { vecStr.c_str(), topNStr.c_str() };

    // FIX: Lowered threshold from 0.45 to 0.65 cosine distance
    //      (similarity > 0.35 instead of > 0.55)
    //      This allows description-based queries to match title embeddings
    PGresult* res = db.executeParams(
        "SELECT problem_id, title, difficulty, "
        "1 - (embedding <=> $1::vector) AS similarity "
        "FROM leetcode_problems "
        "WHERE embedding IS NOT NULL "
        "AND (embedding <=> $1::vector) < 0.65 "
        "ORDER BY embedding <=> $1::vector ASC "
        "LIMIT $2",
        2, params);

    if (res && PQresultStatus(res) == PGRES_TUPLES_OK)
    {
        int rows = PQntuples(res);

        for (int i = 0; i < rows; i++)
        {
            SimilarProblem sp;
            sp.probId          = safeStoi(PQgetvalue(res, i, 0), -1);
            sp.title           = PQgetvalue(res, i, 1);
            sp.difficulty      = PQgetvalue(res, i, 2);

            const char* simVal = PQgetvalue(res, i, 3);
            sp.similarityScore = 0.0f;
            if (simVal && simVal[0] != '\0')
            {
                try { sp.similarityScore = std::stof(simVal); }
                catch (...) { sp.similarityScore = 0.0f; }
            }

            if (sp.probId > 0)
                results.push_back(sp);
        }
    }

    if (res) PQclear(res);

    return results;
}

std::vector<std::string> KnowledgeRetriever::getSimilarProblemTitles(
    const std::string& query, int topN)
{
    std::vector<std::string> titles;
    auto similar = findSimilarProblems(query, topN);

    if (similar.empty())
    {
        std::cout << "[KnowledgeRetriever] No similar problems found "
                     "above threshold.\n";
        return titles;
    }

    for (const auto& sp : similar)
    {
        int pct = (int)(sp.similarityScore * 100.0f);
        titles.push_back(
            sp.title + " [" + sp.difficulty + "] ("
            + std::to_string(pct) + "%)");
    }

    return titles;
}

// ═══════════════════════════════════════════════════════════════
// Detect Problem From Query
// ══���════════════════════════════════════════════════════════════

// FIX: Three-layer detection strategy:
//   1. Extract keywords from the query and try direct title match in DB
//   2. Scan in-memory cache for title substring match
//   3. Fall back to embedding similarity search (lowered threshold)
ProblemData KnowledgeRetriever::detectProblemFromQuery(
    const std::string& userQuery)
{
    // ── Layer 1: Try keyword-based DB title search ────────────
    //   Extract meaningful words and search with ILIKE
    {
        // Build a search pattern from the query
        // Look for common problem keywords in the query
        std::vector<std::string> keywords;
        std::istringstream iss(userQuery);
        std::string word;

        while (iss >> word)
        {
            // Clean the word: remove punctuation
            std::string clean;
            for (char c : word)
            {
                if (std::isalnum(c)) clean += std::tolower(c);
            }

            // Skip very short or common words
            if (clean.size() <= 2) continue;
            if (clean == "given" || clean == "the" || clean == "and" ||
                clean == "that" || clean == "for" || clean == "you" ||
                clean == "may" || clean == "can" || clean == "are" ||
                clean == "with" || clean == "from" || clean == "each" ||
                clean == "have" || clean == "has" || clean == "not" ||
                clean == "this" || clean == "will" || clean == "would" ||
                clean == "return" || clean == "input" || clean == "output" ||
                clean == "example" || clean == "assume" || clean == "exactly" ||
                clean == "one" || clean == "two" || clean == "such" ||
                clean == "integers" || clean == "integer" || clean == "number" ||
                clean == "numbers" || clean == "find" || clean == "array")
                continue;

            keywords.push_back(clean);
        }

        // Try searching DB with top keywords using ILIKE
        if (keywords.size() >= 2)
        {
            // Build a query: title ILIKE '%keyword1%' AND title ILIKE '%keyword2%'
            // Use top 3 most unique keywords
            int maxKeywords = std::min((int)keywords.size(), 3);

            std::string sqlQuery =
                "SELECT problem_id, title, slug, difficulty, content "
                "FROM leetcode_problems WHERE ";

            for (int i = 0; i < maxKeywords; i++)
            {
                if (i > 0) sqlQuery += " AND ";
                sqlQuery += "LOWER(title) LIKE '%" + keywords[i] + "%'";
            }
            sqlQuery += " LIMIT 1";

            PGresult* res = db.executeQuery(sqlQuery.c_str());

            if (res && PQresultStatus(res) == PGRES_TUPLES_OK && PQntuples(res) > 0)
            {
                ProblemData problem;
                problem.probId       = safeStoi(PQgetvalue(res, 0, 0), -1);
                problem.title        = PQgetvalue(res, 0, 1);
                problem.slug         = PQgetvalue(res, 0, 2);
                problem.difficulty   = PQgetvalue(res, 0, 3);
                problem.content      = PQgetvalue(res, 0, 4) ? PQgetvalue(res, 0, 4) : "";
                problem.cleanContent = stripHTML(problem.content);
                problem.examples     = extractExamples(problem.cleanContent);
                problem.constraints  = extractConstraints(problem.cleanContent);

                PQclear(res);

                std::lock_guard<std::mutex> lock(cacheMutex);
                if (problemCache.count(problem.probId) &&
                    !problemCache[problem.probId].embedding.empty())
                    problem.embedding = problemCache[problem.probId].embedding;
                problemCache[problem.probId] = problem;

                return problem;
            }
            if (res) PQclear(res);
        }
    }

    // ── Layer 2: Scan in-memory cache for title substring match ──
    {
        std::lock_guard<std::mutex> lock(cacheMutex);

        // Convert query to lowercase for comparison
        std::string lowerQuery = userQuery;
        std::transform(lowerQuery.begin(), lowerQuery.end(),
                       lowerQuery.begin(), ::tolower);

        int bestId = -1;
        int bestMatchLen = 0;

        for (const auto& pair : problemCache)
        {
            const ProblemData& p = pair.second;
            std::string lowerTitle = p.title;
            std::transform(lowerTitle.begin(), lowerTitle.end(),
                           lowerTitle.begin(), ::tolower);

            // Check if title appears as substring in query
            if (lowerQuery.find(lowerTitle) != std::string::npos)
            {
                // Prefer longer title matches (more specific)
                if ((int)lowerTitle.size() > bestMatchLen)
                {
                    bestMatchLen = (int)lowerTitle.size();
                    bestId = p.probId;
                }
            }
        }

        if (bestId > 0)
        {
            // Unlock before calling fetchProblemById (it does its own locking)
            cacheMutex.unlock();
            ProblemData detailed = fetchProblemById(bestId);
            cacheMutex.lock(); // Re-lock for the guard destructor
            return detailed;
        }
    }

    // ── Layer 3: Embedding similarity search (relaxed threshold) ──
    auto similar = findSimilarProblems(userQuery, 1);

    if (!similar.empty())
    {
        int targetId = similar[0].probId;

        {
            std::lock_guard<std::mutex> lock(cacheMutex);
            if (problemCache.count(targetId) &&
                problemCache[targetId].content.empty())
            {
                std::cout << "[KnowledgeRetriever] Lazy-loading full content for: "
                          << problemCache[targetId].title << "\n";
            }
        }

        ProblemData detailed = fetchProblemById(targetId);
        return detailed;
    }

    return ProblemData();
}

// ═══════════════════════════════════════════════════════════════
// Custom Problem Detection
// ═══════════════════════════════════════════════════════════════

bool KnowledgeRetriever::isCustomProblem(const std::string& problemStatement)
{
    auto similar = findSimilarProblems(problemStatement, 1);
    return similar.empty();
}