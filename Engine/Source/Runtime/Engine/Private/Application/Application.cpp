#include "Application/Application.h"

#include "Application/ApplicationClient.h"
#include "Application/DeveloperTools.h"
#include "Assets/AssetManager.h"
#include "FileSystem/Path.h"
#include "Platform/PlatformPaths.h"
#include "Rendering/Renderer.h"
#include "UI/UIContext.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

static constexpr FLogCategory LogApplication{"Application"};

#if defined(__SANITIZE_ADDRESS__)
// Debug builds run LeakSanitizer when the program exits. Graphics drivers keep a few
// allocations until the process ends and are unloaded first, so their stacks show as
// "<unknown module>". Only those are ignored; leaks with known stacks are still reported
extern "C" const char* __lsan_default_suppressions()
{
    return "leak:<unknown module>\n";
}

extern "C" const char* __lsan_default_options()
{
    return "print_suppressions=0";
}
#endif

TResult<void> FApplicationDesc::ApplyCommandLine(const FCommandLine& InCommandLine)
{
    CommandLine = InCommandLine;

    if (InCommandLine.HasFlag("ExitAfterFrames"))
    {
        const TOptional<int64> Frames = InCommandLine.GetInt("ExitAfterFrames");
        if (!Frames.IsSet() || Frames.GetValue() <= 0)
        {
            return MakeError("-ExitAfterFrames needs a positive whole number, for example -ExitAfterFrames=60.");
        }
        ExitAfterFrames = static_cast<uint64>(Frames.GetValue());
    }

    if (const TOptional<FString> Screenshot = InCommandLine.GetValue("Screenshot"))
    {
        if (!ExitAfterFrames.IsSet())
        {
            return MakeError("-Screenshot needs -ExitAfterFrames, which picks the frame to save.");
        }
        ScreenshotPath = Screenshot.GetValue();
    }
    return {};
}

TResult<TUniquePtr<MApplication>> MApplication::Create(const FApplicationDesc& Desc)
{
    ENGINE_CHECKF(Desc.FixedUpdateRate > 0.0f, "FixedUpdateRate must be positive.");

    TUniquePtr<MApplication> Application(new MApplication(Desc));

    // From here on, an early return is safe: the destructor releases what exists
    if (!SDL_Init(SDL_INIT_VIDEO))
    {
        return MakeError("Cannot start SDL: {}.", SDL_GetError());
    }
    Application->bPlatformInitialized = true;

    const SDL_WindowFlags WindowFlags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    Application->Window = SDL_CreateWindow(Desc.Title.GetCStr(), Desc.WindowWidth, Desc.WindowHeight, WindowFlags);
    if (Application->Window == nullptr)
    {
        return MakeError("Cannot create the window: {}.", SDL_GetError());
    }

    TResult<TUniquePtr<MRenderer>> NewRenderer = MRenderer::Create(*Application->Window, Desc.bVSync);
    if (NewRenderer.IsError())
    {
        return NewRenderer.GetError();
    }
    Application->Renderer = NewRenderer.StealValue();

    TResult<TUniquePtr<MAssetManager>> NewAssets = MAssetManager::Create(Desc.ContentDirectory, *Application->Renderer);
    if (NewAssets.IsError())
    {
        return NewAssets.GetError();
    }
    Application->Assets = NewAssets.StealValue();

    if (Desc.StartupData.IsValid())
    {
        TResult<FDataAsset> Startup = Application->Assets->LoadData(Desc.StartupData);
        if (Startup.IsError())
        {
            return MakeError("Cannot read the startup data of the project: {}", Startup.GetError().Message);
        }
        Application->StartupData = Startup.StealValue();
    }

    if (const TResult<void> ImGuiResult = Application->InitializeImGui(); ImGuiResult.IsError())
    {
        return ImGuiResult.GetError();
    }

    const char* const VideoDriver = SDL_GetCurrentVideoDriver();
    FLog::Info(LogApplication, "Opened '{}' ({}x{}) with the {} video driver.",
        Desc.Title, Desc.WindowWidth, Desc.WindowHeight, VideoDriver != nullptr ? VideoDriver : "unknown");

    return Application;
}

MApplication::MApplication(const FApplicationDesc& InDesc)
    : Desc(InDesc)
{
}

MApplication::~MApplication()
{
    ShutdownImGui();
    Assets.Reset();
    Renderer.Reset();
    if (Window != nullptr)
    {
        SDL_DestroyWindow(Window);
    }
    if (bPlatformInitialized)
    {
        SDL_Quit();
    }
}

int32 MApplication::Run(MApplicationClient& Client)
{
    Client.OnStart(*this);

    uint64 PreviousTime = SDL_GetTicksNS();
    while (!bExitRequested)
    {
        ENGINE_TRACE_FRAME();
        Input.BeginFrame();
        {
            ENGINE_TRACE_SCOPE("PollEvents");
            PollEvents();
        }
        if (bExitRequested)
        {
            break;
        }

        // A minimized window shows nothing, so wait instead of spinning
        if ((SDL_GetWindowFlags(Window) & SDL_WINDOW_MINIMIZED) != 0)
        {
            SDL_Delay(10);
            PreviousTime = SDL_GetTicksNS();
            continue;
        }

        const uint64 CurrentTime = SDL_GetTicksNS();
        const float DeltaTime = FMath::Min(static_cast<float>(static_cast<double>(CurrentTime - PreviousTime) / 1.0e9), MaxDeltaTime);
        PreviousTime = CurrentTime;
        ++FrameRateFrames;
        FrameRateTime += DeltaTime;
        if (FrameRateTime >= FrameRateWindow)
        {
            FrameRate = static_cast<float>(FrameRateFrames) / FrameRateTime;
            FrameRateFrames = 0;
            FrameRateTime = 0.0f;
        }

        BeginImGuiFrame();
        RunFixedSteps(Client, DeltaTime);
        {
            ENGINE_TRACE_SCOPE("Update");
            Client.OnUpdate(*this, DeltaTime);
#if !ENGINE_BUILD_SHIPPING
            if (DeveloperTools.IsValid())
            {
                DeveloperTools->Update();
            }
#endif
        }
        {
            ENGINE_TRACE_SCOPE("Render");
            Renderer->BeginFrame();
            Client.OnRender(*Renderer);
        }
        {
            ENGINE_TRACE_SCOPE("UI");
            RenderImGui();
        }

        ++FrameCount;
        const bool bLastFrame = Desc.ExitAfterFrames.IsSet() && FrameCount >= Desc.ExitAfterFrames.GetValue();
        if (bLastFrame && !Desc.ScreenshotPath.IsEmpty())
        {
            if (const TResult<void> Saved = Renderer->SaveScreenshot(Desc.ScreenshotPath); Saved.IsError())
            {
                FLog::Error(LogApplication, "{}", Saved.GetError().Message);
            }
            else
            {
                FLog::Info(LogApplication, "Saved the last frame to '{}'.", Desc.ScreenshotPath);
            }
        }

        {
            ENGINE_TRACE_SCOPE("Present");
            Renderer->EndFrame();
        }
        if (bLastFrame)
        {
            RequestExit();
        }
    }

    Client.OnShutdown(*this);
    FLog::Info(LogApplication, "Exiting after {} frames.", FrameCount);
    return ExitCode;
}

void MApplication::RequestExit(int32 InExitCode)
{
    bExitRequested = true;
    if (ExitCode == 0)
    {
        ExitCode = InExitCode;
    }
}

void MApplication::PollEvents()
{
    const ImGuiIO& ImGuiInput = ImGui::GetIO();

    SDL_Event Event;
    while (SDL_PollEvent(&Event))
    {
        ImGui_ImplSDL3_ProcessEvent(&Event);

        switch (Event.type)
        {
        case SDL_EVENT_QUIT:
            RequestExit();
            break;

        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            // Keys typed into an ImGui text field do not reach gameplay. Key repeat of the
            // operating system is ignored, because gameplay wants the physical state
            if (!Event.key.repeat && (!ImGuiInput.WantCaptureKeyboard || !Event.key.down))
            {
                Input.OnKeyEvent(static_cast<uint32>(Event.key.scancode), Event.key.down);
            }
            break;

        case SDL_EVENT_WINDOW_FOCUS_LOST:
            // Keys released while another window has focus never send an event
            Input.ReleaseAllKeys();
            break;

        default:
            break;
        }
    }
}

void MApplication::RunFixedSteps(MApplicationClient& Client, float DeltaTime)
{
    const float FixedDeltaTime = GetFixedDeltaTime();
    FixedStepAccumulator += DeltaTime;

    int32 Steps = 0;
    while (FixedStepAccumulator >= FixedDeltaTime && Steps < Desc.MaxFixedStepsPerFrame)
    {
        ENGINE_TRACE_SCOPE("FixedUpdate");
        Client.OnFixedUpdate(*this, FixedDeltaTime);
        FixedStepAccumulator -= FixedDeltaTime;
        ++Steps;
    }

    // Too far behind: drop whole steps and keep the fraction for interpolation
    while (FixedStepAccumulator >= FixedDeltaTime)
    {
        FixedStepAccumulator -= FixedDeltaTime;
    }
}

TResult<void> MApplication::InitializeImGui()
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    bImGuiInitialized = true;

    ImGuiIO& Io = ImGui::GetIO();
    Io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
    Io.IniFilename = nullptr;

    // The UI layer brings the fonts and the style, scaled for high-density displays so that
    // the UI has the same physical size everywhere
    const float DisplayScale = FMath::Max(SDL_GetWindowDisplayScale(Window), 1.0f);
    TResult<TUniquePtr<MUIContext>> NewUIContext = MUIContext::Create(FUIStyle::Make(), DisplayScale);
    if (NewUIContext.IsError())
    {
        return NewUIContext.GetError();
    }
    UIContext = NewUIContext.StealValue();

    // Which panels are open is kept per user; automated runs start from the defaults and keep nothing
    if (!Desc.ExitAfterFrames.IsSet())
    {
        const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory("Engine");
        const FString LayoutName = Desc.LayoutName.IsEmpty() ? Desc.Title : Desc.LayoutName;
        const TResult<void> Loaded = UserData.IsOk() ? UIContext->SetSettingsFile(FPath::Combine(UserData.GetValue(), FString::Format("Layouts/{}.toml", LayoutName))) : TResult<void>(UserData.GetError());
        if (Loaded.IsError())
        {
            FLog::Warning(LogApplication, "{} The panels start with their defaults.", Loaded.GetError().Message);
        }
    }

#if !ENGINE_BUILD_SHIPPING
    if (Desc.DeveloperKey.IsSet())
    {
        DeveloperTools = MakeUnique<MDeveloperTools>(*this, Desc.DeveloperKey.GetValue());
        DeveloperTools->Start();
        UIContext->SetPanelsVisible(false);

        // -Layout=Debug shows the overlay with that layout
        if (const TOptional<FString> Layout = Desc.CommandLine.GetValue("Layout"))
        {
            UIContext->ApplyLayout(Layout.GetValue());
            UIContext->SetPanelsVisible(true);
        }

        // -ShowPanels=Debug.Insights,MyGame.Player shows the overlay with those panels open
        if (const TOptional<FString> Shown = Desc.CommandLine.GetValue("ShowPanels"))
        {
            FUIPanelState State;
            State.Open = Shown.GetValue().Split(",", true);
            UIContext->GetPanels().LoadState(State);
            for (const FString& Id : State.Open)
            {
                UIContext->FocusPanel(Id);
            }
            UIContext->SetPanelsVisible(true);
        }
    }
#endif

    if (!ImGui_ImplSDL3_InitForSDLRenderer(Window, Renderer->SdlRenderer))
    {
        return MakeError("Cannot start the ImGui platform backend.");
    }
    if (!ImGui_ImplSDLRenderer3_Init(Renderer->SdlRenderer))
    {
        return MakeError("Cannot start the ImGui renderer backend.");
    }
    return {};
}

void MApplication::ShutdownImGui()
{
    if (!bImGuiInitialized)
    {
        return;
    }
#if !ENGINE_BUILD_SHIPPING
    if (DeveloperTools.IsValid())
    {
        DeveloperTools->Stop();
        DeveloperTools.Reset();
    }
#endif
    UIContext.Reset();
    if (ImGui::GetIO().BackendRendererUserData != nullptr)
    {
        ImGui_ImplSDLRenderer3_Shutdown();
    }
    if (ImGui::GetIO().BackendPlatformUserData != nullptr)
    {
        ImGui_ImplSDL3_Shutdown();
    }
    ImGui::DestroyContext();
    bImGuiInitialized = false;
}

void MApplication::BeginImGuiFrame()
{
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
}

void MApplication::RenderImGui()
{
    UIContext->DrawOverlays();
    ImGui::Render();
    const ImGuiIO& Io = ImGui::GetIO();
    SDL_SetRenderScale(Renderer->SdlRenderer, Io.DisplayFramebufferScale.x, Io.DisplayFramebufferScale.y);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), Renderer->SdlRenderer);
}
