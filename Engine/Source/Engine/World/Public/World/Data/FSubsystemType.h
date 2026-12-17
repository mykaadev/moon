#pragma once

#include "CoreMinimal.h"
#include "World/MSubsystem.h"
#include "World/WorldTypes.h"

// A subsystem a module registers, made per world or once for the whole session
struct FSubsystemType final
{
    /** Whether each world makes it or the session makes one */
    ESubsystemScope Scope = ESubsystemScope::World;

    /** When it runs in a world's step */
    ETickGroup Group = ETickGroup::PrePhysics;

    /** For a session subsystem, the frame phase it runs in through OnFrame instead of a world's Group */
    TOptional<EFramePhase> Phase;

    /** The components that make a world need it; empty for every world */
    TArray<const struct FStructInfo*> UsedWith;

    /** True when the editor's worlds make it too, running its OnEditUpdate */
    bool bInEditor = false;

    /** Makes the subsystem without arguments, which the registry sets */
    TFunction<TUniquePtr<MSubsystem>()> Create{};

    /** A key unique to its type, which the registry sets */
    const void* Key = nullptr;

    /** Its place among the registered types, which the registry sets */
    int32 Index = 0;
};
