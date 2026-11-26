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
#include "../Core/GpuProfiler.h"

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

    Renderer renderer;
    renderer.SetupRenderPipeline(gd.GetDevice(), gd.GetContext());

    Sound::Init(); //before the game

    ResourceManager::GetInstance().Init(gd.GetDevice());

    IGame* game = CreateGame();
    game->Init(gd.GetDevice(), gd.GetContext(), &renderer, WIDTH, HEIGHT);

    InputManager::Get().Init(window.GetHandle());
    
    ImGuiLayer::Get().Init(window.GetHandle(), gd.GetDevice(), gd.GetContext());

    const long long kTickMicro = TimestepConfig::kMicrosecondsPerUpdate;
    const int kMaxTicksPerFrame = 5; //after a long hitch (breakpoint, loading), drop time instead of fast foward a big chunk of frame.
    long long accumulator = 0;
    auto prev = std::chrono::steady_clock::now();
    while (!window.ShouldClose()) //Fixed Update Style
    {
        auto const now = std::chrono::steady_clock::now();
        accumulator += std::chrono::duration_cast<std::chrono::microseconds>(now - prev).count();
        prev = now;

        window.InputUpdate();

        int ticks = 0;
        while (accumulator >= kTickMicro && ticks < kMaxTicksPerFrame)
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
        game->Draw(kTickMicro);
        gd.ResolveAndToneMap(); // HDR scene -> back buffer; ImGui (HUD, F1) draws on top, after the tone map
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