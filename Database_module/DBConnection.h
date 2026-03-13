#pragma once

#include <string>
#include <iostream>
#include <mutex>
#include <libpq-fe.h>

class DBConnection
{
private:
    PGconn*     conn;
    std::string connInfo;

    std::mutex  dbMutex;

    // FIX: Internal connection check — called only while mutex is held.
    //      The public isConnected() acquires the lock independently.
    //      This eliminates the deadlock risk when executeQuery() calls
    //      isConnected() while already holding the lock.
    bool isConnectedUnsafe() const;

    // FIX: Auto-reconnect helper — called when a query detects
    //      CONNECTION_BAD. Attempts to re-establish the connection
    //      without requiring an application restart.
    bool tryReconnect();

public:
    DBConnection(const std::string& connectionString);
    ~DBConnection();

    // FIX: Prevent copy/move — raw pointer + mutex are non-copyable.
    //      Accidental copy would double-free conn.
    DBConnection(const DBConnection&)            = delete;
    DBConnection& operator=(const DBConnection&) = delete;
    DBConnection(DBConnection&&)                 = delete;
    DBConnection& operator=(DBConnection&&)      = delete;

    bool connect();
    void disconnect();

    // FIX: Thread-safe public connection check — acquires lock independently.
    bool isConnected();

    // ── Query Execution ───────────────────────────────────────────

    // Non-parameterized query (for DDL like CREATE TABLE).
    // FIX: Should ONLY be used for schema operations with no user data.
    PGresult* executeQuery(const std::string& query);

    // FIX: Parameterized query execution — the ONLY safe way to run
    //      queries containing user-supplied data. Uses PQexecParams
    //      internally, preventing SQL injection at the protocol level.
    PGresult* executeParams(const std::string& query,
                            int nParams,
                            const char* const* paramValues);

    // FIX: Returns the raw connection ONLY for PQexecParams calls
    //      that need direct access. Named explicitly to document risk.
    //      Caller MUST NOT call PQfinish, PQreset, or PQexec on this.
    PGconn* getConnection();
};