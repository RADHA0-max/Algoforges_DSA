#pragma once
#include <string>
#include <vector>
#include <map>
#include <mutex>
#include "ProblemData.h"
#include "../IntentEngine_module/EmbeddingEngine.h"
#include "../IntentEngine_module/SimilarityEngine.h"
#include "../Database_module/DBConnection.h"

class KnowledgeRetriever
{
private:
    DBConnection&    db;
    EmbeddingEngine& embeddingEngine;

    std::map<int, ProblemData> problemCache;
    bool cacheLoaded;

    // FIX: Mutex guards problemCache — prevents data race when
    //      loadAllProblemsToCache() runs while fetchProblemById()
    //      is called from another thread.
    std::mutex cacheMutex;

    // Helpers
    std::string stripHTML(const std::string& html);
    std::string extractExamples(const std::string& content);
    std::string extractConstraints(const std::string& content);

    // FIX: Safe integer parser — prevents crash on corrupt DB values.
    int safeStoi(const char* value, int defaultVal = 0);

public:
    KnowledgeRetriever(DBConnection& dbConn, EmbeddingEngine& embedder);
    ~KnowledgeRetriever();

    // ── Fetch ─────────────────────────────────────────────────
    ProblemData fetchProblemById(int probId);
    ProblemData fetchProblemByTitle(const std::string& title);

    // ── Cache ─────────────────────────────────────────────────
    void loadAllProblemsToCache();
    void generateAndStoreEmbeddings();

    // ── Search ────────────────────────────────────────────────

    // FIX: Two search strategies:
    //   1. pgvector DB search (primary) — uses PostgreSQL's vector extension
    //   2. In-memory fallback — if embeddings are in cache
    std::vector<SimilarProblem> findSimilarProblems(
        const std::string& query, int topN = 5);

    std::vector<std::string> getSimilarProblemTitles(
        const std::string& query, int topN = 4);

    ProblemData detectProblemFromQuery(const std::string& userQuery);

    // ── Getters ───────────────────────────────────────────────
    bool isCacheLoaded() const { return cacheLoaded; }
    int  getCacheSize()  const { return (int)problemCache.size(); }

    // FIX: Uses cached results from last findSimilarProblems call
    //      instead of running the full search a second time.
    bool isCustomProblem(const std::string& problemStatement);
};