#pragma once
// ╔══════════════════════════════════════════════════════════════════╗
//  AlgoForgesUI.h — Strategic Command Center — AlgoForges
// ╚══════════════════════════════════════════════════════════════════╝
#include "imgui.h"
#include "imgui_internal.h"
#include <GLFW/glfw3.h>
#include <string>
#include <vector>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <iostream>
using namespace std;

#include "AppBridge.h"

// ═══════════════════════════════════════════════════════════════════
//  COLOUR PALETTE
// ═══════════════════════════════════════════════════════════════════
namespace AF {
constexpr ImU32 BG_VOID      = IM_COL32( 4,  5,  8, 255);
constexpr ImU32 BG_PANEL     = IM_COL32( 9, 11, 16, 255);
constexpr ImU32 BG_PANEL2    = IM_COL32(13, 16, 22, 255);
constexpr ImU32 BG_INPUT     = IM_COL32( 7,  9, 14, 255);
constexpr ImU32 AMBER        = IM_COL32(255, 160,  30, 255);
constexpr ImU32 AMBER_DIM    = IM_COL32(180, 100,  15, 160);
constexpr ImU32 AMBER_GLOW   = IM_COL32(255, 180,  60,  80);
constexpr ImU32 AMBER_DARK   = IM_COL32( 80,  40,   5, 255);
constexpr ImU32 CYAN         = IM_COL32(  0, 220, 220, 255);
constexpr ImU32 CYAN_DIM     = IM_COL32(  0, 140, 140, 160);
constexpr ImU32 CYAN_GLOW    = IM_COL32(  0, 200, 200,  60);
constexpr ImU32 GREEN        = IM_COL32( 50, 220, 100, 255);
constexpr ImU32 GREEN_DIM    = IM_COL32( 30, 130,  60, 160);
constexpr ImU32 RED          = IM_COL32(220,  55,  55, 255);
constexpr ImU32 RED_DIM      = IM_COL32(140,  30,  30, 160);
constexpr ImU32 YELLOW       = IM_COL32(240, 200,  40, 255);
constexpr ImU32 PURPLE       = IM_COL32(160,  80, 255, 255);
constexpr ImU32 TXT_BRIGHT   = IM_COL32(235, 235, 240, 255);
constexpr ImU32 TXT_MID      = IM_COL32(160, 165, 175, 255);
constexpr ImU32 TXT_DIM      = IM_COL32( 85,  90, 100, 255);
constexpr ImU32 TXT_AMBER    = IM_COL32(255, 165,  40, 255);
constexpr ImU32 TXT_CYAN     = IM_COL32(  0, 210, 210, 255);
constexpr ImU32 BORDER       = IM_COL32( 35,  40,  52, 255);
constexpr ImU32 BORDER_GLOW  = IM_COL32( 60,  70,  90, 255);

static ImU32 Alpha(ImU32 col, float a) {
    ImVec4 c = ImGui::ColorConvertU32ToFloat4(col);
    c.w *= a; return ImGui::ColorConvertFloat4ToU32(c);
}
static ImVec4 ToV4(ImU32 col) { return ImGui::ColorConvertU32ToFloat4(col); }
static float  Pulse(float t, float freq=1.f){ return (sinf(t*freq*6.2832f)+1.f)*.5f; }
static float  EaseOut(float t){ float u=1-t; return 1-u*u*u; }
}

// ═══════════════════════════════════════════════════════════════════
//  ANIMATED SCAN LINE HELPER
// ═══════════════════════════════════════════════════════════════════
struct ScanLine {
    float y = 0, speed = 0.18f;
    void Update(float dt, float h){ y = fmodf(y + speed * h * dt, h); }
    void Draw(ImDrawList* dl, ImVec2 origin, float w, float h, ImU32 col){
        float gy = origin.y + y;
        dl->AddRectFilled({origin.x, gy-1.f},{origin.x+w, gy+1.f}, col);
    }
};

// ═══════════════════════════════════════════════════════════════════
//  COMPLEXITY RADAR
// ═══════════════════════════════════════════════════════════════════
class ComplexityRadar {
public:
    struct Axis { string name; float value; ImU32 col; };
    void SetAxes(vector<Axis> axes){ m_axes = move(axes); }
    int GetAxisCount() const { return (int)m_axes.size(); }
    void Draw(ImDrawList* dl, ImVec2 centre, float radius, float time) {
        if(m_axes.empty()) return;
        int N = (int)m_axes.size();
        float step = 6.2832f / N;
        for(int ring = 1; ring <= 4; ring++){
            float r = radius * ring / 4.f;
            vector<ImVec2> pts;
            for(int i=0;i<N;i++){
                float a = i*step - 1.5708f;
                pts.push_back({centre.x+cosf(a)*r, centre.y+sinf(a)*r});
            }
            for(int i=0;i<N;i++)
                dl->AddLine(pts[i], pts[(i+1)%N], AF::Alpha(AF::BORDER,0.6f), 1.f);
        }
        for(int i=0;i<N;i++){
            float a = i*step - 1.5708f;
            dl->AddLine(centre,
                {centre.x+cosf(a)*radius, centre.y+sinf(a)*radius},
                AF::Alpha(AF::BORDER,0.5f), 1.f);
        }
        float pulse = 0.88f + 0.12f * sinf(time * 2.f);
        vector<ImVec2> data;
        for(int i=0;i<N;i++){
            float a = i*step - 1.5708f;
            float r = radius * m_axes[i].value * pulse;
            data.push_back({centre.x+cosf(a)*r, centre.y+sinf(a)*r});
        }
        for(int i=0;i<N;i++)
            dl->AddTriangleFilled(centre, data[i], data[(i+1)%N],
                AF::Alpha(AF::AMBER, 0.18f));
        for(int i=0;i<N;i++)
            dl->AddLine(data[i], data[(i+1)%N], AF::Alpha(AF::AMBER, 0.85f), 1.8f);
        for(int i=0;i<N;i++){
            dl->AddCircleFilled(data[i], 4.f, m_axes[i].col);
            dl->AddCircle(data[i], 4.f, AF::AMBER, 8, 1.f);
        }
        for(int i=0;i<N;i++){
            float a = i*step - 1.5708f;
            float lr = radius + 20.f;
            ImVec2 lp = {centre.x+cosf(a)*lr, centre.y+sinf(a)*lr};
            ImVec2 tsz = ImGui::CalcTextSize(m_axes[i].name.c_str());
            dl->AddText({lp.x-tsz.x*.5f, lp.y-tsz.y*.5f},
                AF::TXT_MID, m_axes[i].name.c_str());
        }
    }
private:
    vector<Axis> m_axes;
};

// ═══════════════════════════════════════════════════════════════════
//  UNIQUENESS SCORE RING
// ═══════════════════════════════════════════════════════════════════
class UniquenessRing {
public:
    float score = 0.73f;
    float animT = 0.f;
    void Draw(ImDrawList* dl, ImVec2 centre, float radius, float time){
        animT = min(1.f, animT + 0.016f);
        float displayed = AF::EaseOut(animT) * score;
        dl->AddCircle(centre, radius, AF::Alpha(AF::BORDER,0.8f), 64, 6.f);
        float arcEnd = -1.5708f + displayed * 6.2832f;
        float arcStart = -1.5708f;
        int segs = 80;
        ImU32 col = (score > 0.75f) ? AF::GREEN : (score > 0.5f) ? AF::AMBER : AF::RED;
        for(int i=0;i<segs;i++){
            float a0 = arcStart + (arcEnd-arcStart)*(float)i/segs;
            float a1 = arcStart + (arcEnd-arcStart)*(float)(i+1)/segs;
            dl->AddLine(
                {centre.x+cosf(a0)*radius, centre.y+sinf(a0)*radius},
                {centre.x+cosf(a1)*radius, centre.y+sinf(a1)*radius},
                AF::Alpha(col, 0.9f), 7.f);
        }
        float pulseTip = 0.7f+0.3f*sinf(time*4.f);
        dl->AddCircleFilled(
            {centre.x+cosf(arcEnd)*radius, centre.y+sinf(arcEnd)*radius},
            6.f*pulseTip, col, 12);
        char buf[16]; snprintf(buf,sizeof(buf), "%.0f%% ", displayed*100.f);
        ImVec2 tsz = ImGui::CalcTextSize(buf);
        ImGui::SetWindowFontScale(1.8f);
        tsz = ImGui::CalcTextSize(buf);
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(),
            {centre.x-tsz.x*.5f, centre.y-tsz.y*.5f}, col, buf);
        ImGui::SetWindowFontScale(1.f);
        ImVec2 lsz = ImGui::CalcTextSize("UNIQUENESS ");
        dl->AddText({centre.x-lsz.x*.5f, centre.y+tsz.y*.2f},
            AF::TXT_DIM, "UNIQUENESS ");
    }
};

// ═══════════════════════════════════════════════════════════════════
//  SIMILARITY BAR
// ═══════════════════════════════════════════════════════════════════
struct SimilarityEntry {
    string title, number;
    float  similarity;
    string difficulty;
};

// ═══════════════════════════════════════════════════════════════════
//  EDGE CASE CARD
// ═══════════════════════════════════════════════════════════════════
struct EdgeCase {
    string description, example;
    bool   critical, present;
};

// ═══════════════════════════════════════════════════════════════════
//  QUESTION TYPE PROFICIENCY
// ═══════════════════════════════════════════════════════════════════
struct QuestionTag {
    string name, shortCode;
    int    solved, total;
    float  accuracy;
    ImU32  col;
};
struct DifficultyBreakdown {
    int easySolved=42, easyTotal=50;
    int mediumSolved=28, mediumTotal=60;
    int hardSolved=8,  hardTotal=30;
};

// ═══════════════════════════════════════════════════════════════════
//  PANEL HELPER
// ═══════════════════════════════════════════════════════════════════
class Panel {
public: 
    static void Begin(ImDrawList* dl, ImVec2 pos, ImVec2 size,
        const char* title, ImU32 accentCol, float time,
        bool scanline=true, ScanLine* scan=nullptr)
    {
        float x=pos.x,y=pos.y,w=size.x,h=size.y;
        dl->AddRectFilled({x-2,y-2},{x+w+2,y+h+2}, AF::Alpha(accentCol,0.08f),4.f);
        dl->AddRectFilled({x,y},{x+w,y+h}, AF::BG_PANEL, 3.f);
        dl->AddRectFilled({x,y},{x+w,y+2}, accentCol);
        dl->AddLine({x,y+14},{x,y}, accentCol, 2.f);
        dl->AddLine({x,y},{x+14,y}, accentCol, 2.f);
        dl->AddLine({x+w-14,y},{x+w,y}, accentCol, 2.f);
        dl->AddLine({x+w,y},{x+w,y+14}, accentCol, 2.f);
        dl->AddLine({x,y+h-14},{x,y+h}, AF::Alpha(accentCol,0.4f),1.f);
        dl->AddLine({x,y+h},{x+14,y+h}, AF::Alpha(accentCol,0.4f),1.f);
        dl->AddLine({x+w-14,y+h},{x+w,y+h}, AF::Alpha(accentCol,0.4f),1.f);
        dl->AddLine({x+w,y+h-14},{x+w,y+h}, AF::Alpha(accentCol,0.4f),1.f);
        dl->AddRect({x,y},{x+w,y+h}, AF::BORDER, 3.f, 0, 1.f);
        if(scanline && scan){
            float glow = 0.12f+0.06f*sinf(time*2.f);
            scan->Draw(dl, pos, w, h, AF::Alpha(accentCol,glow));
        }
        dl->AddRectFilled({x,y},{x+w,y+26}, AF::Alpha(accentCol,0.12f));
        dl->AddLine({x,y+26},{x+w,y+26}, AF::Alpha(accentCol,0.35f),1.f);
        float pulse = 0.92f+0.08f*sinf(time*1.5f);
        dl->AddText({x+12,y+6}, AF::Alpha(accentCol,(int)(pulse*255)/255.f), title);
        float dotP = 0.6f+0.4f*sinf(time*3.f);
        dl->AddCircleFilled({x+w-16,y+13}, 4.f, AF::Alpha(accentCol,dotP), 8);
    }
};

// ═══════════════════════════════════════════════════════════════════
//  MAIN AlgoForges UI CLASS
// ═══════════════════════════════════════════════════════════════════
class AlgoForgesUI {
public:
    explicit AlgoForgesUI(GLFWwindow* window, AppBridge* bridge = nullptr)
        : m_window(window), m_bridge(bridge) { Init(); }

    void Init(){
        m_time = 0;
        memset(m_problemBuf, 0, sizeof(m_problemBuf));
        memset(m_tabBuf,     0, sizeof(m_tabBuf));

        strncpy(m_tabBuf[0],
             "# solution.py  —  AI-generated optimized solution\n"
             "# (Read-only: paste problem → FORGE → ask query → FORGE)\n",
            sizeof(m_tabBuf[0])-1);

        strncpy(m_tabBuf[1],
             "# brute.py  —  Brute-force reference (Read-only)\n"
             "# Paste problem → FORGE → ask query → FORGE\n",
            sizeof(m_tabBuf[1])-1);

        strncpy(m_tabBuf[2],
             "# Problem Notes\n\n"
             "## Key Insight\n"
             "Use a hash map to store complement -> index.\n"
             "Single pass O(n) instead of nested O(n^2).\n\n"
             "## Gotchas\n"
             "- Same element cannot be used twice\n"
             "- Guaranteed exactly one solution\n\n"
             "## Related Patterns\n"
             "- Two Pointers (sorted array variant)\n"
             "- Sliding Window\n\n"
             "## TODO\n"
             "- [ ] Handle edge: empty array\n"
             "- [ ] Benchmark against brute force\n",
            sizeof(m_tabBuf[2])-1);

        m_scanTool.speed = 0.15f;
        m_generatedTests = {};
        m_debugOutput = {};
        m_cmpDiffs    = {};
        m_similarities = {};
        m_edgeCases = {};
        m_radar.SetAxes({});
        m_uniqueness.score = 0.f;
        m_uniqueness.animT = 0.f;
        m_bruteForce   = "";
        m_optimized    = "";

        m_scanProblem.speed = 0.12f; m_scanBrute.speed  = 0.16f;
        m_scanOpt.speed     = 0.20f; m_scanSim.speed    = 0.14f;
        m_scanEdge.speed    = 0.18f; m_scanRadar.speed  = 0.10f;
        m_scanCode.speed    = 0.08f; m_scanUnique.speed = 0.22f;
        m_scanProf.speed    = 0.13f;

        m_tags = {
            { "Arrays & Hashing",     "ARR",  38, 42, 0.90f, AF::GREEN },
            { "Two Pointers",         "2PTR", 18, 20, 0.90f, AF::GREEN },
            { "Sliding Window",       "SW",   14, 18, 0.78f, AF::AMBER },
            { "Binary Search",        "BS",   20, 28, 0.71f, AF::AMBER },
            { "Stack / Queue",        "STK",  16, 20, 0.80f, AF::GREEN },
            { "Trees / BST",          "TRE",  22, 35, 0.63f, AF::AMBER },
            { "Graphs / BFS/DFS",     "GRP",  12, 30, 0.40f, AF::RED   },
            { "Dynamic Programming",  "DP",    8, 32, 0.25f, AF::RED   },
            { "Greedy",               "GRD",  14, 18, 0.78f, AF::AMBER },
            { "Backtracking",         "BT",    6, 20, 0.30f, AF::RED   },
            { "Bit Manipulation",     "BIT",  10, 12, 0.83f, AF::GREEN },
            { "Math / Number Thy",    "MTH",   9, 14, 0.64f, AF::AMBER },
        };
    }

    void SetUsername(const string & name) { m_username = name; }
    void SetNotes(const string & notes) {
        strncpy(m_tabBuf[2], notes.c_str(), sizeof(m_tabBuf[2])-1);
        m_tabBuf[2][sizeof(m_tabBuf[2])-1] = 0;
        m_notesDirty = false;
    }

    bool WasAnalysisClicked() {
        if (m_wasForgeClicked) { m_wasForgeClicked = false; return true; }
        return false;
    } 

    bool WasQuerySubmitted(string & outQuery) {
        if (m_hasQuery) {
            outQuery = m_pendingQuery;
            m_pendingQuery.clear();
            m_hasQuery = false;
            return true;
        }
        return false;
    }

    const char* GetProblemText() const { return m_problemBuf; }

    void NotifyLoading(bool loading, const string & status = "") {
        m_backendLoading = loading;
        if (!status.empty()) m_statusMsg = status;
        if (loading) { m_analysisRunning = true; m_analysisProgress = 0.f; }
        else         { m_analysisRunning = false; m_analysisProgress = 1.f; }
    }

    // ═══════════════════════════════════════════════════════════════
    //  FIX: ApplyPanelData - Smart selective clearing
    // ═══════════════════════════════════════════════════════════════
    void ApplyPanelData(const PanelData & d) {
        // Only clear if this is a NEW action (not ProblemPasted which preserves similarity)
        if (d.actionMessage != "ProblemPasted" && !d.actionMessage.empty() 
            && d.actionMessage != m_lastActionMessage) {
            
            // Clear ONLY what the new response doesn't populate
            if (d.bruteApproach.empty() && d.bruteCode.empty()) {
                m_bruteForce = "";
                m_bruteComplexity = "";
            }
            if (d.optimalApproach.empty() && d.optimalCode.empty()) {
                m_optimized = "";
                m_optimalComplexity = "";
            }
            
            // Clear stats only if not provided
            if (d.timeComplexity.empty() && d.bruteTime.empty() && d.optimalTime.empty())
                m_liveTime = "";
            if (d.spaceComplexity.empty() && d.bruteSpace.empty() && d.optimalSpace.empty())
                m_liveSpace = "";
            
            // Clear edge cases/tests only if not provided
            if (d.edgeCases.empty()) m_edgeCases.clear();
            if (d.testCases.empty()) m_generatedTests.clear();
            
            // Clear radar/uniqueness only if not provided
            if (d.radarTime == 0 && d.radarSpace == 0 && d.radarClarity == 0) {
                m_radar.SetAxes({});
                m_uniqueness.score = 0.f;
            }
        }
        
        m_lastActionMessage = d.actionMessage;

        // ── Approach panels ───────────────────────────────────────
        if (!d.bruteApproach.empty())   m_bruteForce   = d.bruteApproach;
        if (!d.optimalApproach.empty()) m_optimized    = d.optimalApproach;

        // Complexity footer lines in approach panels
        if (!d.bruteTime.empty() || !d.bruteSpace.empty())
             m_bruteComplexity  = d.bruteTime  + " / " + d.bruteSpace;
        if (!d.optimalTime.empty() || !d.optimalSpace.empty())
            m_optimalComplexity = d.optimalTime + " / " + d.optimalSpace;

        // ── Code editor tabs ──────────────────────────────────────
        if (!d.optimalCode.empty()) {
            strncpy(m_tabBuf[0], d.optimalCode.c_str(), sizeof(m_tabBuf[0])-1);
            m_tabBuf[0][sizeof(m_tabBuf[0])-1] = 0;
        }
        if (!d.bruteCode.empty()) {
            strncpy(m_tabBuf[1], d.bruteCode.c_str(), sizeof(m_tabBuf[1])-1);
            m_tabBuf[1][sizeof(m_tabBuf[1])-1] = 0;
        }

        // ── Stats / complexity panel ──────────────────────────────
        if (!d.timeComplexity.empty())   m_liveTime = d.timeComplexity;
        else if (!d.optimalTime.empty()) m_liveTime = d.optimalTime;
        else if (!d.bruteTime.empty())   m_liveTime = d.bruteTime;
        
        if (!d.spaceComplexity.empty())  m_liveSpace = d.spaceComplexity;
        else if (!d.optimalSpace.empty()) m_liveSpace = d.optimalSpace;
        else if (!d.bruteSpace.empty())   m_liveSpace = d.bruteSpace;
        
        if (!d.paradigm.empty())         m_liveParadigm  = d.paradigm;
        if (!d.recursion.empty())        m_liveRecursion = d.recursion;
        if (!d.stable.empty())           m_liveStable    = d.stable;
        if (!d.inPlace.empty())          m_liveInPlace   = d.inPlace;

        // ── Radar ─────────────────────────────────────────────────
        if (d.radarTime > 0 || d.radarSpace > 0 || d.radarClarity > 0 || 
            d.radarOptimal > 0 || d.radarEdges > 0 || d.radarScale > 0) {
            m_radar.SetAxes({
                { "Time",    d.radarTime    / 100.f, AF::AMBER },
                { "Space",   d.radarSpace   / 100.f, AF::CYAN  },
                { "Optimal", d.radarOptimal / 100.f, AF::GREEN },
                { "Edges",   d.radarEdges   / 100.f, AF::RED   },
                { "Clarity", d.radarClarity / 100.f, AF::PURPLE},
                { "Scale",   d.radarScale   / 100.f, AF::YELLOW},
            });
        }

        // ── Uniqueness ────────────────────────────────────────────
        if (d.uniquenessScore > 0) {
            m_uniqueness.score = d.uniquenessScore / 100.f;
            m_uniqueness.animT = 0.f;
        }

        // ── Edge cases ────────────────────────────────────────────
        if (!d.edgeCases.empty()) {
            m_edgeCases.clear();
            for (auto & e : d.edgeCases) {
                EdgeCase ec;
                ec.description = e.caseDesc;
                ec.example     = e.example;
                ec.critical    = e.critical;
                ec.present     = e.present;
                m_edgeCases.push_back(ec);
            }
        }

        // ── Test cases ────────────────────────────────────────────
        if (!d.testCases.empty()) {
            m_generatedTests.clear();
            for (auto & t : d.testCases) {
                ImU32 col = (t.type == "Edge")   ? AF::AMBER :
                            (t.type == "Stress") ? AF::PURPLE : AF::GREEN;
                m_generatedTests.push_back({t.input, t.expectedOutput,
                                            t.type, "READY", col});
            }
        }

        // ── Similarity panel ──────────────────────────────────────
        if (d.actionMessage == "ProblemPasted") {
            m_similarities.clear();
            for (auto & s : d.similarProblems) {
                SimilarityEntry se;
                se.title      = s.title;
                se.number     = "#" + to_string(s.probId);
                se.similarity = s.percent / 100.f;
                se.difficulty = s.difficulty;
                m_similarities.push_back(se);
            }
        }

        // ── Hint strings ──────────────────────────────────────────
        if (!d.bruteHintDS.empty())      m_hintBruteDS    = d.bruteHintDS;
        if (!d.bruteHintTime.empty())    m_hintBruteTime  = d.bruteHintTime;
        if (!d.bruteHintNudge.empty())   m_hintBruteNudge = d.bruteHintNudge;
        if (!d.optimalHintDS.empty())    m_hintOptDS      = d.optimalHintDS;
        if (!d.optimalHintTime.empty())  m_hintOptTime    = d.optimalHintTime;
        if (!d.optimalHintNudge.empty()) m_hintOptNudge   = d.optimalHintNudge;

        // ── Explain strings ───────────────────────────────────────
        if (!d.problemExplanation.empty()) m_explainText   = d.problemExplanation;
        if (!d.whyBruteLags.empty())       m_whyBruteLags  = d.whyBruteLags;

        // ── User profile ──────────────────────────────────────────
        if (!d.skillLevelStr.empty()) {
            m_diffBreak.easySolved   = d.easySolved;
            m_diffBreak.easyTotal    = d.easyTotal;
            m_diffBreak.mediumSolved = d.mediumSolved;
            m_diffBreak.mediumTotal  = d.mediumTotal;
            m_diffBreak.hardSolved   = d.hardSolved;
            m_diffBreak.hardTotal    = d.hardTotal;
            m_skillLevelStr          = d.skillLevelStr;
            if (!d.weakAreas.empty() || !d.strongAreas.empty())
                _rebuildTagsFromProfile(d);
        }

        // ── Detected problem title ────────────────────────────────
        if (!d.detectedTitle.empty() && d.detectedTitle != "Custom Problem")
            m_detectedTitle = d.detectedTitle;

        // ── Status / error ────────────────────────────────────────
        m_statusMsg    = d.statusText;
        m_errorMsg     = d.errorMessage;
        m_backendLoading = d.isLoading;
        if (!d.isLoading) { m_analysisRunning = false; m_analysisProgress = 1.f; }
    }

    void Render(float dt){
        m_time += dt;

        // ── FIX: Poll bridge every frame - check for ANY data change ──
        if (m_bridge && !m_bridge->isProcessing()) {
            PanelData latest = m_bridge->getPanelData();
            // Check for ANY meaningful data, not just statusText
            bool hasData = !latest.statusText.empty() || 
                          !latest.errorMessage.empty() ||
                          !latest.optimalCode.empty() || 
                          !latest.bruteCode.empty() ||
                          !latest.edgeCases.empty() || 
                          !latest.testCases.empty() ||
                          latest.uniquenessScore > 0 || 
                          latest.radarTime > 0 ||
                          !latest.bruteApproach.empty() || 
                          !latest.optimalApproach.empty() ||
                          !latest.timeComplexity.empty() ||
                          !latest.spaceComplexity.empty();
                          
            if (hasData) {
                ApplyPanelData(latest);
            }
        }

        ImGuiIO & io = ImGui::GetIO();
        ImVec2   scr = io.DisplaySize;

        ImGui::SetNextWindowPos({0,0});
        ImGui::SetNextWindowSize(scr);
        ImGui::SetNextWindowBgAlpha(0.f);
        ImGui::Begin("##AFHost", nullptr,
            ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_NoFocusOnAppearing |
            ImGuiWindowFlags_NoMove);

        ImDrawList* dl = ImGui::GetWindowDrawList();
        DrawBackground(dl, scr);

        float titleH  = 30.f;
        float statusH = 52.f;
        float topBarH = titleH + statusH;
        DrawTitleBar(dl, scr, titleH);
        DrawTopBar(dl, scr, titleH, statusH);

        float pad   = 10.f;
        float colY  = topBarH + pad;
        float colH  = scr.y - topBarH - pad * 2.f;
        float col1W = scr.x * 0.26f;
        float col2W = scr.x * 0.45f;
        float col3W = scr.x - col1W - col2W - pad * 4.f;
        float col1X = pad;
        float col2X = col1X + col1W + pad;
        float col3X = col2X + col2W + pad;

        DrawColumn1 (dl, {col1X, colY}, {col1W, colH}, dt);
        DrawColumn2(dl, {col2X, colY}, {col2W, colH}, dt);
        DrawColumn3(dl, {col3X, colY}, {col3W, colH}, dt);

        ImGui::End();
    }

private:
    GLFWwindow* m_window   = nullptr;
    AppBridge*  m_bridge   = nullptr;
    float       m_time     = 0;
    string      m_lastActionMessage;  // Track last action for selective clearing
    bool        m_dragging = false;
    double      m_dragOffX = 0, m_dragOffY = 0;
    bool        m_maximized = false;
    bool   m_wasForgeClicked = false;
    bool   m_hasQuery        = false;
    string m_pendingQuery;
    bool   m_backendLoading  = false;
    string m_statusMsg;
    string m_errorMsg;
    string m_username;
    string m_detectedTitle;
    string m_skillLevelStr;

    string m_bruteComplexity  = "";
    string m_optimalComplexity = "";
    string m_liveTime      = "";
    string m_liveSpace     = "";
    string m_liveParadigm  = "";
    string m_liveRecursion = "";
    string m_liveStable    = "";
    string m_liveInPlace   = "";

    string m_hintBruteDS, m_hintBruteTime, m_hintBruteNudge;
    string m_hintOptDS,   m_hintOptTime,   m_hintOptNudge;
    string m_explainText, m_whyBruteLags;
    char    m_queryBuf[512] = {};
    bool   m_notesDirty   = false;
    float  m_notesSaveTimer = 0.f;

    string m_bruteForce, m_optimized;
    char   m_problemBuf[2048];
    char   m_tabBuf[3][8192] = {};
    int    m_selectedApproach = 1;
    int    m_selectedTab      = 0;
    bool   m_analysisRunning  = false;
    float  m_analysisProgress = 0.f;

    int    m_toolTab       = 0;
    char   m_testInputBuf[1024] = {};
    char   m_debugBuf[4096]     = {};
    char   m_cmpBuf[4096]       = {};
    bool   m_testRunning  = false; float m_testProgress  = 0.f;
    bool   m_debugRunning = false; float m_debugProgress = 0.f;
    bool   m_cmpRunning   = false; float m_cmpProgress   = 0.f;

    struct TestCase { string input, expected, type, status; ImU32 col; };
    vector<TestCase> m_generatedTests;
    struct DebugLine { string text; ImU32 col; };
    vector<DebugLine> m_debugOutput;
    struct CmpDiff { int line; string left, right; };
    vector<CmpDiff> m_cmpDiffs;
    ScanLine m_scanTool;

    vector<SimilarityEntry> m_similarities;
    vector<EdgeCase>        m_edgeCases;
    vector<QuestionTag>     m_tags;
    DifficultyBreakdown     m_diffBreak;
    ScanLine                m_scanProf;
    ComplexityRadar         m_radar;
    UniquenessRing          m_uniqueness;

    ScanLine m_scanProblem, m_scanBrute, m_scanOpt;
    ScanLine m_scanSim,     m_scanEdge,  m_scanRadar;
    ScanLine m_scanCode,    m_scanUnique;

    void DrawBackground(ImDrawList* dl, ImVec2 scr){
        dl->AddRectFilled({0,0}, scr, AF::BG_VOID);
        for(float x=0; x<scr.x; x+=40.f)
            dl->AddLine({x,0},{x,scr.y}, AF::Alpha(AF::BORDER,0.3f), 0.5f);
        for(float y=0; y<scr.y; y+=40.f)
            dl->AddLine({0,y},{scr.x,y}, AF::Alpha(AF::BORDER,0.3f), 0.5f);
        dl->AddCircleFilled({0,scr.y}, scr.x*.35f, AF::Alpha(AF::AMBER,0.03f), 48);
        dl->AddCircleFilled({scr.x,0}, scr.x*.3f,  AF::Alpha(AF::CYAN, 0.03f), 48);
    }

    void DrawTitleBar(ImDrawList* dl, ImVec2 scr, float h){
        dl->AddRectFilled({0,0},{scr.x,h}, AF::Alpha(IM_COL32(6,8,14,255),0.99f));
        dl->AddLine({0,h-1},{scr.x,h-1}, AF::Alpha(AF::AMBER,0.25f),1.f);
        const char* titleStr = "AlgoForges  —  Strategic Command Center";
        ImVec2 tsz = ImGui::CalcTextSize(titleStr);
        dl->AddText({scr.x*.5f-tsz.x*.5f, h*.5f-tsz.y*.5f},
                    AF::Alpha(AF::TXT_MID,0.85f), titleStr);

        float btnAreaW = 110.f;
        ImGui::SetCursorScreenPos({0,0});
        ImGui::InvisibleButton("##titleDrag", {scr.x-btnAreaW, h});
        if(ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)){
            if(m_window && !m_maximized){
                double mx, my;
                glfwGetCursorPos(m_window, &mx, &my);
                if(!m_dragging){
                    m_dragging = true;
                    int wx,wy; glfwGetWindowPos(m_window, &wx, &wy);
                    m_dragOffX = mx; m_dragOffY = my;
                }
                int wx,wy; glfwGetWindowPos(m_window, &wx, &wy);
                glfwSetWindowPos(m_window,
                    (int)(wx+mx-m_dragOffX),
                    (int)(wy+my-m_dragOffY));
            }
        } else { m_dragging = false; }

        if (ImGui::IsItemHovered() &&
           ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && m_window){
            if(m_maximized){ glfwRestoreWindow(m_window);  m_maximized=false; }
            else            { glfwMaximizeWindow(m_window); m_maximized=true;  }
        }

        struct WinBtn { const char* symbol; ImU32 hoverBg, iconCol; };
        WinBtn wbtns[] = {
            { "─",   IM_COL32(50,55,65,200),   IM_COL32(200,200,200,255)},
            { "[+]", IM_COL32(50,55,65,200),   IM_COL32(200,200,200,255)},
            { "[X]", IM_COL32(185,38,38,230),  IM_COL32(255,255,255,255)},
        };
        float btnW=36.f, btnH=h, btnStartX=scr.x-(btnW*3.f);
        for(int i=0;i<3;i++){
            float bx=btnStartX+i*btnW;
            ImVec2 bp0={bx,0}, bp1={bx+btnW,btnH};
            bool hov=ImGui::IsMouseHoveringRect(bp0,bp1);
            if(hov) dl->AddRectFilled(bp0,bp1,wbtns[i].hoverBg);
            if(i==0){
                float ly=btnH*.5f+1.f;
                dl->AddLine({bx+10,ly},{bx+btnW-10,ly},
                    hov?IM_COL32(255,255,255,255):wbtns[i].iconCol, 1.8f);
            } else {
                ImVec2 isz=ImGui::CalcTextSize(wbtns[i].symbol);
                dl->AddText({bx+(btnW-isz.x)*.5f, btnH*.5f-isz.y*.5f},
                    hov?IM_COL32(255,255,255,255):wbtns[i].iconCol, wbtns[i].symbol);
            }
            if(i<2) dl->AddLine({bx+btnW-0.5f,6},{bx+btnW-0.5f,btnH-6},
                                  AF::Alpha(AF::BORDER,0.6f),1.f);
            ImGui::SetCursorScreenPos(bp0);
            ImGui::InvisibleButton(("##wb"+to_string(i)).c_str(),{btnW,btnH});
            if(ImGui::IsItemClicked() && m_window){
                if(i==0) glfwIconifyWindow(m_window);
                else if(i==1){
                    if(m_maximized){glfwRestoreWindow(m_window);m_maximized=false;}
                    else{glfwMaximizeWindow(m_window);m_maximized=true;}
                }
                else if(i==2) glfwSetWindowShouldClose(m_window,GLFW_TRUE);
            }
        }
    }

    void DrawTopBar(ImDrawList* dl, ImVec2 scr, float titleH, float h){
        float y0=titleH, y1=titleH+h;
        dl->AddRectFilled({0,y0},{scr.x,y1}, AF::Alpha(AF::BG_PANEL2,0.98f));
        dl->AddLine({0,y1},{scr.x,y1}, AF::AMBER, 2.f);
        float mid=y0+h*.5f;
        ImGui::SetWindowFontScale(1.6f);
        dl->AddText(ImGui::GetFont(),ImGui::GetFontSize(),
                    {16,mid-ImGui::GetFontSize()*.5f-8.f}, AF::AMBER, ">> ALGOFORGES");
        ImGui::SetWindowFontScale(1.f);
        dl->AddText({18,mid+4.f}, AF::TXT_DIM, "STRATEGIC COMMAND CENTER  v2.4.1");
        dl->AddLine({260,y0+6},{260,y1-6}, AF::Alpha(AF::AMBER,0.3f),1.f);
        
        struct Chip{const char* label; ImU32 col; float x;};
        bool llmReady = m_bridge && m_bridge->isReady();
        bool dbReady  = m_bridge && m_bridge->isReady();
        Chip chips[]={
            { "[*] FORGE ONLINE",                   AF::GREEN,                        280.f},
            {llmReady? "[~] AI ENGINE": "[~] AI OFFLINE", llmReady?AF::CYAN:AF::RED,  420.f},
            {dbReady ? "[#] DB SYNC"  : "[#] DB OFFLINE",  dbReady?AF::AMBER:AF::RED, 540.f},
        };
        for(auto & c:chips){
            float pulse=0.7f+0.3f*sinf(m_time*2.f+c.x);
            dl->AddText({c.x,mid-7.f}, AF::Alpha(c.col,pulse), c.label);
        }

        if (!m_detectedTitle.empty()) {
            string dt2 = ">>  " + m_detectedTitle;
            ImVec2 dtsz = ImGui::CalcTextSize(dt2.c_str());
            dl->AddText({scr.x*.5f - dtsz.x*.5f, mid-7.f},
                        AF::Alpha(AF::TXT_AMBER, 0.85f), dt2.c_str());
        }

        char timeBuf[32];
        snprintf(timeBuf,sizeof(timeBuf), "SESSION  %05.1fs",m_time);
        ImVec2 tsz=ImGui::CalcTextSize(timeBuf);
        dl->AddText({scr.x-tsz.x-150.f,mid-7.f}, AF::TXT_MID, timeBuf);

        float badgeX=scr.x-138.f, badgeW=128.f, badgeH=22.f, badgeY=mid-badgeH*.5f;
        dl->AddRectFilled({badgeX,badgeY},{badgeX+badgeW,badgeY+badgeH},
                          AF::Alpha(AF::AMBER,0.12f),4.f);
        dl->AddRect({badgeX,badgeY},{badgeX+badgeW,badgeY+badgeH},
                    AF::Alpha(AF::AMBER,0.45f),4.f,0,1.f);
        string badgeName = m_username.empty() ? "[ FORGE_USR ]"
                         : ("[  " + m_username + " ]");
        if (badgeName.size() > 16) badgeName = badgeName.substr(0,14) + "..]";
        ImVec2 usz=ImGui::CalcTextSize(badgeName.c_str());
        dl->AddText({badgeX+(badgeW-usz.x)*.5f,badgeY+(badgeH-usz.y)*.5f},
                    AF::Alpha(AF::AMBER,0.9f), badgeName.c_str());
    }

    void DrawColumn1(ImDrawList* dl, ImVec2 pos, ImVec2 sz, float dt){
        float x=pos.x, y=pos.y, w=sz.x, gap=8.f;
        float probH=sz.y*0.32f;
        DrawProblemPanel(dl,{x,y},{w,probH},dt); y+=probH+gap;
        float simH=sz.y*0.33f;
        DrawSimilarityPanel(dl,{x,y},{w,simH}, dt); y+=simH+gap;
        float edgeH=sz.y-(probH+simH+gap*2.f);
        DrawEdgeCasePanel(dl,{x,y},{w,edgeH},dt);
    }

    void DrawColumn2(ImDrawList* dl, ImVec2 pos, ImVec2 sz, float dt){
         float x=pos.x, y=pos.y, w=sz.x, gap=8.f;
        float approachH=sz.y*0.36f, halfW=(w-gap)*0.5f;
        DrawApproachPanel(dl,{x,y},{halfW,approachH},dt,false);
        DrawApproachPanel(dl,{x+halfW+gap,y},{halfW,approachH},dt,true);
        y+=approachH+gap;
        DrawCodeEditorPanel(dl,{x,y},{w,sz.y-approachH-gap},dt);
    }

    void DrawColumn3(ImDrawList* dl, ImVec2 pos, ImVec2 sz, float dt){
        float x=pos.x, y=pos.y, w=sz.x, gap=8.f;
        float uniH=sz.y*0.20f;
        DrawUniquenessPanel(dl,{x,y},{w,uniH},dt); y+=uniH+gap;
        float radarH=sz.y*0.30f;
         DrawRadarPanel(dl,{x,y},{w,radarH},dt); y+=radarH+gap;
        float statsH=sz.y*0.17f;
        DrawStatsPanel(dl,{x,y},{w,statsH},dt); y+=statsH+gap;
        DrawProficiencyPanel(dl,{x,y},{w,sz.y-uniH-radarH-statsH-gap*3.f},dt);
    }

    void DrawProblemPanel(ImDrawList* dl, ImVec2 pos, ImVec2 sz, float dt){
        m_scanProblem.Update(dt, sz.y);
        Panel::Begin(dl, pos, sz, "PROBLEM STATEMENT", AF::AMBER, m_time,
                     true, &m_scanProblem);

        float ix=pos.x+10, iy=pos.y+32, iw=sz.x-20;
        float ih=sz.y-32-48;

         dl->AddRectFilled({ix,iy},{ix+iw,iy+ih}, AF::BG_INPUT, 4.f);
        dl->AddRect({ix,iy},{ix+iw,iy+ih}, AF::Alpha(AF::AMBER,0.25f),4.f,0,1.f);

        const float sbSz = 10.f;
        ImGui::SetCursorScreenPos({ix, iy});
        ImGui::PushStyleColor(ImGuiCol_ChildBg,              AF::ToV4(AF::BG_INPUT));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarBg,          AF::ToV4(AF::Alpha(AF::BG_PANEL2,0.9f)));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab,        AF::ToV4(AF::Alpha(AF::AMBER,0.65f)));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, AF::ToV4(AF::Alpha(AF::AMBER,0.90f)));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive,  AF::ToV4(AF::AMBER));
        ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize,  sbSz); 
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,  {0.f,0.f});
        ImGui::SetWindowFontScale(1.15f);

        ImGui::BeginChild("##probwrap", {iw, ih}, ImGuiChildFlags_None,
                          ImGuiWindowFlags_AlwaysVerticalScrollbar
                          | ImGuiWindowFlags_NoMove);

        ImGui::PushStyleColor(ImGuiCol_FrameBg,        ImVec4(0,0,0,0));
        ImGui::PushStyleColor(ImGuiCol_Text,           AF::ToV4(AF::TXT_BRIGHT));
        ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, AF::ToV4(AF::Alpha(AF::AMBER,0.3f)));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {6.f,6.f});

        float wrapW = iw - sbSz - 2.f;
        ImGui::InputTextMultiline("##problem",
            m_problemBuf, sizeof(m_problemBuf),
            {wrapW, ih},
            ImGuiInputTextFlags_NoHorizontalScroll);

        ImGui::PopStyleColor(3);
        ImGui::PopStyleVar();
        ImGui::EndChild();

        ImGui::SetWindowFontScale(1.f);
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(5);

        if(m_problemBuf[0]==0)
            dl->AddText({ix+8,iy+8}, AF::TXT_DIM, "Paste your problem statement here...");

        float btnY = pos.y + sz.y - 38;
        float btnW = sz.x * 0.55f - 14.f;
        float clrW = sz.x * 0.45f - 18.f;

        DrawForgeButton(dl, {ix,btnY}, {btnW,30}, "[!] FORGE ANALYSIS", AF::AMBER, m_time);
        if (ImGui::IsItemClicked()) {
            if (m_problemBuf[0] != 0) {
                m_wasForgeClicked   = true;
                m_analysisRunning   = true;
                m_analysisProgress  = 0.f;
                printf("[UI] FORGE button clicked (problem has %zu chars)\n", string(m_problemBuf).size());
            } else {
                printf("[UI] FORGE clicked but problem buffer empty\n");
            }
        }

        {
            ImVec2 clrPos = {ix+btnW+8, btnY};
            ImVec2 clrSz  = {clrW, 30};
            ImVec2 clrP2  = {clrPos.x+clrSz.x, clrPos.y+clrSz.y};
            bool   clrHov = ImGui::IsMouseHoveringRect(clrPos, clrP2);
            float  pulse  = AF::Pulse(m_time,  1.2f);
            float  glow   = clrHov ? (0.85f+0.15f*pulse) : (0.45f+0.1f*pulse);

            if(clrHov)
                dl->AddRectFilled({clrPos.x-3,clrPos.y-3},{clrP2.x+3,clrP2.y+3},
                                  AF::Alpha(AF::RED,0.2f), 8.f);
            dl->AddRectFilled(clrPos, clrP2, AF::Alpha(AF::RED,0.12f+0.05f*clrHov), 6.f);
            dl->AddRect(clrPos, clrP2, AF::Alpha(AF::RED,glow), 6.f, 0, clrHov?2.f:1.3f);
            dl->AddLine({clrPos.x+6,clrPos.y+1},{clrP2.x-6,clrPos.y+1},
                        AF::Alpha(AF::RED,0.4f), 1.f);
            if(clrHov)
                for(float sy=clrPos.y+4; sy<clrP2.y; sy+=4.f)
                    dl->AddLine({clrPos.x+2,sy},{clrP2.x-2,sy},
                                AF::Alpha(AF::RED,0.06f), 1.f);
            ImVec2 clrTsz = ImGui::CalcTextSize("[X] CLEAR");
            dl->AddText({clrPos.x+(clrSz.x-clrTsz.x)*.5f,
                         clrPos.y+(clrSz.y-clrTsz.y)*.5f},
                        AF::Alpha(AF::RED, clrHov?1.f:0.85f), "[X] CLEAR");

            ImGui::SetCursorScreenPos(clrPos);
            ImGui::InvisibleButton("##btnclear", clrSz);
            if(ImGui::IsItemClicked()){
                memset(m_problemBuf, 0, sizeof(m_problemBuf));
                m_analysisRunning  = false;
                m_analysisProgress = 0.f;
            }
        }

        if(m_analysisRunning){
            if (m_analysisProgress < 0.85f)
                m_analysisProgress = min(0.85f, m_analysisProgress + dt*0.08f);
            float bx=pos.x+2, by=pos.y+sz.y-4, bw=sz.x-4;
            dl->AddRectFilled({bx,by},{bx+bw,by+3}, AF::Alpha(AF::BORDER,0.5f));
            dl->AddRectFilled({bx,by},{bx+bw*m_analysisProgress,by+3}, AF::AMBER);
        }
    }

    void DrawSimilarityPanel(ImDrawList* dl, ImVec2 pos, ImVec2 sz, float dt){
        m_scanSim.Update(dt, sz.y);
        Panel::Begin(dl, pos, sz, "LEETCODE SIMILARITY", AF::CYAN, m_time,
                     true, &m_scanSim);
        float cx=pos.x+10.f, cy=pos.y+34.f, rw=sz.x-20.f;
        if (m_similarities.empty()) {
            dl->AddText({cx, cy}, AF::TXT_DIM,
                 "Paste a problem above and click FORGE ANALYSIS to see similarity index.");
            return;
        }
        float rowH=(sz.y-42.f)/(float)m_similarities.size();
        const float badgeW=52.f, numOff=57.f, numW=40.f, titOff=97.f;
        const float pctW=32.f, barW=76.f;
        const float barOff=rw-barW-pctW-4.f;
        const float titMaxW=barOff-titOff-6.f;
        for(int i=0;i<(int)m_similarities.size();i++){
            auto & s=m_similarities[i]; float ry=cy+i*rowH;
            if(i%2==0) dl->AddRectFilled({cx,ry},{cx+rw,ry+rowH-2},AF::Alpha(AF::BG_PANEL2,0.6f),2.f);
            ImU32 dCol=(s.difficulty=="Easy")?AF::GREEN:(s.difficulty=="Medium")?AF::YELLOW:AF::RED;
            float by1=ry+4.f, by2=ry+rowH-6.f;
            dl->AddRectFilled({cx+2,by1},{cx+2+badgeW,by2},AF::Alpha(dCol,0.15f),3.f);
            dl->AddRect({cx+2,by1},{cx+2+badgeW,by2},AF::Alpha(dCol,0.50f),3.f,0,1.f);
            ImVec2 dsz=ImGui::CalcTextSize(s.difficulty.c_str());
            dl->AddText({cx+2+(badgeW-dsz.x)*.5f,ry+(rowH-dsz.y)*.5f},dCol,s.difficulty.c_str());
            dl->PushClipRect({cx+numOff,ry},{cx+numOff+numW,ry+rowH},true);
            dl->AddText({cx+numOff,ry+4},AF::TXT_DIM,s.number.c_str());
            dl->PopClipRect();
            dl->PushClipRect({cx+titOff,ry},{cx+titOff+titMaxW,ry+rowH},true);
            dl->AddText({cx+titOff,ry+4},AF::TXT_BRIGHT,s.title.c_str());
            dl->PopClipRect();
            float absBarX=cx+barOff, barH2=8.f, barY=ry+(rowH-barH2)*.5f;
            dl->AddRectFilled({absBarX,barY},{absBarX+barW,barY+barH2},AF::Alpha(AF::BORDER,0.6f),2.f);
            ImU32 barCol=s.similarity>0.75f?AF::RED:s.similarity>0.5f?AF::AMBER:AF::GREEN;
            float animW=barW*s.similarity*(0.95f+0.05f*sinf(m_time*1.5f+i));
            dl->AddRectFilled({absBarX,barY},{absBarX+animW,barY+barH2},barCol,2.f);
            char pct[8]; snprintf(pct,sizeof(pct), "%.0f%%",s.similarity*100.f);
            float pctX=absBarX+barW+4.f;
            dl->PushClipRect({pctX,ry},{cx+rw,ry+rowH},true);
            dl->AddText({pctX,barY-1.f},AF::Alpha(barCol,0.9f),pct);
            dl->PopClipRect();
        }
    }

    void DrawEdgeCasePanel(ImDrawList* dl, ImVec2 pos, ImVec2 sz, float dt){
        m_scanEdge.Update(dt, sz.y);
        Panel::Begin(dl, pos, sz, "PREDICTED EDGE CASES", AF::RED, m_time,
                     true, &m_scanEdge);
        float cx=pos.x+10.f, cy=pos.y+34.f, rw=sz.x-20.f;
        if (m_edgeCases.empty()) {
            dl->AddText({cx, cy}, AF::TXT_DIM,
                 "Ask a query (e.g. edge cases) and click ASK to populate.");
            return;
        }
        float rowH=max(1.f,(sz.y-42.f)/(float)m_edgeCases.size());
        const float badgeW=36.f, exW=min(rw*0.38f,150.f);
        const float descMaxW=rw-exW-badgeW-20.f;
        const float exX=cx+14.f+descMaxW+4.f, badgeX=cx+rw-badgeW;
        for(int i=0;i<(int)m_edgeCases.size();i++){
            auto & e=m_edgeCases[i]; float ry=cy+i*rowH;
            if(i%2==0) dl->AddRectFilled({cx,ry},{cx+rw,ry+rowH-1},AF::Alpha(AF::BG_PANEL2,0.45f),2.f);
            ImU32 mCol=e.critical?AF::RED:AF::TXT_DIM;
            float dotAlpha=e.critical?(0.6f+0.4f*sinf(m_time*3.f+i)):0.35f;
            dl->AddCircleFilled({cx+6.f,ry+rowH*.5f},4.f,AF::Alpha(mCol,dotAlpha),8);
            dl->PushClipRect({cx+14.f,ry},{cx+14.f+descMaxW,ry+rowH},true);
            dl->AddText({cx+16.f,ry+3.f},AF::TXT_BRIGHT,e.description.c_str());
            dl->PopClipRect();
            dl->AddRectFilled({exX-4.f,ry+2.f},{exX+exW,ry+rowH-4.f},AF::Alpha(AF::BG_INPUT,0.85f),3.f);
            dl->PushClipRect({exX,ry},{exX+exW,ry+rowH},true);
            dl->AddText({exX+2.f,ry+4.f},AF::TXT_CYAN,e.example.c_str());
            dl->PopClipRect();
            ImU32 bCol=e.present?AF::GREEN:AF::Alpha(AF::RED,0.80f);
            const char* bTxt=e.present?"YES":"NO";
            float bPulse=e.present?(0.85f+0.15f*sinf(m_time*2.f+i)):0.70f;
            dl->AddRectFilled({badgeX,ry+3.f},{badgeX+badgeW,ry+rowH-3.f},AF::Alpha(bCol,0.18f),3.f);
            dl->AddRect({badgeX,ry+3.f},{badgeX+badgeW,ry+rowH-3.f},AF::Alpha(bCol,bPulse),3.f,0,1.2f);
            ImVec2 tsz=ImGui::CalcTextSize(bTxt);
            dl->AddText({badgeX+(badgeW-tsz.x)*.5f,ry+(rowH-tsz.y)*.5f},AF::Alpha(bCol,bPulse),bTxt);
            if(i<(int)m_edgeCases.size()-1)
                dl->AddLine({cx,ry+rowH-1.f},{cx+rw,ry+rowH-1.f},AF::Alpha(AF::BORDER,0.45f),0.5f);
        }
    }

    // ═══════════════════════════════════════════════════════════════
    //  FIX: DrawApproachPanel - Show if ANY data exists
    // ═══════════════════════════════════════════════════════════════
    void DrawApproachPanel(ImDrawList* dl, ImVec2 pos, ImVec2 sz, float dt, bool isOptimized){
        ScanLine & sc=isOptimized?m_scanOpt:m_scanBrute;
        sc.Update(dt,sz.y);
        ImU32 acol=isOptimized?AF::GREEN:AF::RED;
        const char* title=isOptimized?"OPTIMIZED APPROACH":"BRUTE FORCE";
        Panel::Begin(dl,pos,sz,title,acol,m_time,true, &sc);
        const string & code=isOptimized?m_optimized:m_bruteForce;
        bool hasHint = isOptimized ? (!m_hintOptDS.empty()||!m_hintOptTime.empty()||!m_hintOptNudge.empty())
                                    : (!m_hintBruteDS.empty()||!m_hintBruteTime.empty()||!m_hintBruteNudge.empty());
        
        // FIX: Show panel if ANY content exists (code OR hints OR complexity)
        string complexity = isOptimized ? m_optimalComplexity : m_bruteComplexity;
        bool hasComplexity = !complexity.empty() && complexity != "—";
        
        if (code.empty() && !hasHint && !hasComplexity) {
            float cx=pos.x+10, cy=pos.y+40;
            dl->AddText({cx, cy}, AF::TXT_DIM,
                 "Ask a query (e.g. brute approach, optimal solution, hint) and click FORGE.");
            return;
        }
        
        string displayContent = code;
        if (displayContent.empty() && hasHint) {
            if (isOptimized) {
                if (!m_hintOptDS.empty())   displayContent += "# Data structures:\n" + m_hintOptDS + "\n\n";
                if (!m_hintOptTime.empty()) displayContent += "# Time hint:\n" + m_hintOptTime + "\n\n";
                if (!m_hintOptNudge.empty()) displayContent += "# Nudge:\n" + m_hintOptNudge;
            } else {
                if (!m_hintBruteDS.empty())   displayContent += "# Data structures:\n" + m_hintBruteDS + "\n\n";
                if (!m_hintBruteTime.empty()) displayContent += "# Time hint:\n" + m_hintBruteTime + "\n\n";
                if (!m_hintBruteNudge.empty()) displayContent += "# Nudge:\n" + m_hintBruteNudge;
            }
        }
        float cx=pos.x+10, cy=pos.y+34, cw=sz.x-20, ch=sz.y-42-26.f;
        float gutW2=30.f, sbSzAp=10.f;
        dl->AddRectFilled({cx,cy},{cx+gutW2,cy+ch},AF::Alpha(AF::BG_PANEL2,0.95f));
        dl->AddLine({cx+gutW2,cy},{cx+gutW2,cy+ch},AF::Alpha(acol,0.25f),1.f);
        dl->AddRectFilled({cx+gutW2,cy},{cx+cw,cy+ch},AF::BG_INPUT);
        dl->AddRect({cx,cy},{cx+cw,cy+ch},AF::Alpha(acol,0.28f),2.f,0,1.f);
        ImGui::SetCursorScreenPos({cx+gutW2,cy});
        ImGui::PushStyleColor(ImGuiCol_ChildBg,              AF::ToV4(AF::BG_INPUT));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarBg,          AF::ToV4(AF::Alpha(AF::BG_PANEL2,0.9f)));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab,        AF::ToV4(AF::Alpha(acol,0.60f)));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, AF::ToV4(AF::Alpha(acol,0.88f)));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive,  AF::ToV4(acol));
        ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize,  sbSzAp);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,  {0.f,0.f});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,    {0.f,0.f});
        string apprId=string("##appr")+(isOptimized?"opt":"brute");
        ImGui::BeginChild(apprId.c_str(),{cw-gutW2,ch},ImGuiChildFlags_None,
            ImGuiWindowFlags_HorizontalScrollbar|ImGuiWindowFlags_AlwaysVerticalScrollbar
            |ImGuiWindowFlags_AlwaysHorizontalScrollbar|ImGuiWindowFlags_NoMove);
        float apSY=ImGui::GetScrollY(), apSX=ImGui::GetScrollX(), lineH2=17.f;
        ImDrawList* apl=ImGui::GetWindowDrawList();
        ImVec2 awp=ImGui::GetWindowPos();
        {
            int first=(int)(apSY/lineH2);
            float top=cy-fmodf(apSY,lineH2);
            int vis=(int)(ch/lineH2)+2;
            for(int gi=0;gi<vis;gi++){
                float gy=top+gi*lineH2;
                if(gy >=cy && gy <cy+ch-sbSzAp){
                    char buf[8]; snprintf(buf,sizeof(buf), "%2d",first+gi+1);
                    dl->AddText({cx+3,gy+2},AF::TXT_DIM,buf);
                }
            }
        }
        vector<pair<string,ImU32>> apLines;
        float maxApW=cw-gutW2-sbSzAp;
        {
            string rem=displayContent;
            while(!rem.empty()){
                size_t nl=rem.find('\n');
                string ln=(nl==string::npos)?rem:rem.substr(0,nl);
                rem=(nl==string::npos)?"":rem.substr(nl+1);
                ImU32 col=AF::TXT_BRIGHT;
                if(ln.rfind("#",0)==0) col=AF::CYAN_DIM;
                else if(ln.rfind("def",0)==0||ln.rfind("class",0)==0) col=AF::TXT_AMBER;
                else if(ln.find("return")==0||ln.find("    return")==0) col=AF::Alpha(AF::GREEN,0.9f);
                else if(ln.find("for")==0||ln.find("    for")==0||
                        ln.find("if")==0||ln.find("    if")==0||
                        ln.find("elif")==0||ln.find("    elif")==0) col=AF::Alpha(AF::CYAN,0.85f);
                apLines.push_back({ln,col});
                float w=ImGui::CalcTextSize(ln.c_str()).x+16.f;
                if(w>maxApW) maxApW=w;
            }
        }
        for(int li=0;li<(int)apLines.size();li++){
            float ly=li*lineH2;
            ImGui::SetCursorPos({0.f,ly});
            ImGui::Dummy({maxApW,lineH2});
            float sy=awp.y+ly-apSY;
            if(sy+lineH2 >=cy && sy<=cy+ch && !apLines[li].first.empty())
                apl->AddText({awp.x+4.f-apSX,sy+2.f},apLines[li].second,apLines[li].first.c_str());
        }
        ImGui::SetCursorPos({maxApW,(float)apLines.size()*lineH2+4.f});
        ImGui::Dummy({1.f,1.f});
        ImGui::EndChild();
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor(5);
        float bdY=pos.y+sz.y-22;
        const char* cmplx = isOptimized ? (m_optimalComplexity.empty() ? "—" : m_optimalComplexity.c_str())
                                        : (m_bruteComplexity.empty() ? "—" : m_bruteComplexity.c_str());
        dl->AddRectFilled({cx,bdY-2},{cx+cw,bdY+18},AF::Alpha(acol,0.08f));
        dl->AddLine({cx,bdY-2},{cx+cw,bdY-2},AF::Alpha(acol,0.3f),1.f);
        ImVec2 csz=ImGui::CalcTextSize(cmplx);
        dl->AddText({cx+(cw-csz.x)*.5f,bdY+1},AF::Alpha(acol,0.9f),cmplx);
    }

    void DrawCodeEditorPanel(ImDrawList* dl, ImVec2 pos, ImVec2 sz, float dt){
        m_scanCode.Update(dt, sz.y);
         float editorH=sz.y*0.65f, toolH=sz.y-editorH-6.f;

        Panel::Begin(dl, pos, {sz.x,editorH}, "CODE WORKSPACE",
                     AF::PURPLE, m_time, true, &m_scanCode);

        struct TabInfo { const char* name; bool editable; ImU32 accent; const char* badge; };
        TabInfo tabs[3]={
            { "solution.py", false, AF::CYAN,   "[R]"},
            { "brute.py",    false, AF::RED,    "[R]"},
            { "notes.md",    true,  AF::AMBER,  "[W]"},
        };

        float tx=pos.x+10, ty=pos.y+30, tabW=124.f, tabH=24.f;
        for(int i=0;i<3;i++){
            float tbx=tx+i*(tabW+3);
            bool sel=(m_selectedTab==i);
            ImU32 ac=tabs[i].accent;
            dl->AddRectFilled({tbx,ty},{tbx+tabW,ty+tabH},
                sel?AF::Alpha(ac,0.20f):AF::Alpha(AF::BG_INPUT,0.5f),4.f);
            dl->AddRect({tbx,ty},{tbx+tabW,ty+tabH},
                AF::Alpha(ac,sel?0.9f:0.22f),4.f,0,sel?1.8f:0.8f);
            if(sel) dl->AddRectFilled({tbx+4,ty+tabH-2},{tbx+tabW-4,ty+tabH},ac);
            ImVec2 bsz=ImGui::CalcTextSize(tabs[i].badge);
            float  badgeXt=tbx+tabW-bsz.x-6.f;
            dl->AddText({badgeXt,ty+(tabH-bsz.y)*.5f},
                tabs[i].editable?AF::Alpha(AF::GREEN,0.7f):AF::Alpha(AF::RED,0.7f),
                tabs[i].badge);
            dl->PushClipRect({tbx+8.f,ty},{badgeXt-4.f,ty+tabH},true);
            ImVec2 tsz2=ImGui::CalcTextSize(tabs[i].name);
            dl->AddText({tbx+8.f,ty+(tabH-tsz2.y)*.5f}, sel?ac:AF::TXT_DIM, tabs[i].name);
            dl->PopClipRect();
            ImGui::SetCursorScreenPos({tbx,ty});
            ImGui::InvisibleButton(("##tab"+to_string(i)).c_str(),{tabW,tabH});
            if(ImGui::IsItemClicked()) m_selectedTab=i;
        }

        float bdX=tx+3*(tabW+3)+8, bdW=84.f;
        const char* modeTxt=tabs[m_selectedTab].editable?"EDITABLE":"READ-ONLY";
        ImU32 modeCol=tabs[m_selectedTab].editable?AF::GREEN:AF::RED;
        dl->AddRectFilled({bdX,ty},{bdX+bdW,ty+tabH},AF::Alpha(modeCol,0.12f),4.f);
        dl->AddRect({bdX,ty},{bdX+bdW,ty+tabH},AF::Alpha(modeCol,0.50f),4.f,0,1.f);
        ImVec2 msz=ImGui::CalcTextSize(modeTxt);
        dl->AddText({bdX+(bdW-msz.x)*.5f,ty+(tabH-msz.y)*.5f},modeCol,modeTxt);

        float ey=ty+tabH+5, ex=pos.x+10, ew=sz.x-20;
        float eh=pos.y+editorH-ey-34;
        float gutW=36.f;
        ImU32 curAc=tabs[m_selectedTab].accent;
        float sbSzEd=10.f, edInW=ew-gutW, lhEd=18.f;

        dl->AddRectFilled({ex,ey},{ex+gutW,ey+eh},AF::Alpha(AF::BG_PANEL2,0.95f));
        dl->AddLine({ex+gutW,ey},{ex+gutW,ey+eh},AF::Alpha(curAc,0.25f),1.f);
        dl->AddRectFilled({ex+gutW,ey},{ex+ew,ey+eh},AF::BG_INPUT);
        dl->AddRect({ex,ey},{ex+ew,ey+eh},AF::Alpha(curAc,0.30f),0.f,0,1.f);

        ImGui::SetCursorScreenPos({ex+gutW,ey});
        ImGui::PushStyleColor(ImGuiCol_ChildBg,              AF::ToV4(AF::BG_INPUT));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarBg,          AF::ToV4(AF::Alpha(AF::BG_PANEL2,0.9f)));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab,        AF::ToV4(AF::Alpha(curAc,0.60f)));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, AF::ToV4(AF::Alpha(curAc,0.88f)));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive,  AF::ToV4(curAc));
        ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, sbSzEd);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.f,0.f});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,   {0.f,0.f});
        ImGui::SetWindowFontScale(1.12f);

        string edChildId="##edchild"+to_string(m_selectedTab);
        ImGui::BeginChild(edChildId.c_str(),{edInW,eh},ImGuiChildFlags_None,
            ImGuiWindowFlags_HorizontalScrollbar|ImGuiWindowFlags_AlwaysVerticalScrollbar
            |ImGuiWindowFlags_AlwaysHorizontalScrollbar|ImGuiWindowFlags_NoMove);

        float edSY=ImGui::GetScrollY(), edSX=ImGui::GetScrollX();
        ImDrawList* edl=ImGui::GetWindowDrawList();
        ImVec2 ewp=ImGui::GetWindowPos();

        {
            int firstLn=(int)(edSY/lhEd);
            float base=ey-fmodf(edSY,lhEd);
            for(int gi=0;gi<(int)(eh/lhEd)+2;gi++){
                float gy=base+gi*lhEd;
                if(gy >=ey && gy<ey+eh-sbSzEd){
                    char b[8]; snprintf(b,sizeof(b), "%3d",firstLn+gi+1);
                    dl->AddText({ex+2,gy+3},AF::TXT_DIM,b);
                }
            }
        }

        vector<string> edLines;
        {
            const char* p=m_tabBuf[m_selectedTab];
            while(*p){
                const char* e=p;
                while(*e && *e!='\n') e++;
                edLines.push_back(string(p,e));
                p=(*e=='\n')?e+1:e;
            }
            if(edLines.empty()) edLines.push_back("");
        }

        float maxEdW=edInW-sbSzEd;
        for(auto & ln:edLines){
            float w=ImGui::CalcTextSize(ln.c_str()).x+20.f;
            if(w>maxEdW) maxEdW=w;
        }

        if(tabs[m_selectedTab].editable){
            const float fontLH=ImGui::GetTextLineHeight();
            for(int li=0;li<(int)edLines.size();li++){
                float ly=li*fontLH;
                ImGui::SetCursorPos({0.f,ly});
                ImGui::Dummy({maxEdW,fontLH});
                float sy=ewp.y+ly-edSY;
                if(sy+fontLH >=ey && sy<=ey+eh){
                    auto & ln=edLines[li];
                    ImU32 tc=AF::TXT_BRIGHT;
                    if(!ln.empty()){
                        if(ln.rfind("#",0)==0||ln.rfind("##",0)==0||ln.rfind("###",0)==0) tc=AF::AMBER;
                        else if(ln.rfind("-",0)==0||ln.rfind("*",0)==0) tc=AF::CYAN;
                        else if(ln.rfind("//",0)==0) tc=AF::TXT_DIM;
                    }
                    if(!ln.empty()) edl->AddText({ewp.x+6.f-edSX,sy},tc,ln.c_str());
                }
            }
            ImGui::SetCursorPos({maxEdW,(float)edLines.size()*fontLH+4.f});
            ImGui::Dummy({1.f,1.f});
            ImGui::SetCursorPos({0.f,0.f});
            ImGui::PushStyleColor(ImGuiCol_FrameBg,        ImVec4(0,0,0,0));
            ImGui::PushStyleColor(ImGuiCol_Text,           ImVec4(0,0,0,0));
            ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, AF::ToV4(AF::Alpha(curAc,0.35f)));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{0.f,0.f});
            bool notesChanged = ImGui::InputTextMultiline(
                ("##tabcontent"+to_string(m_selectedTab)).c_str(),
                m_tabBuf[m_selectedTab], sizeof(m_tabBuf[0]),
                {maxEdW,(float)edLines.size()*fontLH},
                ImGuiInputTextFlags_AllowTabInput);
            ImGui::PopStyleColor(3);
            ImGui::PopStyleVar();
            if (notesChanged && m_selectedTab == 2) {
                m_notesDirty    = true;
                m_notesSaveTimer = 3.0f;
            }
        } else {
            const float fontLH=ImGui::GetTextLineHeight();
            for(int li=0;li<(int)edLines.size();li++){
                float ly=li*fontLH;
                ImGui::SetCursorPos({0.f,ly});
                ImGui::Dummy({maxEdW,fontLH});
                float sy=ewp.y+ly-edSY;
                if(sy+fontLH >=ey && sy<=ey+eh){
                    auto & ln=edLines[li];
                    ImU32 tc=AF::TXT_BRIGHT;
                    if(!ln.empty()){
                        if(ln.rfind("#",0)==0)                             tc=AF::CYAN_DIM;
                        else if(ln.rfind("from",0)==0||ln.rfind("import",0)==0) tc=AF::Alpha(AF::PURPLE,0.9f);
                        else if(ln.rfind("class",0)==0)                   tc=AF::AMBER;
                        else if(ln.rfind("def",0)==0||ln.find("    def")==0) tc=AF::TXT_AMBER;
                        else if(ln.find("return")<ln.size())               tc=AF::Alpha(AF::GREEN,0.85f);
                    }
                    if(!ln.empty()) edl->AddText({ewp.x+6.f-edSX,sy},tc,ln.c_str());
                }
            }
            ImGui::SetCursorPos({maxEdW,(float)edLines.size()*fontLH+4.f});
            ImGui::Dummy({1.f,1.f});
        }
 
        ImGui::EndChild();
        ImGui::SetWindowFontScale(1.f);
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor(5);

        float abY=pos.y+editorH-32;
        dl->AddRectFilled({pos.x,abY},{pos.x+sz.x,pos.y+editorH},AF::Alpha(AF::BG_PANEL2,0.97f));
        dl->AddLine({pos.x,abY},{pos.x+sz.x,abY},AF::Alpha(curAc,0.4f),1.f);
        float bx2=pos.x+10;
        struct Btn2{const char* label; ImU32 col;};
        Btn2 btns2[]={{">] RUN",AF::GREEN},{"[!] SUBMIT",AF::AMBER},
                      {"[~] RESET",AF::RED},{"[v] EXPORT",AF::CYAN}};
        for(auto & b:btns2){ DrawForgeButton(dl,{bx2,abY+4},{88,22},b.label,b.col,m_time); bx2+=94; }
        int lineCount=0;
        for(char* c=m_tabBuf[m_selectedTab];*c;c++) if(*c=='\n') lineCount++;
         char stBuf[48];
        snprintf(stBuf,sizeof(stBuf), "LINES: %d  |  Python 3  |  UTF-8",lineCount+1);
        ImVec2 stsz=ImGui::CalcTextSize(stBuf);
        dl->AddText({pos.x+sz.x-stsz.x-12,abY+8},AF::TXT_DIM,stBuf);

        float tp_y=pos.y+editorH+6.f;
        DrawToolPanel(dl,{pos.x,tp_y},{sz.x,toolH},dt);
    }

    void DrawToolPanel(ImDrawList* dl, ImVec2 pos, ImVec2 sz, float dt) {
        m_scanTool.Update(dt,sz.y);
        if(m_testRunning){m_testProgress+=dt*0.4f; if(m_testProgress>=1.f){m_testRunning=false;m_testProgress=1.f;}}
        if(m_debugRunning){m_debugProgress+=dt*0.55f; if(m_debugProgress>=1.f){m_debugRunning=false;m_debugProgress=1.f;}}
        if(m_cmpRunning){m_cmpProgress+=dt*0.5f; if(m_cmpProgress>=1.f){m_cmpRunning=false;m_cmpProgress=1.f;}}

        if (m_notesDirty) {
            m_notesSaveTimer -= dt;
            if (m_notesSaveTimer <= 0.f && m_bridge) {
                m_bridge->saveNote(m_tabBuf[2]);
                m_notesDirty    = false;
                m_notesSaveTimer = 0.f;
            }
        }

        {
            float qx = pos.x+10, qy = pos.y+2;
            float qw  = sz.x - 20 - 100.f, qh = 24.f;

            dl->AddRectFilled({qx,qy},{qx+qw+100.f,qy+qh+2},AF::Alpha(AF::BG_PANEL2,0.95f),4.f);
            dl->AddRect({qx,qy},{qx+qw,qy+qh},AF::Alpha(AF::CYAN,0.35f),4.f,0,1.f);

            ImGui::SetCursorScreenPos({qx+4, qy+4});
            ImGui::PushStyleColor(ImGuiCol_FrameBg,        ImVec4(0,0,0,0));
            ImGui::PushStyleColor(ImGuiCol_Text,           AF::ToV4(AF::TXT_BRIGHT));
            ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, AF::ToV4(AF::Alpha(AF::CYAN,0.3f)));
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{3.f,2.f});
            ImGui::SetNextItemWidth(qw - 8);
            bool enterPressed = ImGui::InputText("##queryinput", m_queryBuf, sizeof(m_queryBuf),
                ImGuiInputTextFlags_EnterReturnsTrue);
            ImGui::PopStyleColor(3); ImGui::PopStyleVar();

            if (m_queryBuf[0] == 0)
                 dl->AddText({qx+6, qy+5}, AF::TXT_DIM,
                     "Ask: 'give a hint' / 'solve this' / 'explain' / 'edge cases'...");

            float abx = qx+qw+4, abw = 92.f;
            DrawForgeButton(dl, {abx, qy}, {abw, qh}, "[?] ASK", AF::CYAN, m_time);
            ImGui::SetCursorScreenPos({abx, qy});
            ImGui::InvisibleButton("##btnask", {abw, qh});
            bool askClicked = ImGui::IsItemClicked();

            if ((enterPressed || askClicked) && m_queryBuf[0] != 0 && !m_backendLoading) {
                m_pendingQuery = string(m_queryBuf);
                m_hasQuery     = true;
                memset(m_queryBuf, 0, sizeof(m_queryBuf));
                m_analysisRunning  = true;
                m_analysisProgress = 0.f;
            }

            if (!m_errorMsg.empty()) {
                dl->AddText({qx, qy+qh+2}, AF::Alpha(AF::RED, 0.9f), m_errorMsg.c_str());
            } else if (!m_statusMsg.empty() && m_backendLoading) {
                dl->AddText({qx, qy+qh+2}, AF::Alpha(AF::CYAN, 0.75f), m_statusMsg.c_str());
            }
        }

        Panel::Begin(dl,pos,sz, "[+] TEST GENERATOR  //  FROM PROBLEM STATEMENT",
                     AF::GREEN,m_time,true, &m_scanTool);

        float cy=pos.y+30, cx=pos.x+10, cw=sz.x-20, ch=sz.y-30-8;
        float lw=cw*0.32f;
        dl->AddRectFilled({cx,cy},{cx+lw,cy+ch},AF::Alpha(AF::BG_INPUT,0.75f),4.f);
        dl->AddRect({cx,cy},{cx+lw,cy+ch},AF::Alpha(AF::GREEN,0.28f),4.f,0,1.2f);
        dl->AddRectFilled({cx,cy},{cx+lw,cy+22},AF::Alpha(AF::GREEN,0.14f));
        dl->AddLine({cx,cy+22},{cx+lw,cy+22},AF::Alpha(AF::GREEN,0.35f),1.f);
        dl->AddText({cx+8,cy+5},AF::GREEN, "SOURCE: PROBLEM STATEMENT");

        float pvH=ch-58.f;
        ImGui::SetCursorScreenPos({cx+4,cy+24});
        ImGui::PushStyleColor(ImGuiCol_ChildBg,              ImVec4(0,0,0,0));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarBg,          AF::ToV4(AF::Alpha(AF::BG_PANEL2,0.9f)));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab,        AF::ToV4(AF::Alpha(AF::GREEN,0.55f)));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, AF::ToV4(AF::Alpha(AF::GREEN,0.85f)));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive,  AF::ToV4(AF::GREEN));
        ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize,8.f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{4.f,4.f});
        ImGui::BeginChild("##pvchild",{lw-8,pvH},ImGuiChildFlags_None,ImGuiWindowFlags_NoMove);
        ImGui::PushStyleColor(ImGuiCol_FrameBg,ImVec4(0,0,0,0));
        ImGui::PushStyleColor(ImGuiCol_Text,AF::ToV4(AF::TXT_MID));
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{3.f,3.f});
        char previewBuf[2048]; strncpy(previewBuf,m_problemBuf,sizeof(previewBuf)-1);
        ImGui::InputTextMultiline("##probpreview",previewBuf,sizeof(previewBuf),{-1.f,-1.f},
                                  ImGuiInputTextFlags_ReadOnly);
        ImGui::PopStyleColor(2); ImGui::PopStyleVar();
        ImGui::EndChild();
        ImGui::PopStyleVar(2); ImGui::PopStyleColor(5);

        if(m_problemBuf[0]==0)
            dl->AddText({cx+12,cy+32},AF::Alpha(AF::TXT_DIM,0.6f),
                         "No problem statement yet.\nPaste one in the\nPROBLEM STATEMENT panel.");

        float gby=cy+ch-34;
        DrawForgeButton(dl,{cx+6,gby},{lw-12,28}, "[!] GENERATE FROM STATEMENT",AF::GREEN,m_time);
        ImGui::SetCursorScreenPos({cx+6,gby});
        ImGui::InvisibleButton("##gentest",{lw-12,28});
        if(ImGui::IsItemClicked()){m_testRunning=true;m_testProgress=0.f;}

        if(m_testRunning||m_testProgress>0.f){
            float pctW2=(lw-12)*m_testProgress;
            dl->AddRectFilled({cx+6,gby-6},{cx+lw-6,gby-2},AF::Alpha(AF::BORDER,0.5f),2.f);
            dl->AddRectFilled({cx+6,gby-6},{cx+6+pctW2,gby-2},AF::GREEN,2.f);
            if(m_testRunning){char pb[12];snprintf(pb,sizeof(pb), "%.0f%%",m_testProgress*100);dl->AddText({cx+lw*.5f-12,gby-18},AF::GREEN,pb);}
        }

        float rx=cx+lw+8, rw=cw-lw-8;
        dl->AddRectFilled({rx,cy},{rx+rw,cy+ch},AF::Alpha(AF::BG_PANEL2,0.65f),4.f);
        dl->AddRect({rx,cy},{rx+rw,cy+ch},AF::Alpha(AF::GREEN,0.28f),4.f,0,1.2f);
        float col0=rx+8,col1=rx+rw*0.38f,col2=rx+rw*0.68f,col3=rx+rw*0.83f;
        dl->AddRectFilled({rx,cy},{rx+rw,cy+24},AF::Alpha(AF::GREEN,0.16f));
        dl->AddLine({rx,cy+24},{rx+rw,cy+24},AF::Alpha(AF::GREEN,0.4f),1.f);
        dl->AddText({col0,cy+5},AF::GREEN, "INPUT");
        dl->AddText({col1,cy+5},AF::GREEN, "EXPECTED OUTPUT");
        dl->AddText({col2,cy+5},AF::GREEN, "TYPE");
        dl->AddText({col3,cy+5},AF::GREEN, "STATUS");
        float rh2=min(22.f,(ch-32.f)/max(1,(int)m_generatedTests.size()));
        for(int i=0;i<(int)m_generatedTests.size();i++){
            float ry2=cy+26+i*rh2; if(ry2+rh2>cy+ch-4) break;
            auto & tc=m_generatedTests[i];
            if(i%2==0) dl->AddRectFilled({rx,ry2},{rx+rw,ry2+rh2},AF::Alpha(AF::BG_PANEL,0.45f));
            dl->PushClipRect({col0,ry2},{col1-4,ry2+rh2},true); dl->AddText({col0,ry2+3},AF::TXT_BRIGHT,tc.input.c_str()); dl->PopClipRect();
            dl->PushClipRect({col1,ry2},{col2-4,ry2+rh2},true); dl->AddText({col1,ry2+3},AF::CYAN,tc.expected.c_str()); dl->PopClipRect();
            dl->PushClipRect({col2,ry2},{col3-4,ry2+rh2},true); dl->AddText({col2,ry2+3},AF::Alpha(AF::AMBER,0.8f),tc.type.c_str()); dl->PopClipRect();
            dl->AddRectFilled({col3,ry2+2},{col3+46,ry2+rh2-2},AF::Alpha(tc.col,0.15f),3.f);
            dl->AddRect({col3,ry2+2},{col3+46,ry2+rh2-2},AF::Alpha(tc.col,0.55f),3.f,0,1.f);
            ImVec2 ssz=ImGui::CalcTextSize(tc.status.c_str());
            dl->AddText({col3+(46-ssz.x)*.5f,ry2+(rh2-ssz.y)*.5f},tc.col,tc.status.c_str());
            if(i<(int)m_generatedTests.size()-1) dl->AddLine({rx,ry2+rh2},{rx+rw,ry2+rh2},AF::Alpha(AF::BORDER,0.4f),0.5f);
        }
        if(m_generatedTests.empty()){
            const char* hint="Paste a problem statement, then click [!] GENERATE FROM STATEMENT";
            ImVec2 hsz=ImGui::CalcTextSize(hint);
            dl->AddText({rx+(rw-hsz.x)*.5f,cy+ch*.45f},AF::Alpha(AF::TXT_DIM,0.7f),hint);
        }
        char cntBuf[32]; snprintf(cntBuf,sizeof(cntBuf), "%d tests",(int)m_generatedTests.size());
        ImVec2 csz2=ImGui::CalcTextSize(cntBuf);
        dl->AddText({rx+rw-csz2.x-8,cy+5},AF::Alpha(AF::GREEN,0.6f),cntBuf);
    }

    void DrawUniquenessPanel(ImDrawList* dl, ImVec2 pos, ImVec2 sz, float dt){
        m_scanUnique.Update(dt,sz.y);
        Panel::Begin(dl,pos,sz, "UNIQUENESS SCORE",AF::GREEN,m_time,true, &m_scanUnique);
        float cx=pos.x+sz.x*.5f, cy=pos.y+sz.y*.5f+6, r=min(sz.x,sz.y)*.32f;
        ImGui::SetCursorScreenPos({pos.x,pos.y});
        ImGui::InvisibleButton("##uni",{sz.x,sz.y});
        if (m_uniqueness.score <= 0.f) {
            dl->AddText({pos.x+10, pos.y+40}, AF::TXT_DIM,
                 "Ask a query (e.g. solve this) and click FORGE.");
            return;
        }
        m_uniqueness.Draw(dl,{cx,cy},r,m_time);
        const char* verdict=m_uniqueness.score>0.75f?"HIGHLY ORIGINAL":
                            m_uniqueness.score>0.5f ? "MODERATELY UNIQUE": "COMMON PATTERN";
        ImVec2 vsz=ImGui::CalcTextSize(verdict);
        ImU32 vcol=m_uniqueness.score>0.75f?AF::GREEN:m_uniqueness.score>0.5f?AF::AMBER:AF::RED;
        dl->AddText({cx-vsz.x*.5f,pos.y+sz.y-22},vcol,verdict);
    }

    void DrawRadarPanel(ImDrawList* dl, ImVec2 pos, ImVec2 sz, float dt){
        m_scanRadar.Update(dt,sz.y);
        Panel::Begin(dl,pos,sz, "COMPLEXITY RADAR",AF::CYAN,m_time,true, &m_scanRadar);
        float cx=pos.x+sz.x*.5f, cy=pos.y+28+((sz.y-28)*.5f);
        float r=min(sz.x*.38f,(sz.y-60)*.45f);
        if (m_radar.GetAxisCount() == 0) {
            dl->AddText({pos.x+10, cy-8}, AF::TXT_DIM,
                 "Ask a query (e.g. complexity) and click FORGE.");
            return;
        }
        m_radar.Draw(dl,{cx,cy},r,m_time);
    }

    // ═══════════════════════════════════════════════════════════════
    //  FIX: DrawStatsPanel - Check ALL stats, not just time/space
    // ═══════════════════════════════════════════════════════════════
    void DrawStatsPanel(ImDrawList* dl, ImVec2 pos, ImVec2 sz, float dt){
        Panel::Begin(dl,pos,sz, "COMPLEXITY ANALYSIS",AF::AMBER,m_time,false,nullptr);
        float cx=pos.x+10, cy=pos.y+32, rw=sz.x-20;
        
        // FIX: Check ALL stats fields, not just time/space
        bool hasAnyData = !m_liveTime.empty() || !m_liveSpace.empty() || 
                          !m_liveParadigm.empty() || !m_liveRecursion.empty() ||
                          !m_liveStable.empty() || !m_liveInPlace.empty();
                          
        if (!hasAnyData) {
            dl->AddText({cx, cy}, AF::TXT_DIM,
                 "Ask a query (e.g. complexity) and click FORGE.");
            return;
        }
        
        struct Tag{const char* label; const char* value; ImU32 col;};
        Tag tags[]={{"TIME",  m_liveTime.empty()  ? "—" : m_liveTime.c_str(),  AF::AMBER},
                    {"SPACE", m_liveSpace.empty() ? "—" : m_liveSpace.c_str(), AF::CYAN}};
        float tagW=(rw-8)*.5f;
        for(int i=0;i<2;i++){
            float tx=cx+i*(tagW+8), ty=cy, th=min(36.f,sz.y*0.25f);
            dl->AddRectFilled({tx,ty},{tx+tagW,ty+th},AF::Alpha(tags[i].col,0.1f),6.f);
            dl->AddRect({tx,ty},{tx+tagW,ty+th},AF::Alpha(tags[i].col,0.5f),6.f,0,1.5f);
            ImGui::SetWindowFontScale(0.85f);
            dl->AddText(ImGui::GetFont(),ImGui::GetFontSize(),{tx+8,ty+4},tags[i].col,tags[i].label);
            ImGui::SetWindowFontScale(1.3f);
            dl->AddText(ImGui::GetFont(),ImGui::GetFontSize(),{tx+8,ty+th-18},tags[i].col,tags[i].value);
            ImGui::SetWindowFontScale(1.f);
        }
        cy+=min(44.f,sz.y*0.3f);
        struct Stat{const char* key; const char* val; ImU32 col;};
        auto boolCol = [](const string & s) -> ImU32 {
            if (s=="Yes"||s=="yes"||s=="true")  return AF::GREEN;
            if (s=="No" ||s=="no" ||s=="false") return AF::RED;
            return AF::TXT_BRIGHT;
        };
        Stat stats[]={
            {"PARADIGM",  m_liveParadigm.c_str(),  AF::TXT_BRIGHT},
            {"RECURSION", m_liveRecursion.c_str(),  boolCol(m_liveRecursion)},
            {"STABLE",    m_liveStable.c_str(),     boolCol(m_liveStable)},
            {"IN-PLACE",  m_liveInPlace.c_str(),    boolCol(m_liveInPlace)},
        };
        float rowH2=max(14.f,min(22.f,(sz.y-cy+pos.y-8)/(float)(sizeof(stats)/sizeof(stats[0]))));
        for(auto & s:stats){
            if(cy+rowH2 >pos.y+sz.y-4) break;
            dl->AddText({cx,cy+2},AF::TXT_DIM,s.key);
            dl->AddText({cx+100,cy+2},s.col,s.val);
            dl->AddLine({cx,cy+rowH2-1},{cx+rw,cy+rowH2-1},AF::Alpha(AF::BORDER,0.4f),0.5f);
            cy+=rowH2;
        }
    }

    void DrawForgeButton(ImDrawList* dl, ImVec2 pos, ImVec2 sz,
                         const char* label,  ImU32 acol, float time){
        ImVec2 p2={pos.x+sz.x,pos.y+sz.y};
        bool hov=ImGui::IsMouseHoveringRect(pos,p2);
        float pulse=AF::Pulse(time,1.2f);
        float glow=hov?(0.85f+0.15f*pulse):(0.45f+0.1f*pulse);
        if(hov) dl->AddRectFilled({pos.x-3,pos.y-3},{p2.x+3,p2.y+3},AF::Alpha(acol,0.2f),8.f);
        dl->AddRectFilled(pos,p2,AF::Alpha(acol,0.12f+0.05f*hov),6.f);
        dl->AddRect(pos,p2,AF::Alpha(acol,glow),6.f,0,hov?2.f:1.3f);
        dl->AddLine({pos.x+6,pos.y+1},{p2.x-6,pos.y+1},AF::Alpha(acol,0.4f),1.f);
        if(hov) for(float sy=pos.y+4;sy<p2.y;sy+=4.f)
            dl->AddLine({pos.x+2,sy},{p2.x-2,sy},AF::Alpha(acol,0.06f),1.f);
        ImVec2 tsz=ImGui::CalcTextSize(label);
        dl->AddText({pos.x+(sz.x-tsz.x)*.5f,pos.y+(sz.y-tsz.y)*.5f},
                    AF::Alpha(acol,hov?1.f:0.85f),label);
        ImGui::SetCursorScreenPos(pos);
        ImGui::InvisibleButton(label,sz);
    }

    void DrawProficiencyPanel(ImDrawList* dl, ImVec2 pos, ImVec2 sz, float dt){
        m_scanProf.Update(dt,sz.y);
        Panel::Begin(dl,pos,sz, "SKILL MATRIX  //  USER PROFILE",AF::PURPLE,m_time,true, &m_scanProf);
        float cx=pos.x+10.f, cy=pos.y+30.f, pw=sz.x-20.f;
        float dbH=38.f;
        struct DC{const char* label; int solved,total; ImU32 col;};
        DC dc[]={{"EASY",m_diffBreak.easySolved,m_diffBreak.easyTotal,AF::GREEN},
                 {"MEDIUM",m_diffBreak.mediumSolved,m_diffBreak.mediumTotal,AF::AMBER},
                 {"HARD",m_diffBreak.hardSolved,m_diffBreak.hardTotal,AF::RED}};
        float segW=(pw-8.f)/3.f;
        for(int i=0;i<3;i++){
            float sx=cx+i*(segW+4.f), sy=cy;
            dl->AddRectFilled({sx,sy},{sx+segW,sy+dbH},AF::Alpha(dc[i].col,0.10f),5.f);
            dl->AddRect({sx,sy},{sx+segW,sy+dbH},AF::Alpha(dc[i].col,0.45f),5.f,0,1.2f);
            float ringCx=sx+22.f, ringCy=sy+dbH*.5f, ringR=12.f;
            float pct=(float)dc[i].solved/max(1,dc[i].total);
            dl->AddCircle({ringCx,ringCy},ringR,AF::Alpha(AF::BORDER,0.7f),24,3.f);
            for(int s2=0;s2<20;s2++){
                float a0=-1.5708f+pct*6.2832f*s2/20;
                float a1=-1.5708f+pct*6.2832f*(s2+1)/20;
                dl->AddLine({ringCx+cosf(a0)*ringR,ringCy+sinf(a0)*ringR},
                            {ringCx+cosf(a1)*ringR,ringCy+sinf(a1)*ringR},dc[i].col,3.f);
            }
            dl->AddText({sx+38.f,sy+4.f},dc[i].col,dc[i].label);
            char ratio[12]; snprintf(ratio,sizeof(ratio), "%d / %d",dc[i].solved,dc[i].total);
            dl->AddText({sx+38.f,sy+18.f},AF::TXT_MID,ratio);
        }
        cy+=dbH+8.f;
        dl->AddLine({cx,cy},{cx+pw,cy},AF::Alpha(AF::BORDER,0.7f),1.f);
        dl->AddText({cx,cy+2.f},AF::TXT_DIM, "TOPIC BREAKDOWN");
        cy+=16.f;
        float availH=sz.y-(cy-pos.y)-6.f;
        float rowH=max(12.f,min(22.f,availH/(float)m_tags.size()));
        vector<int> order(m_tags.size());
        for(int i=0;i<(int)order.size();i++) order[i]=i;
        sort(order.begin(),order.end(),[&](int a,int b){return m_tags[a].accuracy>m_tags[b].accuracy;});
        float colW2=(pw-8.f)*.5f;
        dl->AddText({cx,cy},AF::GREEN, "[+] STRONG");
        dl->AddText({cx+colW2+8.f,cy},AF::RED, "[-] NEEDS WORK");
        cy+=14.f;
        int half=(int)order.size()/2;
        for(int i=0;i<half && i<(int)order.size();i++){
            float ry=cy+i*rowH; if(ry+rowH>pos.y+sz.y-4.f) break;
            const float codeW=30.f, pctW2=32.f, barW2=colW2-codeW-pctW2-4.f;
            {
                int idx=order[i]; auto & tg=m_tags[idx];
                float pulse=0.9f+0.1f*sinf(m_time*2.f+idx);
                dl->AddRectFilled({cx,ry+1},{cx+colW2,ry+rowH-2},AF::Alpha(AF::BG_PANEL2,0.5f),2.f);
                dl->PushClipRect({cx,ry},{cx+codeW,ry+rowH},true);
                dl->AddText({cx+2,ry+2},tg.col,tg.shortCode.c_str()); dl->PopClipRect();
                float bx0=cx+codeW+2.f;
                float fill=barW2*tg.accuracy*(0.92f+0.08f*sinf(m_time+idx));
                dl->AddRectFilled({bx0,ry+3},{bx0+barW2,ry+rowH-4},AF::Alpha(AF::BORDER,0.5f),2.f);
                dl->AddRectFilled({bx0,ry+3},{bx0+fill,ry+rowH-4},AF::Alpha(tg.col,pulse*0.85f),2.f);
                char pct[8]; snprintf(pct,sizeof(pct), "%.0f%%",tg.accuracy*100);
                float px0=cx+colW2-pctW2;
                dl->PushClipRect({px0,ry},{cx+colW2,ry+rowH},true);
                dl->AddText({px0,ry+2},tg.col,pct); dl->PopClipRect();
            }
            {
                int widx=order[order.size()-1-i]; auto & tg=m_tags[widx];
                float rx2=cx+colW2+8.f;
                float pulse=0.9f+0.1f*sinf(m_time*2.2f+widx);
                dl->AddRectFilled({rx2,ry+1},{rx2+colW2,ry+rowH-2},AF::Alpha(AF::BG_PANEL2,0.5f),2.f);
                dl->PushClipRect({rx2,ry},{rx2+codeW,ry+rowH},true);
                dl->AddText({rx2+2,ry+2},tg.col,tg.shortCode.c_str()); dl->PopClipRect();
                float bx1=rx2+codeW+2.f;
                float fill=barW2*tg.accuracy*(0.92f+0.08f*sinf(m_time*1.1f+widx));
                dl->AddRectFilled({bx1,ry+3},{bx1+barW2,ry+rowH-4},AF::Alpha(AF::BORDER,0.5f),2.f);
                dl->AddRectFilled({bx1,ry+3},{bx1+fill,ry+rowH-4},AF::Alpha(tg.col,pulse*0.85f),2.f);
                char pct[8]; snprintf(pct,sizeof(pct), "%.0f%%",tg.accuracy*100);
                float px1=rx2+colW2-pctW2;
                dl->PushClipRect({px1,ry},{rx2+colW2,ry+rowH},true);
                dl->AddText({px1,ry+2},tg.col,pct); dl->PopClipRect();
            }
        }
    }

    void _rebuildTagsFromProfile(const PanelData & d) {
        for (auto & tag : m_tags) {
            bool isWeak = false, isStrong = false;
            for (auto & w : d.weakAreas)
                if (tag.name.find(w) != string::npos || w.find(tag.shortCode) != string::npos)
                    isWeak = true;
            for (auto & s : d.strongAreas)
                if (tag.name.find(s) != string::npos || s.find(tag.shortCode) != string::npos)
                    isStrong = true;
            if (isWeak)        { tag.col = AF::RED;   tag.accuracy = max(0.f, tag.accuracy * 0.6f); }
            else if (isStrong) { tag.col = AF::GREEN; tag.accuracy = min(1.f, tag.accuracy * 1.1f); }
        }
    }
};