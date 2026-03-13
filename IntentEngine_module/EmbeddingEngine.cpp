#include "EmbeddingEngine.h"
#include <iostream>
#include <cmath>

// ─────────────────────────────────────────
// Constructor
// ─────────────────────────────────────────

EmbeddingEngine::EmbeddingEngine()
    : env(ORT_LOGGING_LEVEL_WARNING, "EmbeddingEngine"),
      session(nullptr),
      tokenizer("models/vocab.txt"),
      modelReady(false)
{
    if (!tokenizer.isReady())
    {
        std::cerr << "[EmbeddingEngine] Tokenizer not ready — "
                     "skipping ONNX model load.\n";
        return;
    }

    sessionOptions.SetIntraOpNumThreads(1);
    sessionOptions.SetGraphOptimizationLevel(
        GraphOptimizationLevel::ORT_ENABLE_EXTENDED);

    try
    {
        // FIX: Cross-platform model path — wchar_t on Windows, char on Linux/macOS
#ifdef _WIN32
        const wchar_t* modelPath = L"models/model.onnx";
#else
        const char* modelPath = "models/model.onnx";
#endif
        session   = std::make_unique<Ort::Session>(env, modelPath, sessionOptions);
        modelReady = true;
        std::cout << "[EmbeddingEngine] ONNX model loaded successfully.\n";
    }
    catch (const Ort::Exception& e)
    {
        std::cerr << "[EmbeddingEngine] FATAL: Failed to load ONNX model: "
                  << e.what() << "\n";
        session    = nullptr;
        modelReady = false;
    }
}

// ─────────────────────────────────────────
// Generate Embedding
// ─────────────────────────────────────────

std::vector<float> EmbeddingEngine::generateEmbedding(const std::string& text)
{
    if (!modelReady || !session)
    {
        std::cerr << "[EmbeddingEngine] generateEmbedding called but "
                     "engine is not ready. Returning empty vector.\n";
        // FIX: Return empty vector instead of hardcoded 384-dim zero vector.
        //      Caller must check .empty() — avoids dimension mismatch if
        //      model is ever swapped for a different embedding size.
        return {};
    }

    const int maxLength = 128;

    std::vector<int>     inputIds = tokenizer.tokenize(text, maxLength);
    std::vector<int64_t> ids(inputIds.begin(), inputIds.end());

    std::vector<int64_t> attentionMask(maxLength, 0);
    std::vector<int64_t> tokenTypeIds(maxLength, 0);

    // FIX: Use actual padTokenId instead of hardcoded 0
    int64_t padId = (int64_t)tokenizer.getPadTokenId();
    for (int i = 0; i < maxLength; i++)
        attentionMask[i] = (ids[i] != padId) ? 1 : 0;

    std::vector<int64_t> inputShape = {1, maxLength};

    Ort::MemoryInfo memInfo = Ort::MemoryInfo::CreateCpu(
        OrtArenaAllocator, OrtMemTypeDefault);

    Ort::Value inputIdsTensor = Ort::Value::CreateTensor<int64_t>(
        memInfo, ids.data(), ids.size(),
        inputShape.data(), inputShape.size());

    Ort::Value attentionMaskTensor = Ort::Value::CreateTensor<int64_t>(
        memInfo, attentionMask.data(), attentionMask.size(),
        inputShape.data(), inputShape.size());

    Ort::Value tokenTypeIdsTensor = Ort::Value::CreateTensor<int64_t>(
        memInfo, tokenTypeIds.data(), tokenTypeIds.size(),
        inputShape.data(), inputShape.size());

    const char* inputNames[]  = {"input_ids", "attention_mask", "token_type_ids"};
    const char* outputNames[] = {"last_hidden_state"};

    std::vector<Ort::Value> inputs;
    inputs.push_back(std::move(inputIdsTensor));
    inputs.push_back(std::move(attentionMaskTensor));
    inputs.push_back(std::move(tokenTypeIdsTensor));

    // Thread-safe inference
    std::vector<Ort::Value> outputs;
    {
        std::lock_guard<std::mutex> lock(inferenceMutex);
        outputs = session->Run(
            Ort::RunOptions{nullptr},
            inputNames, inputs.data(), inputs.size(),
            outputNames, 1);
    }

    float* rawOutput = outputs[0].GetTensorMutableData<float>();

    // FIX: Read actual hidden size from tensor shape instead of hardcoding 384
    auto outputShape = outputs[0].GetTensorTypeAndShapeInfo().GetShape();
    int  hiddenSize  = (int)outputShape[2];   // [batch=1, seq=128, hidden]

    std::vector<float> embedding(hiddenSize, 0.0f);
    int realTokenCount = 0;

    for (int i = 0; i < maxLength; i++)
    {
        if (attentionMask[i] == 1)
        {
            for (int j = 0; j < hiddenSize; j++)
                embedding[j] += rawOutput[i * hiddenSize + j];
            realTokenCount++;
        }
    }

    if (realTokenCount == 0)
        realTokenCount = 1;

    for (int j = 0; j < hiddenSize; j++)
        embedding[j] /= realTokenCount;

    // L2 normalise
    float norm = 0.0f;
    for (float val : embedding)
        norm += val * val;
    norm = std::sqrt(norm);

    // FIX: Epsilon comparison instead of exact float == 0.0f
    if (norm < 1e-9f)
        norm = 1.0f;

    for (float& val : embedding)
        val /= norm;

    return embedding;
}