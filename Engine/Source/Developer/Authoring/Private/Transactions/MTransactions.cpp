#include "Transactions/MTransactions.h"

#include "Profiling/Library/FTrace.h"
#include "Reflection/Library/FPropertyText.h"
#include "Components/MComponentRegistry.h"
#include "Components/Data/Components.h"

static constexpr FLogCategory LogTransactions{"Transactions"};

MTransactions::MTransactions(MWorld& InWorld, const MComponentRegistry& InTypes)
    : World(InWorld), Types(InTypes)
{
}

MTransactions::~MTransactions()
{
    ENGINE_CHECKF(Depth == 0, "A transaction was still open when its history was destroyed.");
}

void MTransactions::Begin(FStringView Title, EChangeSource Source)
{
    if (Depth == 0)
    {
        Open = FRecord{.Info = {.Title = FString(Title), .Source = Source, .Time = static_cast<double>(FTrace::Now()) * 1.0e-9}};
    }
    ++Depth;
}

void MTransactions::Modify(MEntity Entity)
{
    if (Depth == 0 || !Entity.IsValid() || Entity.GetWorld() != &World)
    {
        return;
    }

    // The entity and everything under it, since destroying it takes its children along
    TArray<MEntity> Family{Entity};
    World.Each<FNameComponent>(
        [&Family, Entity](MEntity Other, FNameComponent&)
        {
            for (MEntity Parent = Other.GetParent(); Parent.IsValid(); Parent = Parent.GetParent())
            {
                if (Parent == Entity)
                {
                    Family.Add(Other);
                    return;
                }
            }
        });
    for (const MEntity Member : Family)
    {
        if (!IsKept(Member.GetNumber()))
        {
            Open.Before.Add(Capture(Member.GetNumber()));
        }
    }
}

void MTransactions::Created(MEntity Entity)
{
    if (Depth == 0 || !Entity.IsValid() || Entity.GetWorld() != &World || IsKept(Entity.GetNumber()))
    {
        return;
    }
    Open.Before.Add(FEntityState{.Number = Entity.GetNumber()});
}

void MTransactions::AddCommand(FStringView Line)
{
    if (Depth > 0)
    {
        Open.Info.Commands.Add(FString(Line));
    }
}

void MTransactions::End()
{
    ENGINE_CHECKF(Depth > 0, "MTransactions::End was called without Begin.");
    if (--Depth > 0)
    {
        return;
    }

    // Kept only when an entity changed
    bool bChanged = false;
    for (const FEntityState& Before : Open.Before)
    {
        Open.After.Add(Capture(Before.Number));
        bChanged = bChanged || !(Open.After.Last() == Before);
    }
    if (!bChanged)
    {
        Open = FRecord();
        return;
    }
    Records.SetNum(DoneCount);
    Records.Add(MoveTemp(Open));
    Open = FRecord();
    if (Records.Num() > MaxTransactions)
    {
        Records.RemoveAt(0);
    }
    DoneCount = Records.Num();
    ++ChangeCount;
}

bool MTransactions::Undo()
{
    while (Depth > 0)
    {
        End();
    }
    if (!CanUndo())
    {
        return false;
    }
    --DoneCount;
    Apply(Records[DoneCount].Before);
    ++ChangeCount;
    return true;
}

bool MTransactions::Redo()
{
    if (Depth > 0 || !CanRedo())
    {
        return false;
    }
    Apply(Records[DoneCount].After);
    ++DoneCount;
    ++ChangeCount;
    return true;
}

const FTransactionInfo& MTransactions::GetInfo(int32 Index) const
{
    return Records[Index].Info;
}

void MTransactions::Clear()
{
    Records.SetNum(0);
    DoneCount = 0;
    ++ChangeCount;
}

MTransactions::FEntityState MTransactions::Capture(uint32 Number) const
{
    FEntityState State{.Number = Number};
    const MEntity Entity = World.GetEntity(Number);
    if (!Entity.IsValid())
    {
        return State;
    }
    State.bAlive = true;
    State.Name = FString(Entity.GetName());
    State.Id = Entity.GetId();
    State.Folder = FString(Entity.GetFolder());
    if (const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>())
    {
        State.Prefab = Link->Prefab;
        State.PrefabPath = Link->Path;
        State.PrefabRoot = Link->Root;
    }
    State.bActiveSelf = Entity.IsActiveSelf();
    if (const MEntity Parent = Entity.GetParent(); Parent.IsValid())
    {
        State.bHasParent = true;
        State.ParentNumber = Parent.GetNumber();
    }
    for (const FComponentType& Type : Types.GetTypes())
    {
        if (const void* const Component = Type.Find(Entity))
        {
            State.Components.Add({.Struct = Type.Struct, .Text = FPropertyText::Write(*Type.Struct, Component)});
        }
    }
    return State;
}

void MTransactions::Apply(const TArray<FEntityState>& States)
{
    // First the entities that must go, then the ones that must come back
    for (const FEntityState& State : States)
    {
        if (!State.bAlive)
        {
            World.DestroyEntity(World.GetEntity(State.Number));
        }
    }
    for (const FEntityState& State : States)
    {
        if (State.bAlive && !World.GetEntity(State.Number).IsValid() && !World.RestoreEntity(State.Number, State.Name).IsValid())
        {
            FLog::Warning(LogTransactions, "'{}' cannot come back: another entity has its number.", State.Name);
        }
    }

    // Then the components: each property that is kept goes back to its default, then reads the text
    for (const FEntityState& State : States)
    {
        const MEntity Entity = World.GetEntity(State.Number);
        if (!State.bAlive || !Entity.IsValid())
        {
            continue;
        }
        for (const FComponentType& Type : Types.GetTypes())
        {
            const FComponentState* Wanted = nullptr;
            for (const FComponentState& Component : State.Components)
            {
                Wanted = Component.Struct == Type.Struct ? &Component : Wanted;
            }
            if (Wanted == nullptr)
            {
                Type.Remove(Entity);
                continue;
            }
            if (Type.Find(Entity) == nullptr)
            {
                Type.Add(Entity);
            }
            void* const Component = Type.Find(Entity);
            for (const FPropertyInfo& Property : Type.Struct->Properties)
            {
                if (!Property.bTransient)
                {
                    FReflection::ResetToDefault(*Type.Struct, Property, Component);
                }
            }
            if (const TResult<void> Read = FPropertyText::Read(*Type.Struct, Component, Wanted->Text); Read.IsError())
            {
                FLog::Error(LogTransactions, "'{}' cannot read back its {}: {}", State.Name, Type.Struct->DisplayName, Read.GetError().Message);
            }
        }
        MComponentRegistry::Validate(Entity);
    }

    // Last the ids and the parents, once every entity exists
    for (const FEntityState& State : States)
    {
        const MEntity Entity = World.GetEntity(State.Number);
        if (!State.bAlive || !Entity.IsValid())
        {
            continue;
        }
        if (Entity.GetId() != State.Id)
        {
            Entity.SetId(State.Id);
        }
        if (Entity.GetFolder() != State.Folder)
        {
            Entity.SetFolder(State.Folder);
        }
        if (State.Prefab.IsValid())
        {
            if (FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>())
            {
                *Link = {.Prefab = State.Prefab, .Path = State.PrefabPath, .Root = State.PrefabRoot};
            }
            else
            {
                Entity.Add<FPrefabLinkComponent>({.Prefab = State.Prefab, .Path = State.PrefabPath, .Root = State.PrefabRoot});
            }
        }
        else if (Entity.Has<FPrefabLinkComponent>())
        {
            Entity.Remove<FPrefabLinkComponent>();
        }
        if (Entity.IsActiveSelf() != State.bActiveSelf)
        {
            Entity.SetActive(State.bActiveSelf);
        }
        const MEntity Parent = State.bHasParent ? World.GetEntity(State.ParentNumber) : MEntity();
        if (Entity.GetParent() != Parent)
        {
            Entity.SetParent(Parent);
        }
    }
    World.RefreshTransforms();
}

bool MTransactions::IsKept(uint32 Number) const
{
    for (const FEntityState& State : Open.Before)
    {
        if (State.Number == Number)
        {
            return true;
        }
    }
    return false;
}
