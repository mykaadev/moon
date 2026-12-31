#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/FDetailValues.h"

// The engine's own detail rules, and what all rules give in a view
class LDetailRulesLibrary final
{
public: // Functions
    LDetailRulesLibrary() = delete;

    /** Adds the engine's rules to Rules, which has none yet: Default first, then Foliage for what the wind moves */
    static void RegisterRules(class MDetailRulesRegistry& Rules);

    /** What each of Rules gives in View, in their order */
    [[nodiscard]] static TArray<FDetailValues> GetValues(const class MDetailRulesRegistry& Rules, const struct FSceneView& View);

public: // Variables
    /** The rules of what no others are for, and those of plants */
    static constexpr FName Default = "Default";
    static constexpr FName Foliage = "Foliage";
};
