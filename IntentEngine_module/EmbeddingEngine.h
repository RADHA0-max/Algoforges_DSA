#pragma once
#include <vector>
#include <string>
#include <memory>
#include <mutex>
#define ORT_API_VERSION 18
#include <onnxruntime_cxx_api.h>
#include "Tokenizer.h"

class EmbeddingEngine
{
private:
    Ort::Env            env;
    Ort::SessionOptions sessionOptions;
    Tokenizer           tokenizer;

    // FIX: unique_ptr replaces raw new/delete — eliminates double-free
    //      risk if the object were ever accidentally copied or moved.
    std::unique_ptr<Ort::Session> session;

    // Tracks whether ONNX session loaded successfully.
    bool modelReady;

    // session->Run() is not thread-safe. Mutex serialises all inference.
    std::mutex inferenceMutex;

public:
    EmbeddingEngine();
    ~EmbeddingEngine() = default;   // unique_ptr handles cleanup

    // FIX: Prevent accidental copy — mutex is non-copyable anyway,
    //      but being explicit documents the intent.
    EmbeddingEngine(const EmbeddingEngine&)            = delete;
    EmbeddingEngine& operator=(const EmbeddingEngine&) = delete;

    std::vector<float> generateEmbedding(const std::string& text);

    bool isReady() const { return modelReady && tokenizer.isReady(); }
};