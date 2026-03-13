#pragma once
#include <string>
#include <vector>

struct ProblemData {
    int         probId;
    std::string title;
    std::string slug;
    std::string difficulty;
    std::string content;
    std::string cleanContent;
    std::string examples;
    std::string constraints;
    std::vector<float> embedding;

    // FIX: Added topics field — carries topic tags from DB to PromptContext.
    //      Without this, PromptContext.topics was always empty.
    std::vector<std::string> topics;

    ProblemData()
        : probId(-1),
          title(""),
          slug(""),
          difficulty(""),
          content(""),
          cleanContent(""),
          examples(""),
          constraints("")
    {}
};

struct SimilarProblem {
    int         probId;
    std::string title;
    std::string difficulty;
    float       similarityScore;

    SimilarProblem()
        : probId(-1),
          title(""),
          difficulty(""),
          similarityScore(0.0f)
    {}
};