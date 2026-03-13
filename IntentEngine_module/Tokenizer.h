#pragma once
#include <string>
#include <vector>
#include <unordered_map>

class Tokenizer
{
private:
    std::unordered_map<std::string, int> vocab;

    int clsTokenId;
    int sepTokenId;
    int unkTokenId;
    int padTokenId;

    bool vocabLoaded;

    std::vector<std::string> wordPieceTokenize(const std::string& word);

public:
    explicit Tokenizer(const std::string& vocabPath);

    std::vector<int> tokenize(const std::string& text, int maxLength = 128);

    int  getPadTokenId() const { return padTokenId; }
    bool isReady()       const { return vocabLoaded; }
};