#pragma once

#include "CoreMinimal.h"

// Draws each frame. Coordinates are screen pixels, with the origin at the top-left
// corner and Y pointing down
//
//     Renderer.SetClearColor(FColor{24, 26, 33});
//     Renderer.FillRect({100.0f, 100.0f}, {48.0f, 48.0f}, FColor::White());
class MRenderer final
{
public: // Functions
    /** Destroys the platform renderer */
    ~MRenderer();

    MRenderer(const MRenderer&) = delete;
    MRenderer& operator=(const MRenderer&) = delete;

    /** Sets the color that each frame starts with */
    void SetClearColor(FColor Color);

    /** Fills a rectangle. Position is its top-left corner, in pixels */
    void FillRect(FVector2 Position, FVector2 Size, FColor Color);

    /** The drawable area in pixels. Changes when the window is resized */
    [[nodiscard]] FVector2 GetOutputSize() const;

private:
    // The application creates the renderer, drives its frames and draws ImGui with it
    friend class MApplication;

    /** Creates the platform renderer for Window */
    [[nodiscard]] static TResult<TUniquePtr<MRenderer>> Create(struct SDL_Window& Window, bool bVSync);

    /** Constructor */
    explicit MRenderer(struct SDL_Renderer& InSdlRenderer);

    /** Clears the frame to the clear color */
    void BeginFrame();

    /** Shows the frame */
    void EndFrame();

    /** Saves what was drawn so far in this frame as a PNG image */
    TResult<void> SaveScreenshot(FStringView FilePath);

private: // Variables
    /** The platform renderer. The renderer owns and destroys it */
    struct SDL_Renderer* SdlRenderer = nullptr;

    /** The color that each frame starts with */
    FColor ClearColor = FColor::Black();
};
