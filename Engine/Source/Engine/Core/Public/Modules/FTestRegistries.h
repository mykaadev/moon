#pragma once

#include "CoreMinimal.h"

class MRegistries;

// Registries for tests: what a program gets at startup, with no window or GPU
//
//     const TUniquePtr<MRegistries> Registries = FTestRegistries::MakeWithLinkedModules();
//     CHECK(Registries->GetRegistry<MUIPanelRegistry>().FindDesc(PanelId));
//     MAssetRegistry::Create(Content, FTestRegistries::GetLinked().GetSubsystem<MAssetTypes>());
struct FTestRegistries final
{
    /** Registries that every module linked into the test registered into, then checked and frozen */
    [[nodiscard]] static TUniquePtr<MRegistries> MakeWithLinkedModules();

    /** Registries of every linked module, made on the first call and kept until the test program ends, for what must
     *  outlive a test, such as the asset types an asset registry reads */
    [[nodiscard]] static const MRegistries& GetLinked();
};
