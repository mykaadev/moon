#pragma once

#include "CoreMinimal.h"
#include "Input/Input.h"
#include "Misc/CommandLine.h"

// The settings an application starts with
struct FApplicationDesc final
{
public: // Functions
    /**
     * Applies the options that every application understands:
     *   -ExitAfterFrames=N   quit after N frames
     *   -Screenshot=File     with -ExitAfterFrames, save the last frame as a PNG image
     */
    TResult<void> ApplyCommandLine(const FCommandLine& CommandLine);

public: // Variables
    /** Window title */
    FString Title = "Application";

    /** Requested window width, in screen points */
    int32 WindowWidth = 1280;

    /** Requested window height, in screen points */
    int32 WindowHeight = 720;

    /** True to wait for the display between frames */
    bool bVSync = true;

    /** Fixed simulation steps per second */
    float FixedUpdateRate = 60.0f;

    /** The most fixed steps in one frame. Simulation time beyond this is dropped instead of piling up */
    int32 MaxFixedStepsPerFrame = 5;

    /** Quit after this many frames. Used by smoke tests and automation */
    TOptional<uint64> ExitAfterFrames;

    /** With ExitAfterFrames, the last frame is also saved to this PNG file */
    FString ScreenshotPath;
};

// Runs an application: owns the platform layer, the window, input, the renderer and the
// ImGui context, and runs the frame loop for an MApplicationClient
//
// Owner of:   the window, the input state, the renderer, the ImGui context, frame timing
// Writes:     RequestExit
// Reads:      GetInput, GetRenderer, GetFrameCount, GetFixedDeltaTime, GetFixedStepAlpha
// Events:     the client callbacks, in frame order
// Uses:       Core, the platform layer
// Saved:      nothing
class MApplication final
{
public: // Functions
    /** Starts the platform layer and opens the window. Fails with a readable error, for example when there is no display */
    [[nodiscard]] static TResult<TUniquePtr<MApplication>> Create(const FApplicationDesc& Desc);

    /** Releases ImGui, the renderer, the window and the platform layer, in that order */
    ~MApplication();

    MApplication(const MApplication&) = delete;
    MApplication& operator=(const MApplication&) = delete;

    /** Runs frames until RequestExit is called or the window closes. Returns the process exit code */
    int32 Run(class MApplicationClient& Client);

    /** Finishes the current frame, then leaves Run */
    void RequestExit();

    /** Keyboard state for this frame */
    [[nodiscard]] MInput& GetInput() { return Input; }

    /** Keyboard state for this frame */
    [[nodiscard]] const MInput& GetInput() const { return Input; }

    /** The renderer that draws the frames */
    [[nodiscard]] class MRenderer& GetRenderer() { return *Renderer; }

    /** Frames completed since Run started */
    [[nodiscard]] uint64 GetFrameCount() const { return FrameCount; }

    /** Seconds that each fixed step advances */
    [[nodiscard]] float GetFixedDeltaTime() const { return 1.0f / Desc.FixedUpdateRate; }

    /**
     * How far the current frame lies between the last fixed step and the next one, from 0
     * to 1. Positions blended with this value move smoothly when the frame rate and the
     * fixed step rate differ
     */
    [[nodiscard]] float GetFixedStepAlpha() const { return FixedStepAccumulator / GetFixedDeltaTime(); }

    /** The platform window, for platform services such as native dialogs */
    [[nodiscard]] struct SDL_Window* GetPlatformWindow() const { return Window; }

private:
    /** Constructor */
    explicit MApplication(const FApplicationDesc& InDesc);

    /** Sends platform events to ImGui and to the input state */
    void PollEvents();

    /** Runs the fixed steps that DeltaTime seconds add up to */
    void RunFixedSteps(class MApplicationClient& Client, float DeltaTime);

    /** Creates the ImGui context and its platform and renderer backends */
    TResult<void> InitializeImGui();

    /** Destroys the ImGui context and its backends */
    void ShutdownImGui();

    /** Starts the ImGui frame, before the client builds its windows */
    void BeginImGuiFrame();

    /** Draws the ImGui windows on top of the frame */
    void RenderImGui();

private: // Variables
    /** Longest frame that the client sees, in seconds. Longer pauses, such as a breakpoint, would otherwise arrive as one huge step */
    static constexpr float MaxDeltaTime = 0.25f;

    /** The settings the application started with */
    FApplicationDesc Desc;

    /** True once the platform layer is started */
    bool bPlatformInitialized = false;

    /** True once the ImGui context exists */
    bool bImGuiInitialized = false;

    /** The window. The application owns and destroys it */
    struct SDL_Window* Window = nullptr;

    /** Keyboard state */
    MInput Input;

    /** Draws the frames */
    TUniquePtr<class MRenderer> Renderer;

    /** True once RequestExit was called */
    bool bExitRequested = false;

    /** Frames completed since Run started */
    uint64 FrameCount = 0;

    /** Simulation time not yet covered by a fixed step, in seconds */
    float FixedStepAccumulator = 0.0f;
};
