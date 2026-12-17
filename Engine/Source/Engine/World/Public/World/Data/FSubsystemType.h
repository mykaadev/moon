#pragma once

#include "CoreMinimal.h"
#include "World/MSubsystem.h"
#include "World/WorldTypes.h"

// A subsystem that a module registers. A scene subsystem is made by each world when it needs it:
// at once when UsedWith is empty, or when one of those components is first added to the world. A
// session subsystem is made once, when the session starts, and runs in Group with every world,
// or in Phase with real time whether or not a world runs. Either finds the services it needs in
// its Initialize, through the session
//
//     FSubsystemType Flipbooks;
//     Flipbooks.Group = ETickGroup::Late;
//     Flipbooks.UsedWith = {&FReflection::GetStruct<FFlipbookComponent>()};
//     Types.RegisterSubsystem<MFlipbooks>(MoveTemp(Flipbooks));
//
//     FSubsystemType Music;
//     Music.Scope = ESubsystemScope::Session;
//     Music.Phase = EFramePhase::AfterWorld;
//     Types.RegisterSubsystem<MMusic>(MoveTemp(Music));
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

    /** True when the editor's worlds make it too: its OnEditUpdate runs between steps and its debug shapes draw */
    bool bInEditor = false;

    /** Makes the subsystem without arguments, which the registry sets */
    TFunction<TUniquePtr<MSubsystem>()> Create{};

    /** A key unique to its type, which the registry sets */
    const void* Key = nullptr;

    /** Its place among the registered types, which the registry sets: the order it runs in within its group */
    int32 Index = 0;
};
