#pragma once

#include "CoreMinimal.h"
#include "Platform/PlatformTypes.h"

// The small window that shows while a program starts: the moon, what opens, and the step it is at. It has
// a thread of its own, so it moves while the program loads, and the start does not wait for it.
// Only Windows has one for now
//
//     TUniquePtr<MSplash> Splash = MSplash::Open(Desc);
//     Splash->SetStep("Finding the assets", 0.5f);
//     Splash.Reset();   // closes it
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
