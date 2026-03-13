#include "IntentDatabase.h"
#include "EmbeddingEngine.h"
#include <iostream>

void IntentDatabase::initializeExamples(EmbeddingEngine& embedder)
{
    // FIX: Prevent double-initialization — clears stale data if re-called.
    //      Without this, calling initializeExamples() twice would append
    //      duplicates, doubling inference time for every query.
    if (!examples.empty())
    {
        std::cerr << "[IntentDatabase] WARNING: Re-initializing — "
                     "clearing " << examples.size() << " existing examples.\n";
        examples.clear();
    }

    if (!embedder.isReady())
    {
        std::cerr << "[IntentDatabase] EmbeddingEngine is not ready — "
                     "cannot initialize intent examples.\n";
        return;
    }

    std::vector<std::pair<IntentType, std::string>> rawExamples = {

        // ── Solve (vague code request → optimal code + all panels) ──
        {IntentType::Solve, "solve this problem"},
        {IntentType::Solve, "write the solution"},
        {IntentType::Solve, "generate code"},
        {IntentType::Solve, "implement this algorithm"},
        {IntentType::Solve, "give the solution"},
        {IntentType::Solve, "provide the code"},
        {IntentType::Solve, "still stuck"},
        {IntentType::Solve, "not getting it"},
        // FIX: Changed from "i dont understand" to be more action-oriented
        //      to reduce semantic overlap with Explain intent's
        //      "i dont understand this problem". The original phrasing
        //      was dangerously close in embedding space.
        {IntentType::Solve, "i give up just solve it"},
        {IntentType::Solve, "still not getting"},
        {IntentType::Solve, "i need more help"},
        {IntentType::Solve, "still confused just give me the answer"},
        {IntentType::Solve, "write me the code"},
        {IntentType::Solve, "give me the code"},
        {IntentType::Solve, "show me the code"},
        {IntentType::Solve, "just solve it"},
        {IntentType::Solve, "code this for me"},
        {IntentType::Solve, "give me the full solution code"},
        {IntentType::Solve, "write complete code for this"},
        {IntentType::Solve, "i cant figure it out just give me the answer"},

        // ── ApproachDiscussion (vague → both brute + optimal approach) ──
        {IntentType::ApproachDiscussion, "what approach should i use"},
        {IntentType::ApproachDiscussion, "which algorithm fits this problem"},
        {IntentType::ApproachDiscussion, "how should i solve this"},
        {IntentType::ApproachDiscussion, "how should i think for this question"},
        {IntentType::ApproachDiscussion, "what strategy should i follow"},
        {IntentType::ApproachDiscussion, "give me the approach"},
        {IntentType::ApproachDiscussion, "what is the approach"},
        {IntentType::ApproachDiscussion, "how to approach this"},
        {IntentType::ApproachDiscussion, "give me an idea"},
        {IntentType::ApproachDiscussion, "what is the intuition"},
        {IntentType::ApproachDiscussion, "how to think about this"},
        {IntentType::ApproachDiscussion, "give me both approaches"},
        {IntentType::ApproachDiscussion, "show me the approach"},
        {IntentType::ApproachDiscussion, "what is the logic"},
        {IntentType::ApproachDiscussion, "give me the strategy"},
        {IntentType::ApproachDiscussion, "give me approach for this"},
        {IntentType::ApproachDiscussion, "what is the thinking behind this"},
        {IntentType::ApproachDiscussion, "how do i think about this problem"},

        // ── BruteForceApproach (explicit → brute panel only) ──
        {IntentType::BruteForceApproach, "give me the brute force approach"},
        {IntentType::BruteForceApproach, "explain the brute force approach"},
        {IntentType::BruteForceApproach, "what is the naive approach"},
        {IntentType::BruteForceApproach, "brute force idea"},
        {IntentType::BruteForceApproach, "simple approach"},
        {IntentType::BruteForceApproach, "basic approach"},
        {IntentType::BruteForceApproach, "naive solution approach"},
        {IntentType::BruteForceApproach, "brute force method"},
        {IntentType::BruteForceApproach, "what is the brute force strategy"},
        {IntentType::BruteForceApproach, "brute force only approach"},
        {IntentType::BruteForceApproach, "naive approach only"},
        {IntentType::BruteForceApproach, "give me brute force thinking"},
        {IntentType::BruteForceApproach, "what is the naive idea"},
        {IntentType::BruteForceApproach, "how would brute force work here"},
        {IntentType::BruteForceApproach, "brute force logic"},

        // ── BruteForceCode (explicit → brute code panel only) ──
        {IntentType::BruteForceCode, "give me brute force code"},
        {IntentType::BruteForceCode, "write brute force solution"},
        {IntentType::BruteForceCode, "brute force implementation"},
        {IntentType::BruteForceCode, "code the naive solution"},
        {IntentType::BruteForceCode, "implement brute force"},
        {IntentType::BruteForceCode, "write naive code"},
        {IntentType::BruteForceCode, "give me naive solution code"},
        {IntentType::BruteForceCode, "brute force code please"},
        {IntentType::BruteForceCode, "naive code only"},
        {IntentType::BruteForceCode, "write the brute force program"},
        {IntentType::BruteForceCode, "implement the naive solution"},
        {IntentType::BruteForceCode, "code the brute force method"},
        {IntentType::BruteForceCode, "give me the brute force program"},

        // ── OptimalApproach (explicit → optimal panel only) ──
        {IntentType::OptimalApproach, "give me the optimal approach"},
        {IntentType::OptimalApproach, "what is the efficient approach"},
        {IntentType::OptimalApproach, "best approach for this problem"},
        {IntentType::OptimalApproach, "optimized approach"},
        {IntentType::OptimalApproach, "most efficient strategy"},
        {IntentType::OptimalApproach, "what is the best way to solve this"},
        {IntentType::OptimalApproach, "explain the optimal method"},
        {IntentType::OptimalApproach, "efficient solution idea"},
        {IntentType::OptimalApproach, "optimal approach only"},
        {IntentType::OptimalApproach, "best approach only"},
        {IntentType::OptimalApproach, "give me optimal approach"},
        {IntentType::OptimalApproach, "what is the optimal approach for this"},
        {IntentType::OptimalApproach, "optimal idea for this problem"},
        {IntentType::OptimalApproach, "give me the optimized approach"},
        {IntentType::OptimalApproach, "efficient approach for this"},
        {IntentType::OptimalApproach, "what is the best approach"},
        {IntentType::OptimalApproach, "show me the optimal approach"},
        {IntentType::OptimalApproach, "optimal strategy for this problem"},
        {IntentType::OptimalApproach, "how to solve this optimally"},
        {IntentType::OptimalApproach, "best method for this problem"},
        {IntentType::OptimalApproach, "give me the most efficient approach"},

        // ── OptimalCode (explicit → optimal code panel only) ──
        {IntentType::OptimalCode, "give me the optimal code"},
        {IntentType::OptimalCode, "write the optimal solution"},
        {IntentType::OptimalCode, "implement the efficient solution"},
        {IntentType::OptimalCode, "give me the best solution code"},
        {IntentType::OptimalCode, "write optimized code"},
        {IntentType::OptimalCode, "show me the efficient code"},
        {IntentType::OptimalCode, "optimal solution code please"},
        {IntentType::OptimalCode, "give me the most efficient code"},
        {IntentType::OptimalCode, "optimal code only"},
        {IntentType::OptimalCode, "best solution code only"},
        {IntentType::OptimalCode, "write the best solution"},
        {IntentType::OptimalCode, "implement the optimal algorithm"},
        {IntentType::OptimalCode, "code the efficient solution"},
        {IntentType::OptimalCode, "give me optimized implementation"},

        // ── Explain ──
        {IntentType::Explain, "explain this problem"},
        {IntentType::Explain, "explain me this problem"},
        {IntentType::Explain, "what is this problem asking"},
        {IntentType::Explain, "i dont understand this problem"},
        {IntentType::Explain, "help me understand this problem"},
        {IntentType::Explain, "what does this problem mean"},
        {IntentType::Explain, "break down this problem for me"},
        {IntentType::Explain, "explain the problem statement"},
        {IntentType::Explain, "what is being asked here"},
        {IntentType::Explain, "describe this problem to me"},
        {IntentType::Explain, "help me understand the problem"},
        {IntentType::Explain, "walk me through this problem"},
        {IntentType::Explain, "what is the problem about"},
        {IntentType::Explain, "explain what this problem wants"},
        {IntentType::Explain, "i need an explanation of this problem"},
        {IntentType::Explain, "can you explain this problem to me"},
        {IntentType::Explain, "make me understand this problem"},

        // ── Hint ──
        {IntentType::Hint, "give me a hint"},
        {IntentType::Hint, "small hint please"},
        {IntentType::Hint, "just give a clue"},
        {IntentType::Hint, "help me with a hint"},
        {IntentType::Hint, "just a hint"},
        {IntentType::Hint, "hint only"},
        {IntentType::Hint, "nudge me in right direction"},
        {IntentType::Hint, "give me a small clue"},
        {IntentType::Hint, "what data structure should i use"},
        {IntentType::Hint, "what should i think about"},
        {IntentType::Hint, "point me in the right direction"},
        {IntentType::Hint, "give me a nudge"},
        {IntentType::Hint, "what data structures are useful here"},
        {IntentType::Hint, "just give me a direction"},
        {IntentType::Hint, "hint me on the data structure"},
        {IntentType::Hint, "what kind of algorithm should i think about"},

        // ── ComplexityAnalysis ──
        {IntentType::ComplexityAnalysis, "what is the complexity"},
        {IntentType::ComplexityAnalysis, "give me complexity"},
        {IntentType::ComplexityAnalysis, "analyze complexity"},
        {IntentType::ComplexityAnalysis, "what is the time and space complexity"},
        {IntentType::ComplexityAnalysis, "calculate big o"},
        {IntentType::ComplexityAnalysis, "find the complexity"},
        {IntentType::ComplexityAnalysis, "complexity analysis"},
        {IntentType::ComplexityAnalysis, "what is the overall complexity"},
        {IntentType::ComplexityAnalysis, "give me time and space complexity"},
        {IntentType::ComplexityAnalysis, "analyze time and space"},
        {IntentType::ComplexityAnalysis, "what is the big o complexity"},

        // ── TimeComplexity ──
        {IntentType::TimeComplexity, "what is the time complexity"},
        {IntentType::TimeComplexity, "analyze time complexity"},
        {IntentType::TimeComplexity, "what is the big o time"},
        {IntentType::TimeComplexity, "time complexity only"},
        {IntentType::TimeComplexity, "calculate time complexity"},
        {IntentType::TimeComplexity, "give me time complexity"},
        {IntentType::TimeComplexity, "what is the runtime complexity"},
        {IntentType::TimeComplexity, "what is the time complexity of this"},
        {IntentType::TimeComplexity, "give me only the time complexity"},
        {IntentType::TimeComplexity, "how fast is this algorithm"},

        // ── SpaceComplexity ──
        {IntentType::SpaceComplexity, "what is the space complexity"},
        {IntentType::SpaceComplexity, "analyze space complexity"},
        {IntentType::SpaceComplexity, "how much memory does this use"},
        {IntentType::SpaceComplexity, "space complexity only"},
        {IntentType::SpaceComplexity, "calculate space complexity"},
        {IntentType::SpaceComplexity, "give me space complexity"},
        {IntentType::SpaceComplexity, "what is the memory complexity"},
        {IntentType::SpaceComplexity, "give me only the space complexity"},
        {IntentType::SpaceComplexity, "how much memory does this algorithm need"},
        {IntentType::SpaceComplexity, "what is the memory usage"},

        // ── EdgeCaseCheck ──
        {IntentType::EdgeCaseCheck, "give me edge cases"},
        {IntentType::EdgeCaseCheck, "what are the edge cases"},
        {IntentType::EdgeCaseCheck, "possible edge cases"},
        {IntentType::EdgeCaseCheck, "check edge cases"},
        {IntentType::EdgeCaseCheck, "what boundary cases exist"},
        {IntentType::EdgeCaseCheck, "any edge cases here"},
        {IntentType::EdgeCaseCheck, "edge cases only"},
        {IntentType::EdgeCaseCheck, "what corner cases should i handle"},
        {IntentType::EdgeCaseCheck, "list the edge cases"},
        {IntentType::EdgeCaseCheck, "what are the tricky edge cases"},
        {IntentType::EdgeCaseCheck, "give me all edge cases"},
        {IntentType::EdgeCaseCheck, "what corner cases exist"},
        {IntentType::EdgeCaseCheck, "boundary conditions for this problem"},

        // ── TestCaseRequest ──
        {IntentType::TestCaseRequest, "give me test cases"},
        {IntentType::TestCaseRequest, "generate test cases"},
        {IntentType::TestCaseRequest, "create test cases"},
        {IntentType::TestCaseRequest, "give me 4 test cases"},
        {IntentType::TestCaseRequest, "sample test cases please"},
        {IntentType::TestCaseRequest, "test cases only"},
        {IntentType::TestCaseRequest, "what are some good test cases"},
        {IntentType::TestCaseRequest, "give me input output examples"},
        {IntentType::TestCaseRequest, "generate 4 test cases for this"},
        {IntentType::TestCaseRequest, "give me sample inputs and outputs"},
        {IntentType::TestCaseRequest, "create input output test cases"},
        {IntentType::TestCaseRequest, "what test inputs should i try"},
        {IntentType::TestCaseRequest, "provide test cases for this problem"},
    };

    int total = (int)rawExamples.size();
    std::cout << "[IntentDatabase] Initializing " << total
              << " intent examples...\n";

    for (int i = 0; i < total; i++)
    {
        IntentExample entry;
        entry.intent      = rawExamples[i].first;
        entry.exampleText = rawExamples[i].second;
        entry.embedding   = embedder.generateEmbedding(entry.exampleText);

        // FIX: Skip entries that got empty embeddings (engine failure mid-init)
        if (entry.embedding.empty())
        {
            std::cerr << "  [WARNING] Skipping example " << (i + 1)
                      << " — empty embedding returned.\n";
            continue;
        }

        examples.push_back(entry);

        if ((i + 1) % 20 == 0 || (i + 1) == total)
            std::cout << "  [" << (i + 1) << "/" << total << "] done\n";
    }

    std::cout << "[IntentDatabase] Intent database ready ("
              << examples.size() << " examples loaded).\n";
}