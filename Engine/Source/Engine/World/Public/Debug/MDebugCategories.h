#pragma once

#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"
#include "Modules/TKeyedRegistry.h"

// The debug categories that modules offer, which the program's debug drawing starts with. A name
// belongs to one module: a second category of the same name stops registration. The categories
// that the 2D and the 3D physics share are registered once, here
//
//     void Register(MRegistries& Registries) override
//     {
//         Registries.GetRegistry<MDebugCategories>().Register({.Name = "ai.paths", .Label = "AI Paths", .Group = "Gameplay"});
//     }
class MDebugCategories final : public TKeyedRegistry<FDebugCategory, &FDebugCategory::Name>
{
public: // Functions
    /** Registers the categories that the 2D and the 3D physics draw in, in the colors of the debug drawing board */
    void RegisterPhysics();

public: // Variables
    /** The physics' category names, as the console's show and the setting debug.Show write them */
    static constexpr FStringView Colliders = "colliders";
    static constexpr FStringView Bodies = "bodies";
    static constexpr FStringView Triggers = "triggers";
    static constexpr FStringView Contacts = "contacts";
    static constexpr FStringView Velocities = "velocities";
};
