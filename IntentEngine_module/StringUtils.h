#pragma once
#include <string>
#include <algorithm>
#include <cctype>

// ─────────────────────────────────────────────────────────────────
// Shared string utilities — eliminates duplicate toLower() / has()
// definitions across IntentEngine.cpp and Tokenizer.cpp.
// ─────────────────────────────────────────────────────────────────

namespace StringUtils
{
    inline std::string toLower(const std::string& s)
    {
        std::string result = s;
        std::transform(result.begin(), result.end(), result.begin(),
            [](unsigned char c) { return std::tolower(c); });
        return result;
    }

    inline bool contains(const std::string& s, const std::string& p)
    {
        return s.find(p) != std::string::npos;
    }
}