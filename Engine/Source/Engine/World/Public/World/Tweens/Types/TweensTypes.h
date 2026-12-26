#pragma once

#include "Core/CoreMinimal.h"

// What a tween does at the end of each pass when it loops
enum class ETweenLoop : uint8
{
    Restart, // Starts again from the start
    Yoyo,    // Goes back the way it came, then forth again
};

// A handle to a tween STweensSubsystem runs; calls after the tween ends do nothing
struct FTweenHandle final
{
    /** The tween's number; 0 for none */
    uint64 Id = 0;

    /** True when it names a tween, running or ended */
    [[nodiscard]] bool IsValid() const { return Id != 0; }

    [[nodiscard]] bool operator==(const FTweenHandle& Other) const = default;
};
