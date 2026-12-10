#pragma once

#include "Commands/AuthoringCommandsTypes.h"
#include "Commands/MCommands.h"
#include "CoreMinimal.h"

// Every authoring command at once: the scene, world, asset and prefab commands, wired the same way for each tool
//
//     FAuthoringCommands::RegisterAll(Commands, {.GetScene = GetScene, .Assets = &Registry, .Types = &Types});
class FAuthoringCommands final
{
public: // Functions
    FAuthoringCommands() = delete;

    /** Registers the scene, world, asset and prefab commands in Commands, working on what Context gives */
    static void RegisterAll(MCommands& Commands, const FAuthoringCommandContext& Context);

    /** The asset commands' context taken from Context, for tools that read references outside a command */
    [[nodiscard]] static FAssetCommandContext MakeAssetContext(const FAuthoringCommandContext& Context);
};
