#pragma once
#include <string>

// FIX: LLMResult struct — separates success from error.
//      The old design returned error strings like "[HTTP Error 429]"
//      as the response, which the JSON parser tried to parse → crash.
struct LLMResult {
    bool        success;
    std::string content;     // LLM response text (only valid if success=true)
    std::string errorMsg;    // Error description (only valid if success=false)
    int         httpCode;    // HTTP status code (0 if curl failed)

    LLMResult()
        : success(false), content(""), errorMsg(""), httpCode(0) {}

    static LLMResult ok(const std::string& text)
    {
        LLMResult r;
        r.success = true;
        r.content = text;
        return r;
    }

    static LLMResult error(const std::string& msg, int code = 0)
    {
        LLMResult r;
        r.success  = false;
        r.errorMsg = msg;
        r.httpCode = code;
        return r;
    }
};

class LLMGenerator {

private:

    std::string apiKey;
    std::string model;

    // FIX: Track whether this instance owns curl_global_init.
    //      Prevents double-init when LeetCodeImporter also inits curl.
    bool curlOwned;

    std::string escapeJson(const std::string& input);
    std::string parseGroqResponse(const std::string& rawJson);

    // FIX: Retry helper — handles 429, 502, 503 with exponential backoff.
    LLMResult executeWithRetry(const std::string& jsonBody);

public:

    explicit LLMGenerator(const std::string& key,
                          bool manageCurl = false);
    ~LLMGenerator();

    // FIX: Prevent copy — API key should not be duplicated in memory.
    LLMGenerator(const LLMGenerator&)            = delete;
    LLMGenerator& operator=(const LLMGenerator&) = delete;

    // FIX: Returns LLMResult instead of raw string — caller can check
    //      success/failure before parsing.
    LLMResult generate(const std::string& prompt);

    // FIX: Temperature parameter — code generation uses 0.0 for
    //      determinism, hints/explanations use 0.3 for variety.
    LLMResult generate(const std::string& prompt, float temperature);

    bool isReady() const
    {
        return !apiKey.empty() &&
               apiKey != "YOUR_GROQ_API_KEY_HERE";
    }

    void setModel(const std::string& m) { model = m; }
    std::string getModel() const { return model; }
};