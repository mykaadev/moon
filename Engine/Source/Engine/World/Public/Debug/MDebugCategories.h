#pragma once

#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"
#include "Modules/TKeyedRegistry.h"

// The debug categories modules offer; a second category of the same name stops registration
class MDebugCategories final : public TKeyedRegistry<FDebugCategory, &FDebugCategory::Name>
{
public: // Functions
    /** Registers the categories that the 2D and the 3D physics draw in */
    void RegisterPhysics();

public: // Variables
    /** The physics' category names, as the console's show and the setting debug.Show write them */
    static constexpr FStringView Colliders = "colliders";
    static constexpr FStringView Bodies = "bodies";
    static constexpr FStringView Triggers = "triggers";
    static constexpr FStringView Contacts = "contacts";
    static constexpr FStringView Velocities = "velocities";
};
