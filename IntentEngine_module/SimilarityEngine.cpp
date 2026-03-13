#include "SimilarityEngine.h"
#include <cmath>

float SimilarityEngine::cosineSimilarity(
    const std::vector<float>& a,
    const std::vector<float>& b)
{
    if (a.size() != b.size() || a.empty())
        return 0.0f;

    float dotProduct = 0.0f;
    float magnitudeA = 0.0f;
    float magnitudeB = 0.0f;

    for (size_t i = 0; i < a.size(); i++)
    {
        dotProduct += a[i] * b[i];
        magnitudeA += a[i] * a[i];
        magnitudeB += b[i] * b[i];
    }

    magnitudeA = std::sqrt(magnitudeA);
    magnitudeB = std::sqrt(magnitudeB);

    float denom = magnitudeA * magnitudeB;

    // FIX: Epsilon comparison instead of exact float == 0.0f
    constexpr float EPSILON = 1e-9f;
    if (denom < EPSILON)
        return 0.0f;

    return dotProduct / denom;
}