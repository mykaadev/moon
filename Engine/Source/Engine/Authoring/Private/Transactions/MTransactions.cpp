#include "Transactions/MTransactions.h"

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Profiling/Library/FTrace.h"
#include "Reflection/Library/FPropertyText.h"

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
        const double Seconds = static_cast<double>(FTrace::Now()) * 1.0e-9;
        Open = FRecord{.Info = {.Title = FString(Title), .Source = Source, .Time = Seconds}};
    }
    ++Depth;
}

void MTransactions::Modify(MEntity Entity)
{
    if (Depth == 0 || !Entity.IsValid() || Entity.GetWorld() != &World)
    {
        return;
    }

    // The entity and everything under it, since destroying it takes its children along; generated
    // entities are left out, since what made them makes them again
    TArray<MEntity> Family{Entity};
    for (int32 Index = 0; Index < Family.Num(); ++Index)
    {
        for (const MEntity Child : Family[Index].GetChildren())
        {
            if (!Child.Has<FGeneratedComponent>())
            {
                Family.Add(Child);
            }
        }
    }
    for (const MEntity Member : Family)
    {
        if (!IsKept(Member))
        {
            Open.Before.Add(Capture(Member));
            OpenEntities.Add(Member);
        }
    }
}

void MTransactions::Created(MEntity Entity)
{
    if (Depth == 0 || !Entity.IsValid() || Entity.GetWorld() != &World || IsKept(Entity))
    {
        return;
    }
    Open.Before.Add(FEntityState());
    OpenEntities.Add(Entity);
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
    for (int32 Index = 0; Index < Open.Before.Num(); ++Index)
    {
        Open.After.Add(OpenEntities[Index].IsValid() ? Capture(OpenEntities[Index]) : FEntityState());
        bChanged = bChanged || !(Open.After.Last() == Open.Before[Index]);
    }
    OpenEntities.Clear();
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
    Apply(Records[DoneCount].Before, Records[DoneCount].After);
    ++ChangeCount;
    return true;
}

bool MTransactions::Redo()
{
    if (Depth > 0 || !CanRedo())
    {
        return false;
    }
    Apply(Records[DoneCount].After, Records[DoneCount].Before);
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

MTransactions::FEntityState MTransactions::Capture(MEntity Entity)
{
    ENGINE_CHECKF(!Entity.Has<FGeneratedComponent>(),
        "'{}' was made by a subsystem or tool, which makes it again; an undo step keeps what made it instead.",
        Entity.GetName());
    if (!Entity.GetId().IsValid())
    {
        Entity.SetId(FEntityId::New());
    }
    FEntityState State{
        .bAlive = true, .Name = FString(Entity.GetName()), .Id = Entity.GetId(), .Folder = FString(Entity.GetFolder())};
    if (const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>())
    {
        State.Prefab = Link->Prefab;
        State.PrefabPath = Link->Path;
        State.PrefabRoot = Link->Root;
    }
    State.bActiveSelf = Entity.IsActiveSelf();
    if (const MEntity Parent = Entity.GetParent(); Parent.IsValid())
    {
        if (!Parent.GetId().IsValid())
        {
            Parent.SetId(FEntityId::New());
        }
        State.Parent = Parent.GetId();
    }
    for (const FComponentPart& Part : Types.GetParts(Entity))
    {
        const FString Text = FPropertyText::Write(*Part.Type->Struct, Part.Object);
        State.Components.Add({.Struct = Part.Type->Struct, .Key = Part.Key, .Text = Text});
    }
    return State;
}

void MTransactions::Apply(const TArray<FEntityState>& Wanted, const TArray<FEntityState>& Current)
{
    // Each entry's entity as it is now, found by the id it has now
    TArray<MEntity> Entities;
    for (const FEntityState& State : Current)
    {
        Entities.Add(State.bAlive ? World.FindById(State.Id) : MEntity());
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

    // Then the components: each property that is kept goes back to its default, then reads the text
    for (int32 Index = 0; Index < Wanted.Num(); ++Index)
    {
        const FEntityState& State = Wanted[Index];
        const MEntity Entity = Entities[Index];
        if (!State.bAlive || !Entity.IsValid())
        {
            continue;
        }
        Entity.Edit<FNameComponent>().Name = State.Name;
        TArray<FString> Keys;
        for (const FComponentState& Component : State.Components)
        {
            Keys.Add(Component.Key);
        }
        Types.SetParts(Entity, Keys);
        for (const FComponentState& Component : State.Components)
        {
            const TOptional<FComponentPart> Part = Types.FindPart(Entity, Component.Key);
            if (!Part.IsSet())
            {
                continue;
            }
            for (const FPropertyInfo& Property : Component.Struct->Properties)
            {
                if (!Property.bTransient)
                {
                    FReflection::ResetToDefault(*Component.Struct, Property, Part->Object);
                }
            }
            if (const TResult<void> Read = FPropertyText::Read(*Component.Struct, Part->Object, Component.Text);
                Read.IsError())
            {
                FLog::Error(LogTransactions, "'{}' cannot read back its {}: {}", State.Name,
                    Component.Struct->DisplayName, Read.GetError().Message);
            }
        }
        Entity.MarkChanged();
        MComponentRegistry::Validate(Entity);
    }

    // Then the ids, so that the parents can be found by theirs
    for (int32 Index = 0; Index < Wanted.Num(); ++Index)
    {
        if (Wanted[Index].bAlive && Entities[Index].IsValid() && Entities[Index].GetId() != Wanted[Index].Id)
        {
            Entities[Index].SetId(Wanted[Index].Id);
        }
    }

    // Last the folders, links, switches and parents
    for (int32 Index = 0; Index < Wanted.Num(); ++Index)
    {
        const FEntityState& State = Wanted[Index];
        const MEntity Entity = Entities[Index];
        if (!State.bAlive || !Entity.IsValid())
        {
            continue;
        }
        if (Entity.GetFolder() != State.Folder)
        {
            Entity.SetFolder(State.Folder);
        }
        if (State.Prefab.IsValid())
        {
            if (FPrefabLinkComponent* const Link = Entity.FindToEdit<FPrefabLinkComponent>())
            {
                *Link = {.Prefab = State.Prefab, .Path = State.PrefabPath, .Root = State.PrefabRoot};
            }
            else
            {
                Entity.Add<FPrefabLinkComponent>(
                    {.Prefab = State.Prefab, .Path = State.PrefabPath, .Root = State.PrefabRoot});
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
        const MEntity Parent = World.FindById(State.Parent);
        if (State.Parent.IsValid() && !Parent.IsValid())
        {
            FLog::Warning(LogTransactions, "'{}' cannot find its parent again.", State.Name);
        }
        if (Entity.GetParent() != Parent)
        {
            Entity.SetParent(Parent);
        }
    }
    World.RefreshTransforms();
}

bool MTransactions::IsKept(MEntity Entity) const
{
    return OpenEntities.Contains(Entity);
}
