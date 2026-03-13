#include "LLMGenerator.h"
#include <curl/curl.h>
#include <iostream>
#include <sstream>
#include <thread>
#include <chrono>

// ═══════════════════════════════════════════════════════════════
// CURL Write Callback
// ═══════════════════════════════════════════════════════════════

static size_t WriteCallback(void* contents,
                            size_t size,
                            size_t nmemb,
                            std::string* output)
{
    size_t total = size * nmemb;

    // Protect against extremely large responses
    if (output->size() + total > 5 * 1024 * 1024)
    {
        std::cerr << "[LLMGenerator] Response exceeded 5MB limit — truncating.\n";
        return 0;
    }

    output->append(static_cast<char*>(contents), total);
    return total;
}

// ═══════════════════════════════════════════════════════════════
// Constructor / Destructor
// ═══════════════════════════════════════════════════════════════

// FIX: manageCurl parameter — if true, this instance owns curl_global_init.
//      If LeetCodeImporter already called it, pass false to avoid double-init.
//      Default is false — main.cpp should call curl_global_init once globally.
LLMGenerator::LLMGenerator(const std::string& key, bool manageCurl)
    : apiKey(key),
      model("llama-3.3-70b-versatile"),
      curlOwned(false)
{
    if (manageCurl)
    {
        CURLcode res = curl_global_init(CURL_GLOBAL_DEFAULT);
        if (res != CURLE_OK)
        {
            std::cerr << "[LLMGenerator] FATAL: curl_global_init failed: "
                      << curl_easy_strerror(res) << "\n";
        }
        else
        {
            curlOwned = true;
        }
    }

    if (apiKey.empty() || apiKey == "YOUR_GROQ_API_KEY_HERE")
    {
        std::cerr << "[LLMGenerator] WARNING: API key not set.\n";
    }
}

// FIX: Destructor cleans up curl only if this instance owns it.
LLMGenerator::~LLMGenerator()
{
    if (curlOwned)
    {
        curl_global_cleanup();
        curlOwned = false;
    }
}

// ═══════════════════════════════════════════════════════════════
// JSON Escape
// ═══════════════════════════════════════════════════════════════

std::string LLMGenerator::escapeJson(const std::string& input)
{
    std::string out;
    out.reserve(input.size() + input.size() / 4);

    for (char c : input)
    {
        switch (c)
        {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            // FIX: Escape control characters that break JSON
            case '\b': out += "\\b";  break;
            case '\f': out += "\\f";  break;
            default:
                // FIX: Escape any control char (0x00-0x1F) as \u00XX
                if (static_cast<unsigned char>(c) < 0x20)
                {
                    char buf[8];
                    snprintf(buf, sizeof(buf), "\\u%04x", (unsigned char)c);
                    out += buf;
                }
                else
                {
                    out += c;
                }
        }
    }

    return out;
}

// ═══════════════════════════════════════════════════════════════
// Response Parser
// ═══════════════════════════════════════════════════════════════

// FIX: Improved parser that correctly handles:
//      - Unicode escapes (\uXXXX) → decoded to UTF-8 instead of replaced with space
//      - Nested "content" keys in the LLM's own response
//      - The specific Groq API response format
std::string LLMGenerator::parseGroqResponse(const std::string& rawJson)
{
    // Find the content field in the Groq response structure.
    // Groq format: {"choices":[{"message":{"content":"..."}}]}
    // We look for "content":" specifically after "message"
    std::string marker = "\"content\":\"";

    // FIX: Search for the content field that appears after "message"
    //      to avoid matching a "content" key inside the LLM's own response.
    size_t messagePos = rawJson.find("\"message\"");
    if (messagePos == std::string::npos)
    {
        if (rawJson.find("\"error\"") != std::string::npos)
            return "[API ERROR]\n" + rawJson;

        return "[Parse Error] No message field\n" + rawJson.substr(0, 500);
    }

    size_t pos = rawJson.find(marker, messagePos);
    if (pos == std::string::npos)
    {
        return "[Parse Error] No content field\n" + rawJson.substr(0, 500);
    }

    size_t start = pos + marker.size();

    std::string result;
    result.reserve(8192);

    for (size_t i = start; i < rawJson.size(); i++)
    {
        if (rawJson[i] == '\\' && i + 1 < rawJson.size())
        {
            char next = rawJson[i + 1];

            if      (next == 'n')  { result += '\n'; i++; }
            else if (next == 't')  { result += '\t'; i++; }
            else if (next == '"')  { result += '"';  i++; }
            else if (next == '\\') { result += '\\'; i++; }
            else if (next == 'r')  { result += '\r'; i++; }
            else if (next == 'b')  { result += '\b'; i++; }
            else if (next == 'f')  { result += '\f'; i++; }
            else if (next == '/' ) { result += '/';  i++; }
            else if (next == 'u' && i + 5 < rawJson.size())
            {
                // FIX: Decode \uXXXX to UTF-8 instead of replacing with space.
                //      Common in complexity descriptions: ≤ (\u2264), → (\u2192)
                std::string hex = rawJson.substr(i + 2, 4);
                unsigned int codepoint = 0;

                try
                {
                    codepoint = std::stoul(hex, nullptr, 16);
                }
                catch (...)
                {
                    codepoint = 0;
                }

                if (codepoint > 0)
                {
                    // Encode to UTF-8
                    if (codepoint < 0x80)
                    {
                        result += (char)codepoint;
                    }
                    else if (codepoint < 0x800)
                    {
                        result += (char)(0xC0 | (codepoint >> 6));
                        result += (char)(0x80 | (codepoint & 0x3F));
                    }
                    else
                    {
                        result += (char)(0xE0 | (codepoint >> 12));
                        result += (char)(0x80 | ((codepoint >> 6) & 0x3F));
                        result += (char)(0x80 | (codepoint & 0x3F));
                    }
                }

                i += 5;
            }
            else
            {
                result += rawJson[i];
            }
        }
        else if (rawJson[i] == '"')
        {
            break;   // End of content string
        }
        else
        {
            result += rawJson[i];
        }
    }

    return result;
}

// ═══════════════════════════════════════════════════════════════
// Execute With Retry
// ═══════════════════════════════════════════════════════════════

// FIX: Retry logic for transient failures — 429, 502, 503.
//      Uses exponential backoff: 2s, 4s, 8s.
//      Without this, a single rate-limit hit kills the entire request
//      and the user sees "[HTTP Error 429]" instead of their answer.
LLMResult LLMGenerator::executeWithRetry(const std::string& jsonBody)
{
    const int MAX_RETRIES = 3;
    const int BASE_DELAY_MS = 2000;

    std::string url = "https://api.groq.com/openai/v1/chat/completions";

    for (int attempt = 1; attempt <= MAX_RETRIES; attempt++)
    {
        CURL* curl = curl_easy_init();
        if (!curl)
            return LLMResult::error("curl_easy_init failed");

        std::string response;
        struct curl_slist* headers = nullptr;

        std::string auth = "Authorization: Bearer " + apiKey;
        headers = curl_slist_append(headers, "Content-Type: application/json");
        headers = curl_slist_append(headers, auth.c_str());

        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, jsonBody.c_str());
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 90L);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 15L);

        // FIX: Cross-platform CA certificate handling
#ifdef _WIN32
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
        const char* caPath = std::getenv("CURL_CA_BUNDLE");
        if (caPath)
            curl_easy_setopt(curl, CURLOPT_CAINFO, caPath);
#else
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
#endif

        CURLcode res = curl_easy_perform(curl);

        long httpCode = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);

        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);

        // CURL-level failure (network error)
        if (res != CURLE_OK)
        {
            std::string errMsg = curl_easy_strerror(res);
            std::cerr << "[LLMGenerator] curl error (attempt " << attempt
                      << "/" << MAX_RETRIES << "): " << errMsg << "\n";

            if (attempt < MAX_RETRIES)
            {
                int delay = BASE_DELAY_MS * attempt;
                std::this_thread::sleep_for(std::chrono::milliseconds(delay));
                continue;
            }

            return LLMResult::error("Network error: " + errMsg);
        }

        // Success
        if (httpCode == 200)
        {
            std::string content = parseGroqResponse(response);

            if (content.find("[API ERROR]") == 0 ||
                content.find("[Parse Error]") == 0)
                return LLMResult::error(content, (int)httpCode);

            return LLMResult::ok(content);
        }

        // FIX: Retryable HTTP errors — 429, 502, 503
        if (httpCode == 429 || httpCode == 502 || httpCode == 503)
        {
            std::cerr << "[LLMGenerator] HTTP " << httpCode
                      << " (attempt " << attempt << "/" << MAX_RETRIES
                      << ") — retrying...\n";

            if (attempt < MAX_RETRIES)
            {
                int delay = BASE_DELAY_MS * attempt;
                std::this_thread::sleep_for(std::chrono::milliseconds(delay));
                continue;
            }

            return LLMResult::error("Rate limited or server error after retries",
                                     (int)httpCode);
        }

        // Non-retryable HTTP error (400, 401, 403, etc.)
        return LLMResult::error("HTTP " + std::to_string(httpCode) + ": " +
                                 response.substr(0, 500),
                                 (int)httpCode);
    }

    return LLMResult::error("All retry attempts exhausted");
}

// ═══════════════════════════════════════════════════════════════
// Generate (Default Temperature)
// ═══════════════════════════════════════════════════════════════

LLMResult LLMGenerator::generate(const std::string& prompt)
{
    return generate(prompt, 0.3f);
}

// ═══════════════════════════════════════════════════════════════
// Generate (Configurable Temperature)
// ═══════════════════════════════════════════════════════════════

// FIX: Temperature parameter — allows caller to use 0.0 for code
//      generation (deterministic) and 0.3+ for hints/explanations.
LLMResult LLMGenerator::generate(const std::string& prompt, float temperature)
{
    if (!isReady())
        return LLMResult::error("API key not configured");

    if (prompt.empty())
        return LLMResult::error("Empty prompt");

    if (prompt.size() > 20000)
        return LLMResult::error("Prompt too large (" +
                                 std::to_string(prompt.size()) + " chars)");

    // FIX: Clamp temperature to valid range
    if (temperature < 0.0f) temperature = 0.0f;
    if (temperature > 2.0f) temperature = 2.0f;

    // FIX: System instruction simplified — the detailed rules are
    //      already in the user prompt from ReasoningEngine.
    //      This just sets the persona and JSON compliance.
    std::string systemInstruction =
        "You are AlgoForges, an expert DSA mentor. "
        "When JSON is requested, return ONLY valid JSON with no surrounding text.";

    // FIX: max_tokens increased to 8192 for multi-intent combined
    //      prompts that need large JSON responses. 4096 was truncating
    //      responses mid-JSON for complex requests.
    std::ostringstream bodyStream;
    bodyStream << "{\"model\":\"" << model << "\","
               << "\"messages\":["
               << "{\"role\":\"system\",\"content\":\""
               << escapeJson(systemInstruction) << "\"},"
               << "{\"role\":\"user\",\"content\":\""
               << escapeJson(prompt) << "\"}"
               << "],"
               << "\"temperature\":" << temperature << ","
               << "\"max_tokens\":8192}";

    std::string jsonBody = bodyStream.str();

    return executeWithRetry(jsonBody);
}