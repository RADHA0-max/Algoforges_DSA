#include "DBConnection.h"
#include <thread>
#include <chrono>

// ═══════════════════════════════════════════════════════════════
// Constructor / Destructor
// ═══════════════════════════════════════════════════════════════

DBConnection::DBConnection(const std::string& connectionString)
    : conn(nullptr),
      connInfo(connectionString)
{
}

DBConnection::~DBConnection()
{
    disconnect();
}

// ═══════════════════════════════════════════════════════════════
// Internal Helpers
// ═══════════════════════════════════════════════════════════════

// FIX: Internal check — only called while dbMutex is already held.
//      Never acquires the lock itself, eliminating deadlock risk.
bool DBConnection::isConnectedUnsafe() const
{
    if (conn == nullptr)
        return false;

    return PQstatus(conn) == CONNECTION_OK;
}

// FIX: Auto-reconnect — attempts to re-establish a lost connection.
//      PostgreSQL's PQreset() closes the existing connection and
//      creates a new one using the same connection parameters.
//      Retries up to 3 times with 1-second delay between attempts.
//      Must be called while dbMutex is held.
bool DBConnection::tryReconnect()
{
    const int MAX_RETRIES = 3;
    const int RETRY_DELAY_MS = 1000;

    for (int attempt = 1; attempt <= MAX_RETRIES; attempt++)
    {
        std::cerr << "[DBConnection] Reconnect attempt " << attempt
                  << "/" << MAX_RETRIES << "...\n";

        if (conn != nullptr)
        {
            PQreset(conn);

            if (PQstatus(conn) == CONNECTION_OK)
            {
                std::cout << "[DBConnection] Reconnected successfully.\n";
                return true;
            }
        }
        else
        {
            // conn was nullptr — try fresh connect
            conn = PQconnectdb(connInfo.c_str());

            if (conn && PQstatus(conn) == CONNECTION_OK)
            {
                std::cout << "[DBConnection] Reconnected successfully (fresh).\n";
                return true;
            }

            if (conn)
            {
                PQfinish(conn);
                conn = nullptr;
            }
        }

        if (attempt < MAX_RETRIES)
        {
            std::cerr << "[DBConnection] Retry in " << RETRY_DELAY_MS << "ms...\n";
            std::this_thread::sleep_for(std::chrono::milliseconds(RETRY_DELAY_MS));
        }
    }

    std::cerr << "[DBConnection] FATAL: All reconnect attempts failed.\n";
    return false;
}

// ═══════════════════════════════════════════════════════════════
// Connect / Disconnect
// ═══════════════════════════════════════════════════════════════

bool DBConnection::connect()
{
    std::lock_guard<std::mutex> lock(dbMutex);

    // FIX: Don't reconnect if already connected
    if (isConnectedUnsafe())
    {
        std::cout << "[DBConnection] Already connected.\n";
        return true;
    }

    // FIX: If conn exists but is bad, clean it up first
    if (conn != nullptr)
    {
        PQfinish(conn);
        conn = nullptr;
    }

    // FIX: Retry logic on initial connection — network may be slow
    const int MAX_RETRIES = 3;
    const int RETRY_DELAY_MS = 2000;

    for (int attempt = 1; attempt <= MAX_RETRIES; attempt++)
    {
        conn = PQconnectdb(connInfo.c_str());

        if (!conn)
        {
            std::cerr << "[DBConnection] Failed to allocate connection "
                      << "(attempt " << attempt << "/" << MAX_RETRIES << ").\n";
        }
        else if (PQstatus(conn) != CONNECTION_OK)
        {
            std::cerr << "[DBConnection] Connection failed (attempt "
                      << attempt << "/" << MAX_RETRIES << "): "
                      << PQerrorMessage(conn) << std::endl;

            PQfinish(conn);
            conn = nullptr;
        }
        else
        {
            std::cout << "[DBConnection] Connected to database successfully.\n";
            return true;
        }

        if (attempt < MAX_RETRIES)
        {
            std::cerr << "[DBConnection] Retrying in "
                      << RETRY_DELAY_MS << "ms...\n";
            std::this_thread::sleep_for(std::chrono::milliseconds(RETRY_DELAY_MS));
        }
    }

    std::cerr << "[DBConnection] FATAL: Could not connect after "
              << MAX_RETRIES << " attempts.\n";
    return false;
}

void DBConnection::disconnect()
{
    std::lock_guard<std::mutex> lock(dbMutex);

    if (conn != nullptr)
    {
        PQfinish(conn);
        conn = nullptr;
        std::cout << "[DBConnection] Database connection closed.\n";
    }
}

// FIX: Public isConnected() acquires its own lock — safe to call
//      from any thread without risk of deadlock.
bool DBConnection::isConnected()
{
    std::lock_guard<std::mutex> lock(dbMutex);
    return isConnectedUnsafe();
}

// ═══════════════════════════════════════════════════════════════
// Non-Parameterized Query (DDL only)
// ═══════════════════════════════════════════════════════════════

// FIX: This method should ONLY be used for schema operations
//      (CREATE TABLE, ALTER TABLE, etc.) that contain no user data.
//      For any query with user-supplied values, use executeParams().
PGresult* DBConnection::executeQuery(const std::string& query)
{
    std::lock_guard<std::mutex> lock(dbMutex);

    // FIX: Use internal check (no lock) instead of public isConnected()
    if (!isConnectedUnsafe())
    {
        std::cerr << "[DBConnection] Not connected — attempting reconnect.\n";

        if (!tryReconnect())
        {
            std::cerr << "[DBConnection] Reconnect failed — query aborted.\n";
            return nullptr;
        }
    }

    PGresult* result = PQexec(conn, query.c_str());

    if (!result)
    {
        std::cerr << "[DBConnection] Query execution returned NULL.\n";

        // FIX: Check if connection was lost — try reconnect and retry once
        if (!isConnectedUnsafe() && tryReconnect())
        {
            result = PQexec(conn, query.c_str());
            if (result)
            {
                ExecStatusType s = PQresultStatus(result);
                if (s == PGRES_TUPLES_OK || s == PGRES_COMMAND_OK)
                    return result;

                PQclear(result);
            }
        }

        return nullptr;
    }

    ExecStatusType status = PQresultStatus(result);

    if (status != PGRES_TUPLES_OK &&
        status != PGRES_COMMAND_OK)
    {
        // FIX: Don't log the full query — it may contain sensitive data
        //      in non-parameterized calls. Log only the error message
        //      and a truncated query prefix for debugging.
        std::cerr << "[DBConnection] Query failed.\n";
        std::cerr << "[DBConnection] Error: " << PQerrorMessage(conn) << std::endl;

        // Log only first 100 chars of query for debugging (safe prefix)
        if (query.size() > 100)
            std::cerr << "[DBConnection] Query prefix: "
                      << query.substr(0, 100) << "...\n";
        else
            std::cerr << "[DBConnection] Query: " << query << "\n";

        // FIX: Check if this failure was due to lost connection
        if (!isConnectedUnsafe())
        {
            std::cerr << "[DBConnection] Connection lost — attempting reconnect.\n";
            tryReconnect();
        }

        PQclear(result);
        return nullptr;
    }

    return result;
}

// ═══════════════════════════════════════════════════════════════
// Parameterized Query (User Data — SQL Injection Safe)
// ═══════════════════════════════════════════════════════════════

// FIX: This is the ONLY method that should be used for queries
//      containing user-supplied data. PQexecParams sends parameters
//      separately from the query text — the PostgreSQL server never
//      interprets parameter values as SQL, making injection impossible
//      at the protocol level.
PGresult* DBConnection::executeParams(const std::string& query,
                                       int nParams,
                                       const char* const* paramValues)
{
    std::lock_guard<std::mutex> lock(dbMutex);

    if (!isConnectedUnsafe())
    {
        std::cerr << "[DBConnection] Not connected — attempting reconnect.\n";

        if (!tryReconnect())
        {
            std::cerr << "[DBConnection] Reconnect failed — query aborted.\n";
            return nullptr;
        }
    }

    PGresult* result = PQexecParams(
        conn,
        query.c_str(),
        nParams,
        nullptr,         // paramTypes — let server infer
        paramValues,
        nullptr,         // paramLengths — text format, null-terminated
        nullptr,         // paramFormats — all text
        0                // resultFormat — text
    );

    if (!result)
    {
        std::cerr << "[DBConnection] Parameterized query returned NULL.\n";

        // Try reconnect + retry once
        if (!isConnectedUnsafe() && tryReconnect())
        {
            result = PQexecParams(conn, query.c_str(), nParams,
                                   nullptr, paramValues, nullptr, nullptr, 0);

            if (result)
            {
                ExecStatusType s = PQresultStatus(result);
                if (s == PGRES_TUPLES_OK || s == PGRES_COMMAND_OK)
                    return result;

                PQclear(result);
            }
        }

        return nullptr;
    }

    ExecStatusType status = PQresultStatus(result);

    if (status != PGRES_TUPLES_OK &&
        status != PGRES_COMMAND_OK)
    {
        // FIX: Never log paramValues — they contain user data.
        //      Log only the query template (which has $1, $2 placeholders).
        std::cerr << "[DBConnection] Parameterized query failed.\n";
        std::cerr << "[DBConnection] Error: " << PQerrorMessage(conn) << std::endl;
        std::cerr << "[DBConnection] Query template: " << query << "\n";

        if (!isConnectedUnsafe())
        {
            std::cerr << "[DBConnection] Connection lost — attempting reconnect.\n";
            tryReconnect();
        }

        PQclear(result);
        return nullptr;
    }

    return result;
}

// ═══════════════════════════════════════════════════════════════
// Raw Connection Access
// ═══════════════════════════════════════════════════════════════

// FIX: Renamed from getRawConn() to getConnection() for consistency
//      with the UserProfileEngine fix. Returns the raw PGconn* for
//      callers that need PQexecParams directly.
//
//      WARNING: Caller MUST NOT call PQfinish(), PQreset(), or PQexec()
//      on this pointer. Use executeQuery() or executeParams() instead.
//      This method does NOT acquire the mutex — the caller is responsible
//      for ensuring thread safety when using the raw connection.
PGconn* DBConnection::getConnection()
{
    // NOTE: No lock here — if the caller uses this for PQexecParams,
    //       they should use executeParams() instead. This method exists
    //       only for backward compatibility during migration.
    return conn;
}