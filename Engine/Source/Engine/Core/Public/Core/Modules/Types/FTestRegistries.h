#pragma once

#include "Core/CoreMinimal.h"

class MRegistries;

// Registries for tests, as at startup, with no window or GPU
struct FTestRegistries final
{
    /** Registries that every module linked into the test registered into, then checked and frozen */
    [[nodiscard]] static TUniquePtr<MRegistries> MakeWithLinkedModules();

    /** Registries of every linked module, made once and kept until the test program ends */
    [[nodiscard]] static const MRegistries& GetLinked();
};
