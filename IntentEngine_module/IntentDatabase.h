#pragma once

#include <vector>
#include <string>
#include "IntentType.h"
#include "EmbeddingEngine.h"

struct IntentExample
{
    IntentType         intent;
    std::string        exampleText;
    std::vector<float> embedding;
};

class IntentDatabase
{
private:
    // FIX: Made private — prevents external code from accidentally
    //      modifying, clearing, or corrupting the intent database.
    std::vector<IntentExample> examples;

public:
    void initializeExamples(EmbeddingEngine& embedder);

    const std::vector<IntentExample>& getExamples() const { return examples; }
    bool isReady() const { return !examples.empty(); }
};