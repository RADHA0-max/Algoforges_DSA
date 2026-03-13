<<<<<<< HEAD
// ═══════════════════════════════════════════════════════════════════
//  main.cpp  —  AlgoForges GUI Entry Point  (INTEGRATED)
//  Place this file in: engine\  (replaces the old stub version)
//
//  Screen flow:
//    1. Initializing  — backend engines loading on a thread
//    2. WelcomeSystem — binary-digit "WELCOME" splash
//    3. HackerLoginSystem — hacker-style login / register (REAL auth)
//    4. AlgoForgesUI  — main 3-column DSA dashboard (LIVE backend)
//
//  Environment variables required at launch:
//    ALGOFORGES_DB_CONNSTR  e.g. "host=localhost port=5432 dbname=algoforges user=postgres password=SECRET"
//    GROQ_API_KEY           e.g. "gsk_..."
// ═══════════════════════════════════════════════════════════════════

// ── OpenGL loader MUST come before any OpenGL/GLFW headers ─────────
#include "glad/glad.h"

// ── GLFW ───────────────────────────────────────────────────────────
#include <GLFW/glfw3.h>

// ── ImGui core + backends ──────────────────────────────────────────
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

// ── Backend bridge (must come before AlgoForgesUI.h) ───────────────
#include "AppBridge.h"

// ── UI screens ─────────────────────────────────────────────────────
#include "Welcomesystem.h"
#include "HackerLoginSystem.h"
#include "AlgoForgesUI.h"

// ── Standard library ──────────────────────────────────────────────
#include <cstdio>
#include <string>
#include <thread>
#include <atomic>
#include <memory>

// ═══════════════════════════════════════════════════════════════════
//  App state machine
// ═══════════════════════════════════════════════════════════════════
enum class AppScreen {
    Initializing,   // backend loading on worker thread
    Welcome,        // binary-digit splash
    Login,          // hacker login / register
    Main            // live dashboard
};

// ═══════════════════════════════════════════════════════════════════
//  GLFW error callback
// ═══════════════════════════════════════════════════════════════════
static void glfw_error_callback(int error, const char* description)
{
    fprintf(stderr, "[GLFW Error %d] %s\n", error, description);
}

// ═══════════════════════════════════════════════════════════════════
//  INIT SCREEN
//  Drawn every frame while AppBridge::initialize() runs on a thread.
//  Shows status text + pulsing amber bar. Goes red on failure.
// ═══════════════════════════════════════════════════════════════════
static void DrawInitScreen(ImVec2 scr, const std::string& status,
                           float time, bool failed)
{
    ImDrawList* dl = ImGui::GetBackgroundDrawList();

    // Background gradient
    dl->AddRectFilledMultiColor({0,0}, scr,
        IM_COL32(2,4,14,255), IM_COL32(2,4,14,255),
        IM_COL32(0,0,3,255),  IM_COL32(0,0,3,255));

    float cx = scr.x * 0.5f;
    float cy = scr.y * 0.5f;

    // Title
    ImGui::SetWindowFontScale(2.0f);
    const char* title = ">> ALGOFORGES";
    ImVec2 tsz = ImGui::CalcTextSize(title);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(),
                {cx - tsz.x * 0.5f, cy - 80.f},
                IM_COL32(255, 160, 30, 255), title);
    ImGui::SetWindowFontScale(1.0f);

    // Subtitle
    const char* sub = "INITIALIZING SYSTEMS...";
    ImVec2 ssz = ImGui::CalcTextSize(sub);
    dl->AddText({cx - ssz.x * 0.5f, cy - 40.f},
                IM_COL32(0, 180, 170, 200), sub);

    // Status text
    ImVec2 stsz = ImGui::CalcTextSize(status.c_str());
    ImU32 stCol = failed ? IM_COL32(220,55,55,255)
                         : IM_COL32(160,165,175,220);
    dl->AddText({cx - stsz.x * 0.5f, cy + 10.f}, stCol, status.c_str());

    if (!failed)
    {
        // Pulsing indeterminate bar
        float barW = 300.f, barH = 4.f;
        float bx   = cx - barW * 0.5f;
        float by   = cy + 50.f;
        dl->AddRectFilled({bx,by},{bx+barW,by+barH}, IM_COL32(35,40,52,255), 2.f);
        float pulse = (sinf(time * 3.f) + 1.f) * 0.5f;
        float segW  = barW * 0.30f;
        float segX  = bx + pulse * (barW - segW);
        dl->AddRectFilled({segX,by},{segX+segW,by+barH},
                          IM_COL32(255,160,30,220), 2.f);
    }
    else
    {
        const char* hint = "Check ALGOFORGES_DB_CONNSTR and GROQ_API_KEY then restart.";
        ImVec2 hsz = ImGui::CalcTextSize(hint);
        dl->AddText({cx - hsz.x * 0.5f, cy + 50.f},
                    IM_COL32(140,30,30,220), hint);
    }
}

// ═══════════════════════════════════════════════════════════════════
//  AUTH ERROR OVERLAY
//  Floated over the login screen. Fades out after `duration` seconds.
// ═══════════════════════════════════════════════════════════════════
static void DrawAuthError(ImVec2 scr, const std::string& msg,
                          float& timer, float dt)
{
    if (msg.empty() || timer <= 0.f) return;
    timer -= dt;
    float alpha = std::min(1.f, timer / 0.5f);   // fade last 0.5 s

    ImDrawList* dl = ImGui::GetForegroundDrawList();
    float cx   = scr.x * 0.5f;
    float msgW = 520.f, msgH = 48.f;
    float mx   = cx - msgW * 0.5f;
    float my   = scr.y * 0.82f;

    dl->AddRectFilled({mx,my},{mx+msgW,my+msgH},
                      IM_COL32(180,30,30,(int)(180*alpha)), 10.f);
    dl->AddRect({mx,my},{mx+msgW,my+msgH},
                IM_COL32(255,60,60,(int)(220*alpha)), 10.f, 0, 2.f);

    ImVec2 tsz = ImGui::CalcTextSize(msg.c_str());
    dl->AddText({mx+(msgW-tsz.x)*0.5f, my+(msgH-tsz.y)*0.5f},
                IM_COL32(255,255,255,(int)(255*alpha)), msg.c_str());
}

// ═══════════════════════════════════════════════════════════════════
//  MAIN
// ═══════════════════════════════════════════════════════════════════
int main()
{
    // ── GLFW ──────────────────────────────────────────────────────
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit())
    {
        fprintf(stderr, "[FATAL] glfwInit() failed.\n");
        return 1;
    }
=======
// ================================================================
//  main.cpp  —  AlgoForges Desktop Application
//  Flow: WelcomeSystem → HackerLoginSystem → AlgoForgesUI
//  OpenGL3 + GLFW + Dear ImGui (C++17)
//
//  Build (Linux/macOS):
//    g++ -std=c++17 main.cpp                              \
//        imgui/*.cpp                                      \
//        imgui/backends/imgui_impl_glfw.cpp               \
//        imgui/backends/imgui_impl_opengl3.cpp            \
//        -I imgui/ -I imgui/backends/                     \
//        -lglfw -lGL -ldl -o AlgoForges
//
//  Build (Windows MSVC):
//    cl /std:c++17 main.cpp imgui\*.cpp                   \
//       imgui\backends\imgui_impl_glfw.cpp                \
//       imgui\backends\imgui_impl_opengl3.cpp             \
//       /I imgui /I imgui\backends                        \
//       /link glfw3.lib opengl32.lib user32.lib gdi32.lib
// ================================================================

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "WelcomeSystem.h"
#include "HackerLoginSystem.h"
#include "AlgoForgesUI.h"

#include <GLFW/glfw3.h>
#include <cstdio>
#include <memory>

// ── Application state machine ──────────────────────────────────
enum class AppState { Splash, Login, CommandCenter };

int main() {
    if (!glfwInit()) return -1;
>>>>>>> 2b38f392f6d218c0919f3bde43f077493a6a60e2

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
<<<<<<< HEAD
    glfwWindowHint(GLFW_DECORATED,  GLFW_FALSE);
    glfwWindowHint(GLFW_MAXIMIZED,  GLFW_TRUE);

    GLFWwindow* window = glfwCreateWindow(1600, 900, "AlgoForges",
                                          nullptr, nullptr);
    if (!window)
    {
        fprintf(stderr, "[FATAL] glfwCreateWindow() failed.\n");
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        fprintf(stderr, "[FATAL] gladLoadGLLoader() failed.\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }
    printf("[OK] OpenGL %s\n", (const char*)glGetString(GL_VERSION));

    // ── ImGui ─────────────────────────────────────────────────────
=======
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
    glfwWindowHint(GLFW_DECORATED,  GLFW_FALSE); // no OS decorations — we draw our own
    glfwWindowHint(GLFW_MAXIMIZED,  GLFW_TRUE);  // start maximized

    GLFWwindow* window = glfwCreateWindow(1920, 1080,
                                          "AlgoForges — Strategic Command Center",
                                          nullptr, nullptr);
    if (!window) { glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // vsync

    // Centre on screen (if not maximized)
    {
        GLFWmonitor*      mon = glfwGetPrimaryMonitor();
        const GLFWvidmode* vm = glfwGetVideoMode(mon);
        if (vm) glfwSetWindowPos(window,
            (vm->width  - 1920) / 2,
            (vm->height - 1080) / 2);
    }

>>>>>>> 2b38f392f6d218c0919f3bde43f077493a6a60e2
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
<<<<<<< HEAD
    io.IniFilename  = nullptr;

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    // ── Application objects ───────────────────────────────────────
    AppBridge bridge;

    WelcomeSystem     welcomeUI;
    HackerLoginSystem loginUI;

    // AlgoForgesUI created only after successful login
    std::unique_ptr<AlgoForgesUI> mainUI;

    // ── App state ─────────────────────────────────────────────────
    AppScreen   screen       = AppScreen::Initializing;
    std::string loggedInUser;
    std::string authError;
    float       authErrTimer = 0.f;

    // ── Async backend initialisation ──────────────────────────────
    // Run bridge.initialize() on a background thread so the init
    // screen stays animated and responsive while engines load.
    std::atomic<bool> initDone{false};
    std::atomic<bool> initOk  {false};

    std::thread initThread([&]()
    {
        initOk   = bridge.initialize();
        initDone = true;
    });

    // ── Delta-time ────────────────────────────────────────────────
    double lastTime  = glfwGetTime();
    float  globalTime = 0.f;

    // ═════════════════════════════════════════════════════════════
    //  MAIN RENDER LOOP
    // ═════════════════════════════════════════════════════════════
    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();

        double now = glfwGetTime();
        float  dt  = (float)(now - lastTime);
        lastTime   = now;
        if (dt > 0.1f) dt = 0.1f;
        globalTime += dt;

        int fbW, fbH;
        glfwGetFramebufferSize(window, &fbW, &fbH);
        ImVec2 scr = {(float)fbW, (float)fbH};
=======

    // ── Style ─────────────────────────────────────────────────
    ImGui::StyleColorsDark();
    ImGuiStyle& sty = ImGui::GetStyle();
    sty.WindowBorderSize  = 0.f;
    sty.WindowPadding     = {0, 0};
    sty.ItemSpacing       = {6, 4};
    sty.ScrollbarSize     = 10.f;
    sty.GrabMinSize       = 8.f;
    sty.WindowRounding    = 0.f;
    sty.FrameRounding     = 4.f;

    // Colour overrides to match AF dark theme
    sty.Colors[ImGuiCol_WindowBg]        = ImVec4(0.016f,0.020f,0.031f,1.f);
    sty.Colors[ImGuiCol_ScrollbarBg]     = ImVec4(0.03f,0.04f,0.06f,1.f);
    sty.Colors[ImGuiCol_ScrollbarGrab]   = ImVec4(0.15f,0.15f,0.2f,1.f);

    // ── Fonts ─────────────────────────────────────────────────
    // Check file existence BEFORE AddFontFromFileTTF to avoid
    // the ImGui assert crash when a font file is simply not present.
    auto fileExists = [](const char* path) -> bool {
        FILE* f = fopen(path, "rb");
        if(f){ fclose(f); return true; }
        return false;
    };

    ImFont* loadedFont = nullptr;
    const char* fontCandidates[] = {
        "fonts/JetBrainsMono-Regular.ttf",
        "fonts/CascadiaCode.ttf",
        "fonts/FiraCode-Regular.ttf",
        "C:/Windows/Fonts/consola.ttf",   // Consolas — always on Windows
        "C:/Windows/Fonts/cour.ttf",      // Courier New fallback
        nullptr
    };
    for(int fi = 0; fontCandidates[fi]; fi++){
        if(!fileExists(fontCandidates[fi])) continue;
        loadedFont = io.Fonts->AddFontFromFileTTF(fontCandidates[fi], 16.0f);
        if(loadedFont){ printf("[Font] Loaded: %s\n", fontCandidates[fi]); break; }
    }
    if(!loadedFont){
        printf("[Font] Using ImGui built-in bitmap font.\n");
        ImFontConfig cfg;
        cfg.SizePixels  = 16.f;
        cfg.OversampleH = 1; cfg.OversampleV = 1; cfg.PixelSnapH = true;
        io.Fonts->AddFontDefault(&cfg);
    }

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    // ── Systems ───────────────────────────────────────────────
    WelcomeSystem     welcome;
    HackerLoginSystem loginSys;
    // Lazy-init AlgoForgesUI only after login to save startup time
    unique_ptr<AlgoForgesUI> forge;

    AppState state = AppState::Splash;

    double prevTime = glfwGetTime();

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        double now = glfwGetTime();
        float  dt  = (float)(now - prevTime);
        prevTime   = now;
        if (dt > 0.1f) dt = 0.1f; // clamp lag spikes
>>>>>>> 2b38f392f6d218c0919f3bde43f077493a6a60e2

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

<<<<<<< HEAD
        // Need a dummy full-screen window so ImGui::CalcTextSize works
        // on the init screen (which uses GetBackgroundDrawList directly).
        ImGui::SetNextWindowPos({0,0});
        ImGui::SetNextWindowSize(scr);
        ImGui::SetNextWindowBgAlpha(0.f);
        ImGui::Begin("##host", nullptr,
            ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_NoInputs     |
            ImGuiWindowFlags_NoMove       |
            ImGuiWindowFlags_NoBringToFrontOnFocus);
        ImGui::End();

        // ═══════════════════════════════════════════════════════
        switch (screen)
        {

        // ── INITIALIZING ───────────────────────────────────────
        case AppScreen::Initializing:
        {
            DrawInitScreen(scr, bridge.getInitStatus(),
                           globalTime, initDone && !initOk);

            if (initDone.load())
            {
                if (initThread.joinable())
                    initThread.join();

                if (initOk.load())
                {
                    printf("[Init] All systems online.\n");
                    welcomeUI.Init(scr);
                    screen = AppScreen::Welcome;
                }
                // else: stay on init screen showing the error,
                //       user must close the window and fix env vars.
=======
        switch (state) {

        // ── SPLASH ───────────────────────────────────────────
        case AppState::Splash: {
            bool running = welcome.Render(dt);
            if (!running) {
                state = AppState::Login;
                loginSys.Init(ImGui::GetIO().DisplaySize);
>>>>>>> 2b38f392f6d218c0919f3bde43f077493a6a60e2
            }
            break;
        }

<<<<<<< HEAD
        // ── WELCOME SPLASH ─────────────────────────────────────
        case AppScreen::Welcome:
        {
            bool running = welcomeUI.Render(dt);
            if (!running)
            {
                printf("[Welcome] Splash done — showing login.\n");
                loginUI.Init(scr);
                screen = AppScreen::Login;
=======
        // ── LOGIN ─────────────────────────────────────────────
        case AppState::Login: {
            bool loginFired = false, registerFired = false;
            loginSys.Render(dt, loginFired, registerFired);

            if (loginFired) {
                printf("[AUTH] User: %s logged in.\n",
                       loginSys.GetUsername());
                forge = make_unique<AlgoForgesUI>(window);
                state = AppState::CommandCenter;
            }
            if (registerFired) {
                printf("[REGISTER] New user: %s\n",
                       loginSys.GetUsername());
                // Hook your registration UI here
>>>>>>> 2b38f392f6d218c0919f3bde43f077493a6a60e2
            }
            break;
        }

<<<<<<< HEAD
        // ── LOGIN / REGISTER ───────────────────────────────────
        case AppScreen::Login:
        {
            bool loginClicked    = false;
            bool registerClicked = false;
            loginUI.Render(dt, loginClicked, registerClicked);

            // ── LOGIN ─────────────────────────────────────────
            if (loginClicked)
            {
                std::string user = loginUI.GetUsername();
                std::string pass = loginUI.GetPassword();

                if (bridge.login(user, pass))
                {
                    printf("[Auth] '%s' logged in.\n", user.c_str());
                    loggedInUser = user;

                    // Load saved notes into the notes tab
                    std::string notes = bridge.loadNotes();

                    mainUI = std::make_unique<AlgoForgesUI>(window, &bridge);
                    mainUI->SetUsername(user);

                    // Populate notes tab from DB if we have saved notes
                    if (!notes.empty())
                    {
                        PanelData noteData;
                        // notes go into m_tabBuf[2] via ApplyPanelData
                        // We use a small trick: inject notes as optimalCode
                        // won't work — instead expose a direct setter below.
                        // For now wire through the bridge pointer; the UI
                        // auto-calls bridge.loadNotes() is not needed since
                        // we call SetNotes() directly:
                        mainUI->SetNotes(notes);
                    }

                    screen = AppScreen::Main;
                }
                else
                {
                    authError    = bridge.getAuthError();
                    authErrTimer = 4.0f;
                    printf("[Auth] Login failed: %s\n", authError.c_str());
                }
            }

            // ── REGISTER ──────────────────────────────────────
            if (registerClicked)
            {
                std::string user = loginUI.GetUsername();
                std::string pass = loginUI.GetPassword();

                if (bridge.registerUser(user, pass))
                {
                    printf("[Auth] '%s' registered.\n", user.c_str());
                    loggedInUser = user;

                    mainUI = std::make_unique<AlgoForgesUI>(window, &bridge);
                    mainUI->SetUsername(user);
                    screen = AppScreen::Main;
                }
                else
                {
                    authError    = bridge.getAuthError();
                    authErrTimer = 4.0f;
                    printf("[Auth] Register failed: %s\n", authError.c_str());
                }
            }

            // Auth error overlay (fades out automatically)
            DrawAuthError(scr, authError, authErrTimer, dt);
            break;
        }

        // ── MAIN DASHBOARD ─────────────────────────────────────
        case AppScreen::Main:
        {
            if (mainUI)
            {
                // Render UI (internally also auto-polls bridge)
                mainUI->Render(dt);

                // ── UI → Bridge: submit problem ───────────────
                if (mainUI->WasAnalysisClicked() && !bridge.isProcessing())
                {
                    std::string prob = mainUI->GetProblemText();
                    if (!prob.empty())
                    {
                        mainUI->NotifyLoading(true, "Analysing problem...");
                        bridge.submitProblem(prob);
                    }
                }

                // ── UI → Bridge: submit query ─────────────────
                std::string query;
                if (mainUI->WasQuerySubmitted(query) && !bridge.isProcessing())
                {
                    mainUI->NotifyLoading(true, "Processing query...");
                    bridge.submitQuery(query);
                }

                // ── Bridge → UI: push results when done ───────
                if (!bridge.isProcessing())
                {
                    PanelData data = bridge.getPanelData();
                    if (!data.statusText.empty())
                    {
                        mainUI->ApplyPanelData(data);
                        mainUI->NotifyLoading(false);
                    }
                }
            }

            // ESC → logout: end session and return to splash
            if (ImGui::IsKeyPressed(ImGuiKey_Escape))
            {
                printf("[Auth] '%s' logging out.\n", loggedInUser.c_str());
                bridge.endSession();
                mainUI.reset();
                loggedInUser.clear();
                welcomeUI.Reset();
                screen = AppScreen::Welcome;
=======
        // ── COMMAND CENTER ────────────────────────────────────
        case AppState::CommandCenter: {
            if (forge) forge->Render(dt);

            // ESC → back to login (optional UX)
            if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
                forge.reset();
                welcome.Reset();
                loginSys.Reset();
                state = AppState::Splash;
>>>>>>> 2b38f392f6d218c0919f3bde43f077493a6a60e2
            }
            break;
        }

<<<<<<< HEAD
        } // end switch

        // ── Render ────────────────────────────────────────────────
        ImGui::Render();
        glViewport(0, 0, fbW, fbH);
        glClearColor(0.008f, 0.016f, 0.055f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);

    } // end main loop

    // ═════════════════════════════════════════════════════════════
    //  SHUTDOWN — always in this exact order
    // ═════════════════════════════════════════════════════════════

    // End any active backend session
    bridge.endSession();
    bridge.shutdown();

    // Join init thread if user quit before it finished
    if (initThread.joinable())
        initThread.join();

    mainUI.reset();
=======
        } // switch

        // ── Render ────────────────────────────────────────────
        ImGui::Render();
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        glViewport(0, 0, w, h);
        glClearColor(0.016f, 0.020f, 0.031f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }
>>>>>>> 2b38f392f6d218c0919f3bde43f077493a6a60e2

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
<<<<<<< HEAD

    printf("[AlgoForges] Goodbye.\n");
=======
>>>>>>> 2b38f392f6d218c0919f3bde43f077493a6a60e2
    return 0;
}