#pragma once

#include "CoreMinimal.h"

class MRegistries;

// Registries for tests: what a program gets at startup, with no window or GPU
//
//     const TUniquePtr<MRegistries> Registries = FTestRegistries::MakeWithLinkedModules();
//     CHECK(Registries->Get<MUIPanelRegistry>().FindDesc("Game.Debug"));
struct FTestRegistries final
{
    /** Registries that every module linked into the test registered into, then checked and frozen */
    [[nodiscard]] static TUniquePtr<MRegistries> MakeWithLinkedModules();
};
