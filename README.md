# AlgoForges

**Intelligent Intent-Driven Algorithm Mastery Platform**

---

## What is AlgoForges?

AlgoForges is a high-performance C++ desktop application that helps competitive programmers and software engineering candidates master algorithms through an intent-driven, panel-based problem-solving experience. It combines neural semantic search, natural language intent detection, and LLM-powered code and analysis generation into a single cohesive system.

---

## How It Works

1. Paste a LeetCode-style problem into the Problem Statement panel and click Analyze.
2. The system encodes the problem using an ONNX embedding model and retrieves the most semantically similar problems from the database.
3. Type a natural language query expressing your intent — for example "solve this", "give me brute force", "explain the approach", "show edge cases".
4. The Intent Engine classifies your query into one of 13 intent types and routes it through the Stage Manager.
5. A structured prompt is built and sent to the Groq LLM API, which generates precise, intent-scoped output.
6. Only the panels defined by your intent are populated. No extra content, no dummy data.

---

## Intent to Panel Mapping

| Intent | Panels Populated |
|---|---|
| Solve / Optimal | Optimal code, edge cases, test cases, uniqueness score, radar chart, time and space complexity |
| BruteForce | Brute force code with the same supporting panel set |
| Explain | Brute approach, brute code, brute complexity, optimal approach, optimal code, optimal complexity |
| Approach | Brute and optimal approach narratives only, no code |
| Specific Panels | Only the single explicitly requested panel |

---

## Tech Stack

- **Language** — C++17
- **GUI** — ImGui (docking branch) with OpenGL and GLFW
- **Database** — Neon (cloud PostgreSQL) storing LeetCode problems, user accounts, login/logout records, and full session history
- **Embeddings** — ONNX Runtime with all-MiniLM-L6-v2 sentence embedding model
- **LLM** — Groq API for intent-scoped code and analysis generation
- **HTTP** — libcurl for Groq API communication
- **JSON Parsing** — nlohmann/json
- **Build System** — CMake 3.20+

---

## Architecture Overview

- **EmbeddingEngine** — encodes problem statements into semantic vectors using ONNX Runtime
- **KnowledgeRetriever** — maintains an in-memory problem cache and finds similar problems via cosine similarity
- **IntentEngine** — classifies natural language queries into 13 discrete IntentTypes
- **StageManager** — routes intent to the correct LLM prompt strategy and determines which panels to populate
- **LLMGenerator** — constructs PromptContext and calls Groq API to generate structured output
- **UserProfileEngine** — tracks per-topic accuracy, struggle scores, difficulty breakdown, and session history
- **AppBridge** — central orchestrator managing background threads, PanelData state, and edge-triggered UI updates
- **AlgoForgesUI** — three-column ImGui dashboard rendering all panels, user profile, and activity log

---

## Prerequisites

- Visual Studio 2022 with Desktop Development with C++ workload (Windows) or GCC 11+ (Linux)
- CMake 3.20 or higher
- ImGui (docking branch) — github.com/ocornut/imgui
- GLFW — glfw.org
- ONNX Runtime 1.16+ — github.com/microsoft/onnxruntime/releases
- all-MiniLM-L6-v2 ONNX model — export from Hugging Face and place in models/. Note that model.onnx is 86 MB which exceeds GitHub's recommended 50 MB limit and is not included in this repository. It must be downloaded separately. See Important Notes below.
- Neon account and project — neon.tech
- libpq (PostgreSQL client library) — postgresql.org
- Groq API key — console.groq.com
- libcurl — curl.se
- nlohmann/json — place json.hpp in include/

---

## Setup

1. Clone the repository
2. Download and link ONNX Runtime, GLFW, libpq, and libcurl manually in CMakeLists.txt
3. Download the all-MiniLM-L6-v2 ONNX model from Hugging Face, rename it to model.onnx if needed, and place it in the models/ directory
4. Create a Neon project at neon.tech and seed the database with the LeetCode problem dataset
5. Set the following environment variables:
   - NEON_CONNECTION_STRING — your Neon database connection string
   - GROQ_API_KEY — your Groq API key
6. Build the project:
   - mkdir build
   - cd build
   - cmake ..
   - cmake --build . --config Release
7. Run the generated executable

---

## First Run

On first launch the boot screen will sequence through the full initialization pipeline. Confirm all of the following show green before proceeding:

- Neon database connection established
- LeetCode problem dataset loaded
- User authentication system online
- ONNX embedding model loaded
- Groq API reachable

---

## Key Design Principles

- Strict intent-panel contract — every intent maps to exactly one defined set of output panels, nothing more
- Zero dummy data — all content originates strictly from the LLM and database
- Edge-triggered UI updates — panel data is applied exactly once per query completion, not every frame
- Clean panel reset — all prior panel content is cleared before applying a new intent result
- Intent priority routing — intent detection always takes precedence over heuristic input size checks

---

## Important Notes

**ONNX Model Not Included in Repository**

The embedding model file models/model.onnx is 86.22 MB in size, which exceeds GitHub's recommended maximum file size of 50 MB. As a result the model is not bundled with this repository. To set it up manually follow these steps:

1. Go to Hugging Face and download the all-MiniLM-L6-v2 model
2. Export or download the ONNX version of the model
3. Rename the file to model.onnx if needed
4. Place it inside the models/ directory of the project before building

If you wish to store it using Git Large File Storage, install git-lfs from git-lfs.github.com, run git lfs install, track the file using git lfs track "models/model.onnx", and then push normally. Without the model file in place the Embedding Engine will fail to initialize and the application will not start.

---

## License

This project is proprietary. All rights reserved.
