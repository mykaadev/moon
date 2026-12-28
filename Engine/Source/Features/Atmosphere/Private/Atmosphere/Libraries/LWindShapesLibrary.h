#pragma once

#include "Core/CoreMinimal.h"
#include "World/Debug/Types/DebugTypes.h"

// Draws the wind sources of a world as lines, for the people who place them
class LWindShapesLibrary final
{
public: // Functions
    LWindShapesLibrary() = delete;

    /** Registers the wind sources overlay in Categories */
    static void RegisterCategory(class MDebugCategoryRegistry& Categories);

    /** Adds how far Source reaches, and arrows that show how the air moves in it: the longer, the faster */
    static void AddSource(TArray<FDebugShape>& Out, const struct FRenderWindSource& Source);

public: // Variables
    /** The overlay of the wind sources, as the console's show and the setting debug.Show write it */
    static constexpr FStringView Category = "wind.sources";
};
