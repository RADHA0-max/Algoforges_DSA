#pragma once
#include <vector>

class SimilarityEngine {
public:
    static float cosineSimilarity(
        const std::vector<float>& a,
        const std::vector<float>& b
    );
};