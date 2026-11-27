#include <chrono>
#include <thread>
#include "Window.h"
#include "GraphicDevice.h"
#include "../Core/IGame.h"
#include "../Core/Renderer.h"
#include "../Core/InputManager.h"
#include "../Core/ResourceManager.h"
#include "../Core/TimestepConfig.h"
#include "../Core/ImGuiLayer.h"
#include "../Core/Sound.h"
#include "../Core/Headless.h"
#include "../Core/GpuProfiler.h"
#include "../Core/IScene.h" // SceneManager holds unique_ptr<IScene>: the full type is needed here
#include "../Core/SceneManager.h"

int WINAPI wWinMain(
    _In_     HINSTANCE hInstance,
    _In_opt_ HINSTANCE hPrevInstance,
    _In_     PWSTR     lpCmdLine,
    _In_     int       nCmdShow)
{
#ifdef _DEBUG
    AllocConsole();                                  // open a console window
    FILE* fp = nullptr;
    freopen_s(&fp, "CONOUT$", "w", stdout);         // make printf go to it
#endif
    Headless::Init(GetCommandLineW()); // --script --seed --log [--trace]: headless (refuses and exits on a bad script)
    Window::Init(hInstance);
    const int WIDTH = 1280;
    const int HEIGHT = 720;

    Window window;
    if (!window.Create(L"My Engine", WIDTH, HEIGHT, nCmdShow))
    {
        return -1;
    }

    GraphicDevice gd;
    gd.CreateDevice(window.GetHandle());

    // R09: Main is where the platform (window, device, targets) meets the engine's renderer
    Renderer renderer;
    if (!renderer.Init(gd.GetDevice(), gd.GetContext(), gd.GetWidth(), gd.GetHeight(), gd.GetSampleCount())) return -1;

    Sound::Init(); //before the game

    ResourceManager::GetInstance().Init(gd.GetDevice());

    IGame* game = CreateGame();
    game->Init(gd.GetDevice(), gd.GetContext(), &renderer, gd.GetWidth(), gd.GetHeight());

    InputManager::Get().Init(window.GetHandle());
    
    ImGuiLayer::Get().Init(window.GetHandle(), gd.GetDevice(), gd.GetContext());
    game->OnImGuiReady();

    const long long kTickMicro = TimestepConfig::kMicrosecondsPerUpdate;
    const int kMaxTicksPerFrame = 5; //after a long hitch (breakpoint, loading), drop time instead of fast foward a big chunk of frame.
    long long accumulator = 0;
    auto prev = std::chrono::steady_clock::now();
    while (!window.ShouldClose()) //Fixed Update Style
    {
        auto const now = std::chrono::steady_clock::now();
        // real time since the last frame: the sim's catch-up AND the post-process's real-time effects (grain)
        long long elapsed = std::chrono::duration_cast<std::chrono::microseconds>(now - prev).count();
        accumulator += elapsed;
        prev = now;

        window.InputUpdate();
        UINT newWidth = 0, newHeight = 0;
        if (window.ConsumeResize(newWidth, newHeight) && gd.Resize(newWidth, newHeight) == GraphicDevice::ResizeResult::Resized)
        {
            if (!renderer.Resize(newWidth, newHeight)) MessageBox(nullptr, L"Renderer: resize failed", L"Error", MB_OK);
            SceneManager::GetInstance().Resize(newWidth, newHeight);
        }

        // headless: exactly one tick per frame, never the wall clock, so a run is the same at any frame rate
        if (Headless::Active())
        {
            accumulator = 0;
            if (!Headless::Done())
            {
                InputManager::Get().BeginScriptTick();
                game->Update(kTickMicro);
                InputManager::Get().EndTick();
                Headless::EndTick();
            }
        }
        int ticks = 0;
        while (!Headless::Active() && accumulator >= kTickMicro && ticks < kMaxTicksPerFrame)
        {
            game->Update(kTickMicro);
            InputManager::Get().EndTick();
            accumulator -= kTickMicro;
            ++ticks;
        }
        if (ticks == kMaxTicksPerFrame) accumulator = 0;
        Sound::Update();

        gd.BeginFrame();
        GpuProfiler::Get().BeginFrame(gd.GetContext()); // render debug: GPU time per pass (F1)
        ImGuiLayer::Get().BeginFrame();
        renderer.SetSceneDepth(gd.GetSceneDepthReadOnly(), gd.GetSceneDepth()); // this frame's views (resize-safe)
        game->Draw(kTickMicro);
        gd.ResolveScene();
        // post-process: HDR scene -> back buffer; ImGui (HUD, F1) draws on top, after it. Headless: a frame is one
        // tick, not wall time, so the real-time post effects (grain, the edge echo's trail) step with the ticks
        const long long frameMicro = Headless::Active() ? kTickMicro : elapsed;
        renderer.FinishFrame(gd.GetSceneHdr(), gd.GetSceneDepth(), gd.GetBackBuffer(), (float)frameMicro / 1000000.0f);
        GpuProfiler::Get().Mark(gd.GetContext(), "Resolve + bloom + grade + tone map");
        ImGuiLayer::Get().EndFrame();
        GpuProfiler::Get().Mark(gd.GetContext(), "ImGui (HUD + F1)");
        GpuProfiler::Get().EndFrame(gd.GetContext());
        gd.EndFrame();
    }
    game->Dispose();
    Sound::Dispose();
    ImGuiLayer::Get().Shutdown();
    window.Destroy();
    return 0;
}