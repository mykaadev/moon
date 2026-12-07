#pragma once

#include "CoreMinimal.h"
#include "World/MSubsystem.h"
#include "World/WorldTypes.h"

// A scene subsystem that a module registers, so each world makes it when it needs it: at once
// when UsedWith is empty, or when one of those components is first added to the world
//
//     Types.RegisterSubsystem<MFlipbooks>({
//         .Group = ETickGroup::Late,
//         .UsedWith = {&FReflection::GetStruct<FFlipbookComponent>()},
//         .Create = [Assets]() { return MakeUnique<MFlipbooks>(*Assets); },
//     });
//     Types.RegisterSubsystem<MTweens>({.Group = ETickGroup::Late});
struct FSubsystemType final
{
    /** When it runs */
    ETickGroup Group = ETickGroup::PrePhysics;

    /** The components that make a world need it; empty for every world */
    TArray<const struct FStructInfo*> UsedWith{};

    /** True when the editor's worlds run it too, between steps, through its OnEditUpdate */
    bool bInEditor = false;

    /** Makes the subsystem; when empty, the registry makes it without arguments */
    TFunction<TUniquePtr<MSubsystem>()> Create{};

    /** A key unique to its type, which the registry sets */
    const void* Key = nullptr;

    /** Its place among the registered types, which the registry sets: the order it runs in within its group */
    int32 Index = 0;
};
