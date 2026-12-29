#pragma once

#include "Authoring/Transactions/Objects/MHistory.h"
#include "Core/CoreMinimal.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CUnreadObjectComponent.h"
#include "World/Objects/MWorld.h"

// The undo history of one world: a history that also takes back what changed in the world's entities
class MTransactions final : public MHistory
{
public: // Functions
    /** The history of InWorld's changes, keeping the components that InTypes lists */
    MTransactions(MWorld& InWorld, const class MComponentRegistry& InTypes);

    /** The history that Commands record into; checks that it is a world's transactions */
    [[nodiscard]] static MTransactions& FromCommands(const class MCommandRegistry& Commands);

    /** Keeps the state of Entity and its children before they change */
    void Modify(FEntity Entity);

    /** Notes that Entity, just made, did not exist before, so undoing removes it */
    void Created(FEntity Entity);

    /** Cancels as every history does. The transactions around it still know the entities that they told of */
    TResult<void> Cancel() override;

    /** Forgets every transaction */
    void Clear() override;

    /** The world whose changes it keeps */
    [[nodiscard]] MWorld& GetWorld() const { return World; }

    /** The entities that changed since the change count was Since; not set when that is no longer known */
    [[nodiscard]] TOptional<TSet<FEntityId>> FindChangedSince(uint64 Since) const;

protected: // Functions
    /** The entities of the open transaction, as they were and as they are now */
    [[nodiscard]] TFunction<void(bool bBack)> TakeOwn() override;

    /** Counts a change of the entities that changed last */
    void AddChange() override;

private: // Types
    /** One component of an entity, as text */
    struct FComponentState
    {
        /** The component's type */
        const struct FStructInfo* Struct = nullptr;

        /** Its name on the entity, such as "Sprite" or "Spinner-2" */
        FString Key;

        /** Its values that differ from the defaults */
        FString Text;

        [[nodiscard]] bool operator==(const FComponentState& Other) const = default;
    };

    /** An entity at one moment */
    struct FEntityState
    {
        /** False when the entity did not exist */
        bool bAlive = false;

        /** The name, to make the entity again */
        FString Name;

        /** The lasting id */
        FEntityId Id;

        /** The Outliner folder */
        FString Folder;

        /** Its link to its prefab, whole; not set when it is not part of an instance */
        TOptional<CPrefabLinkComponent> Link;

        /** What its object file says that the scene could not use; not set when there is nothing */
        TOptional<CUnreadObjectComponent> Unread;

        /** The entity's own switch */
        bool bActiveSelf = true;

        /** The parent's lasting id; invalid when it has no parent */
        FEntityId Parent;

        /** The registered components */
        TArray<FComponentState> Components;

        [[nodiscard]] bool operator==(const FEntityState& Other) const = default;
    };

    /** The entities of a transaction */
    struct FEntityStates
    {
        /** Each entity before the change */
        TArray<FEntityState> Before;

        /** Each entity after it, in the same order */
        TArray<FEntityState> After;
    };

private: // Functions
    /** The state of Entity now, giving it and its parent lasting ids when they have none */
    [[nodiscard]] FEntityState Capture(FEntity Entity);

    /** Makes the entities that are as Current be as Wanted, entry by entry */
    void Apply(const TArray<FEntityState>& Wanted, const TArray<FEntityState>& Current);

    /** Gives Entity the name and components State keeps */
    void ApplyComponents(FEntity Entity, const FEntityState& State);

    /** Gives Entity the folder, prefab link, switch and parent State keeps */
    void ApplyPlacement(FEntity Entity, const FEntityState& State);

    /** Adds the entities of States to those that the change under way touches */
    void Touch(const TArray<FEntityState>& States);

    /** True when the open transaction already keeps Entity */
    [[nodiscard]] bool IsKept(FEntity Entity) const;

    /** Keeps State as what Entity was before the open transaction */
    void Keep(FEntity Entity, FEntityState State);

private: // Variables
    /** The world */
    MWorld& World;

    /** The component types to keep */
    const class MComponentRegistry& Types;

    /** Each entity of the open transaction before the change */
    TArray<FEntityState> Before;

    /** The entities of the open transaction, in the order of its states */
    TArray<FEntity> OpenEntities;

    /** Their numbers, to find one among many at once */
    TSet<uint32> OpenNumbers;

    /** The entities that the change under way touches */
    TSet<FEntityId> Touched;

    /** The entities of each of the latest changes, the oldest first; the last made the change count what it is */
    TArray<TSet<FEntityId>> Changes;
};
