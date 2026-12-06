#pragma once

#include "CoreMinimal.h"

// The program's window: resizable, sharp on high-density displays, and closed when the object
// goes. The platform layer must be started first
//
//     TResult<TUniquePtr<MWindow>> Window = MWindow::Create("Moon Miner", 1280, 720, MRenderer::GetWindowFlags());
//     const FVector2 Pixels = Window.GetValue()->GetSizeInPixels();
class MWindow final
{
public: // Functions
    /** Opens a window titled Title, Width by Height points large, with the platform's window flags Flags added, such as the ones the renderer needs */
    [[nodiscard]] static TResult<TUniquePtr<MWindow>> Create(const FString& Title, int32 Width, int32 Height, uint64 Flags);

    /** Closes the window */
    ~MWindow();

    MWindow(const MWindow&) = delete;
    MWindow& operator=(const MWindow&) = delete;

    /** The size of the window's drawable area, in pixels */
    [[nodiscard]] FVector2 GetSizeInPixels() const;

    /** True while the window is minimized */
    [[nodiscard]] bool IsMinimized() const;

    /** The platform's window, for the code that talks to the platform directly: the GPU surface, the UI's input and the native dialogs */
    [[nodiscard]] struct SDL_Window* GetPlatformHandle() const { return Handle; }

private:
    /** A window of the platform's window InHandle */
    explicit MWindow(struct SDL_Window* InHandle);

private: // Variables
    /** The platform's window */
    struct SDL_Window* Handle = nullptr;
};
