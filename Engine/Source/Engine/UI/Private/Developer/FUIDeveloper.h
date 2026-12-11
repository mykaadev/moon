#pragma once

#include "CoreMinimal.h"

// The UI's tools for developers, which Shipping builds leave out: the UI inspector and its
// command
class FUIDeveloper final
{
public: // Functions
    FUIDeveloper() = delete;

    /** Registers the UI's developer commands in Registries */
    static void Register(class MRegistries& Registries);

private:
    /** Runs ui.inspect: opens or closes the inspector, or describes the widget at a point of the last frame */
    [[nodiscard]] static TResult<struct FCommandResult> RunInspect(const class MCommandArguments& Arguments);

    /** The point that "x,y" names, in pixels of the window */
    [[nodiscard]] static TResult<FVector2> ParsePoint(FStringView Text);
};
