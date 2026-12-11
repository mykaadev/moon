#pragma once

#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"
#include "Modules/MRegistry.h"

// The debug categories that modules offer, which the program's debug drawing starts with. Two
// modules may offer a category of the same name, such as the 2D and the 3D colliders: the first
// one stays
//
//     void Register(MRegistries& Registries) override
//     {
//         Registries.Get<MDebugCategories>().Register({.Name = "ai.paths", .Label = "AI Paths", .Group = "Gameplay"});
//     }
class MDebugCategories final : public MRegistry
{
public: // Functions
    /** Adds Category, unless one with its name is there already */
    void Register(const FDebugCategory& Category);

    /** Every category, in the order they were registered */
    [[nodiscard]] const TArray<FDebugCategory>& GetAll() const { return Categories; }

private: // Variables
    /** Every category */
    TArray<FDebugCategory> Categories;
};
