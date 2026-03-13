#include "Tokenizer.h"
#include "StringUtils.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <cctype>

// ─────────────────────────────────────────
// Constructor
// ─────────────────────────────────────────

Tokenizer::Tokenizer(const std::string& vocabPath)
    : clsTokenId(101),
      sepTokenId(102),
      unkTokenId(100),
      padTokenId(0),
      vocabLoaded(false)
{
    std::ifstream file(vocabPath);
    if (!file.is_open())
    {
        std::cerr << "[Tokenizer] ERROR: Cannot open vocab file: "
                  << vocabPath << std::endl;
        return;
    }

    std::string token;
    int index = 0;
    while (std::getline(file, token))
    {
        // Strip trailing \r in case of Windows line endings on Linux
        if (!token.empty() && token.back() == '\r')
            token.pop_back();

        if (!token.empty())
            vocab[token] = index++;
    }

    // Assign special token IDs from vocab if present, else use BERT defaults
    clsTokenId = vocab.count("[CLS]") ? vocab.at("[CLS]") : 101;
    sepTokenId = vocab.count("[SEP]") ? vocab.at("[SEP]") : 102;
    unkTokenId = vocab.count("[UNK]") ? vocab.at("[UNK]") : 100;
    padTokenId = vocab.count("[PAD]") ? vocab.at("[PAD]") : 0;

    vocabLoaded = true;
    std::cout << "[Tokenizer] Vocabulary loaded: " << vocab.size()
              << " tokens." << std::endl;
}

// ─────────────────────────────────────────
// WordPiece Tokenization
// ─────────────────────────────────────────

std::vector<std::string> Tokenizer::wordPieceTokenize(const std::string& word)
{
    if (word.empty())
        return {};

    std::vector<std::string> tokens;
    int start   = 0;
    int wordLen = (int)word.size();

    while (start < wordLen)
    {
        int end = wordLen;
        std::string curSubstr;
        bool found = false;

        while (start < end)
        {
            std::string substr = word.substr(start, end - start);
            if (start > 0) substr = "##" + substr;

            if (vocab.count(substr))
            {
                curSubstr = substr;
                found     = true;
                break;
            }
            end--;
        }

        if (!found)
        {
            return {"[UNK]"};
        }

        tokens.push_back(curSubstr);
        start = end;
    }

    return tokens;
}

// ─────────────────────────────────────────
// Main Tokenize
// ─────────────────────────────────────────

std::vector<int> Tokenizer::tokenize(const std::string& text, int maxLength)
{
    std::vector<int> inputIds;
    inputIds.reserve(maxLength);
    inputIds.push_back(clsTokenId);

    // FIX: Use shared StringUtils::toLower instead of member duplicate
    std::istringstream stream(StringUtils::toLower(text));
    std::string word;

    bool capacityReached = false;

    while (stream >> word && !capacityReached)
    {
        // Strip leading and trailing punctuation
        while (!word.empty() && std::ispunct((unsigned char)word.front()))
            word.erase(word.begin());
        while (!word.empty() && std::ispunct((unsigned char)word.back()))
            word.pop_back();

        if (word.empty()) continue;

        std::vector<std::string> pieces = wordPieceTokenize(word);

        for (const auto& piece : pieces)
        {
            int id = vocab.count(piece) ? vocab.at(piece) : unkTokenId;
            inputIds.push_back(id);

            // FIX: Replaced goto with flag — safer during refactoring
            if ((int)inputIds.size() >= maxLength - 1)
            {
                capacityReached = true;
                break;
            }
        }
    }

    inputIds.push_back(sepTokenId);

    // Pad to maxLength
    while ((int)inputIds.size() < maxLength)
        inputIds.push_back(padTokenId);

    return inputIds;
}