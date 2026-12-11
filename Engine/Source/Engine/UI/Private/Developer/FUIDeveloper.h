#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

// The UI's tools for developers, which Shipping builds leave out: the UI inspector's panel and
// its command
class FUIDeveloper final
{
public: // Variables
    /** The id of the UI Inspector panel */
    static constexpr FName InspectorPanelId{"Debug.UIInspector"};

public: // Functions
    FUIDeveloper() = delete;

    /** Registers the UI Inspector panel, which Inspector draws, and the UI's developer commands and settings in Registries */
    static void Register(class MRegistries& Registries, class SUIInspectorPanel& Inspector);

private:
    /** Runs ui.inspect: opens or closes the inspector's panel in Panels, or describes and picks the widget at a point of the last frame */
    [[nodiscard]] static TResult<struct FCommandResult> RunInspect(class MUIPanelRegistry& Panels, class SUIInspectorPanel& Inspector,
        const class MCommandArguments& Arguments);

    /** Runs ui.pick: opens the inspector's panel in Panels and starts a pick, or ends the pick going on */
    [[nodiscard]] static TResult<struct FCommandResult> RunPick(class MUIPanelRegistry& Panels, class SUIInspectorPanel& Inspector);

    /** Runs ui.style: changes a style token the UI inspector shows, or puts one or all back */
    [[nodiscard]] static TResult<struct FCommandResult> RunStyle(class SUIInspectorPanel& Inspector, const class MCommandArguments& Arguments);

    /** The point that "x,y" names, in pixels of the window */
    [[nodiscard]] static TResult<FVector2> ParsePoint(FStringView Text);
};
