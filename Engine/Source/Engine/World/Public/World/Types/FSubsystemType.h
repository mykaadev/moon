#pragma once

#include "Core/CoreMinimal.h"
#include "World/Subsystems/SSubsystem.h"
#include "World/Types/WorldTypes.h"

// A subsystem a module registers, made per world or once for the whole session
struct FSubsystemType final
{
public: // Variables
    /** Whether each world makes it or the session makes one */
    ESubsystemScope Scope = ESubsystemScope::World;

    /** When it runs in a world's step */
    ETickGroup Group = ETickGroup::PrePhysics;

    /** True to run after the others of its Group, whichever module they come from */
    bool bLast = false;

    /** The keys of the subsystems it runs after, which RunAfter adds */
    TArray<const void*> After;

    /** For a session subsystem, the frame phase it runs in through OnFrame instead of a world's Group */
    TOptional<EFramePhase> Phase;

    /** The components that make a world need it; empty for every world */
    TArray<const struct FStructInfo*> UsedWith;

    /** True when the editor's worlds make it too, running its OnEditUpdate */
    bool bInEditor = false;

    /** Makes the subsystem without arguments, which the registry sets */
    TFunction<TUniquePtr<SSubsystem>()> Create{};

    /** A key unique to its type, which the registry sets */
    const void* Key = nullptr;

    /** Its place among the registered types, which the registry sets */
    int32 Index = 0;

public: // Functions
    /** Starts it, and runs it in its Group, after OtherType, whichever of them is registered first */
    template <typename OtherType>
    void RunAfter()
    {
        static_assert(TIsDerivedFrom<OtherType, SSubsystem>, "RunAfter takes a class that derives from SSubsystem.");
        After.Add(&SubsystemTypeKey<OtherType>);
    }

    /** Its place in the order in which subsystems run */
    [[nodiscard]] int32 GetOrder() const { return bLast ? Index + LastOrder : Index; }

private: // Variables
    /** Above the place of any type that is not a last one */
    static constexpr int32 LastOrder = 1000000;
};
