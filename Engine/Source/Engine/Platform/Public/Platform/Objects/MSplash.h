#pragma once

#include "Core/CoreMinimal.h"
#include "Platform/Types/PlatformTypes.h"

// The small window shown while a program starts, on its own thread; Windows only for now
class MSplash final
{
public: // Functions
    /** Opens the splash and returns at once. Null where there is none */
    [[nodiscard]] static TUniquePtr<MSplash> Open(const FSplashDesc& Desc);

    /** Closes the splash */
    ~MSplash();

    MSplash(const MSplash&) = delete;
    MSplash& operator=(const MSplash&) = delete;

    /** Says what the program does now, and how much of the start is done, from 0 to 1 */
    void SetStep(FStringView Text, float Progress);

private: // Functions
    /** Constructor. Starts the thread */
    explicit MSplash(const FSplashDesc& Desc);

private: // Variables
    /** What the program and the thread of the window share */
    TUniquePtr<struct FSplashState> State;
};
