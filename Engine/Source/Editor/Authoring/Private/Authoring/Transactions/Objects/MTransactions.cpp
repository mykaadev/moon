#include "Authoring/Transactions/Objects/MTransactions.h"

#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CUnreadObjectComponent.h"
#include "World/Registries/MComponentRegistry.h"

static constexpr FLogCategory LogTransactions = FLogCategory("Transactions");

MTransactions::MTransactions(MWorld& InWorld, const MComponentRegistry& InTypes)
    : World(InWorld), Types(InTypes)
{
}

MTransactions& MTransactions::FromCommands(const MCommandRegistry& Commands)
{
    MTransactions* const Transactions = dynamic_cast<MTransactions*>(Commands.GetHistory());
    ENGINE_CHECKF(Transactions != nullptr, "The commands record into no history of a world. Give them a world's MTransactions with SetHistory.");
    return *Transactions;
}

void MTransactions::Modify(FEntity Entity)
{
    if (!IsOpen() || !Entity.IsValid() || Entity.GetWorld() != &World)
    {
        return;
    }

    // The entity and its descendants, since destroying it takes them
    TArray<FEntity> Family = {Entity};
    for (int32 Index = 0; Index < Family.Num(); ++Index)
    {
        for (const FEntity Child : Family[Index].GetChildren())
        {
            if (!Child.HasComponent<CGeneratedComponent>())
            {
                Family.Add(Child);
            }
        }
    }
    for (const FEntity Member : Family)
    {
        if (!IsKept(Member))
        {
            Keep(Member, Capture(Member));
        }
    }
}

void MTransactions::Created(FEntity Entity)
{
    if (!IsOpen() || !Entity.IsValid() || Entity.GetWorld() != &World || IsKept(Entity))
    {
        return;
    }
    Keep(Entity, FEntityState());
}

TResult<void> MTransactions::Cancel()
{
    TArray<FEntityState> Kept = Before;
    const TResult<void> Done = MHistory::Cancel();

    // An entity that was removed came back as another one, so it is looked for again
    for (int32 Index = 0; IsOpen() && Index < Kept.Num(); ++Index)
    {
        if (Kept[Index].bAlive)
        {
            Keep(World.FindById(Kept[Index].Id), MoveTemp(Kept[Index]));
        }
    }
    return Done;
}

void MTransactions::Clear()
{
    Changes.Clear();
    MHistory::Clear();
}

TFunction<void(bool bBack)> MTransactions::TakeOwn()
{
    TArray<FEntityState> After;
    for (const FEntity Entity : OpenEntities)
    {
        After.Add(Entity.IsValid() ? Capture(Entity) : FEntityState());
    }
    OpenEntities.Clear();
    OpenNumbers.Clear();
    const TSharedPtr<FEntityStates> States = MakeShared<FEntityStates>(MoveTemp(Before), MoveTemp(After));
    Before.Clear();
    if (States->Before == States->After)
    {
        return {};
    }
    Touch(States->Before);
    Touch(States->After);
    return [this, States](bool bBack)
    {
        Apply(bBack ? States->Before : States->After, bBack ? States->After : States->Before);
    };
}

TOptional<TSet<FEntityId>> MTransactions::FindChangedSince(uint64 Since) const
{
    if (Since > GetChangeCount() || GetChangeCount() - Since > static_cast<uint64>(Changes.Num()))
    {
        return {};
    }
    TSet<FEntityId> Entities;
    for (int32 Index = Changes.Num() - static_cast<int32>(GetChangeCount() - Since); Index < Changes.Num(); ++Index)
    {
        for (const FEntityId Id : Changes[Index])
        {
            Entities.Add(Id);
        }
    }
    return Entities;
}

void MTransactions::AddChange()
{
    Changes.Add(MoveTemp(Touched));
    Touched.Clear();
    if (Changes.Num() > MaxTransactions)
    {
        Changes.RemoveAt(0);
    }
    MHistory::AddChange();
}

void MTransactions::Touch(const TArray<FEntityState>& States)
{
    for (const FEntityState& State : States)
    {
        // One that was made or removed has no id on one side
        if (State.bAlive)
        {
            Touched.Add(State.Id);
        }
    }
}

MTransactions::FEntityState MTransactions::Capture(FEntity Entity)
{
    ENGINE_CHECKF(!Entity.HasComponent<CGeneratedComponent>(),
        "'{}' was made by a subsystem or tool, which makes it again; an undo step keeps what made it instead.",
        Entity.GetName());
    if (!Entity.GetId().IsValid())
    {
        Entity.SetId(FEntityId::New());
    }
    FEntityState State;
    State.bAlive = true;
    State.Name = FString(Entity.GetName());
    State.Id = Entity.GetId();
    State.Folder = FString(Entity.GetFolder());
    if (const CPrefabLinkComponent* const Link = Entity.FindComponent<CPrefabLinkComponent>())
    {
        State.Link = *Link;
    }
    if (const CUnreadObjectComponent* const Unread = Entity.FindComponent<CUnreadObjectComponent>())
    {
        State.Unread = *Unread;
    }
    State.bActiveSelf = Entity.IsActiveSelf();
    if (const FEntity Parent = Entity.GetParent(); Parent.IsValid())
    {
        if (!Parent.GetId().IsValid())
        {
            Parent.SetId(FEntityId::New());
        }
        State.Parent = Parent.GetId();
    }
    for (const FComponentPart& Part : Types.GetParts(Entity))
    {
        FComponentState Component;
        Component.Struct = Part.Type->Struct;
        Component.Key = Part.Key;
        Component.Text = LPropertyTextLibrary::Write(*Part.Type->Struct, Part.Object);
        State.Components.Add(MoveTemp(Component));
    }
    return State;
}

void MTransactions::Apply(const TArray<FEntityState>& Wanted, const TArray<FEntityState>& Current)
{
    Touch(Wanted);
    Touch(Current);

    // Each entry's entity as it is now, found by the id it has now
    TArray<FEntity> Entities;
    for (const FEntityState& State : Current)
    {
        Entities.Add(State.bAlive ? World.FindById(State.Id) : FEntity());
    }

    // First the entities that must go, then the ones that must come back
    for (int32 Index = 0; Index < Wanted.Num(); ++Index)
    {
        if (!Wanted[Index].bAlive && Entities[Index].IsValid())
        {
            World.DestroyEntity(Entities[Index]);
        }
    }
    for (int32 Index = 0; Index < Wanted.Num(); ++Index)
    {
        if (Wanted[Index].bAlive && !Entities[Index].IsValid())
        {
            Entities[Index] = World.CreateEntity(Wanted[Index].Name);
        }
    }

    // Then the components, then the ids, and last the placement
    for (int32 Index = 0; Index < Wanted.Num(); ++Index)
    {
        if (Wanted[Index].bAlive && Entities[Index].IsValid())
        {
            ApplyComponents(Entities[Index], Wanted[Index]);
        }
    }
    for (int32 Index = 0; Index < Wanted.Num(); ++Index)
    {
        if (Wanted[Index].bAlive && Entities[Index].IsValid() && Entities[Index].GetId() != Wanted[Index].Id)
        {
            Entities[Index].SetId(Wanted[Index].Id);
        }
    }
    for (int32 Index = 0; Index < Wanted.Num(); ++Index)
    {
        if (Wanted[Index].bAlive && Entities[Index].IsValid())
        {
            ApplyPlacement(Entities[Index], Wanted[Index]);
        }
    }
    World.RefreshTransforms();
}

void MTransactions::ApplyComponents(FEntity Entity, const FEntityState& State)
{
    Entity.SetName(State.Name);
    TArray<FString> Keys;
    for (const FComponentState& Component : State.Components)
    {
        Keys.Add(Component.Key);
    }
    Types.SetParts(Entity, Keys);

    // Each kept component holds only what its text gives
    for (const FComponentState& Component : State.Components)
    {
        const TOptional<FComponentPart> Part = Types.FindPart(Entity, Component.Key);
        if (!Part.IsSet())
        {
            continue;
        }
        if (const TResult<void> Read = LPropertyTextLibrary::ReadOverDefaults(*Component.Struct, Part->Object, Component.Text);
            Read.IsError())
        {
            LLogLibrary::Error(LogTransactions, "'{}' cannot read back its {}: {}", State.Name,
                Component.Struct->DisplayName, Read.GetError().Message);
        }
    }
    Entity.MarkChanged();
    MComponentRegistry::ValidateBehaviors(Entity);
}

void MTransactions::ApplyPlacement(FEntity Entity, const FEntityState& State)
{
    if (Entity.GetFolder() != State.Folder)
    {
        Entity.SetFolder(State.Folder);
    }
    if (State.Link.IsSet())
    {
        Entity.FindOrAddComponent<CPrefabLinkComponent>() = *State.Link;
    }
    else
    {
        Entity.RemoveComponent<CPrefabLinkComponent>();
    }
    if (Entity.IsActiveSelf() != State.bActiveSelf)
    {
        Entity.SetActive(State.bActiveSelf);
    }
    const FEntity Parent = World.FindById(State.Parent);
    if (State.Parent.IsValid() && !Parent.IsValid())
    {
        LLogLibrary::Warning(LogTransactions, "'{}' cannot find its parent again.", State.Name);
    }
    if (Entity.GetParent() != Parent)
    {
        Entity.SetParent(Parent);
    }

    // After the parent, since a parent given takes the place of one that was missing
    if (State.Unread.IsSet())
    {
        Entity.FindOrAddComponent<CUnreadObjectComponent>() = *State.Unread;
    }
    else
    {
        Entity.RemoveComponent<CUnreadObjectComponent>();
    }
}

bool MTransactions::IsKept(FEntity Entity) const
{
    return OpenNumbers.Contains(Entity.GetNumber());
}

void MTransactions::Keep(FEntity Entity, FEntityState State)
{
    Before.Add(MoveTemp(State));
    OpenEntities.Add(Entity);
    OpenNumbers.Add(Entity.GetNumber());
}
