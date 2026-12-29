#include "Authoring/Transactions/Objects/MTransactions.h"

#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Profiling/Libraries/LTraceLibrary.h"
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
    ICommandHistory* const History = Commands.GetHistory();
    ENGINE_CHECKF(History != nullptr, "The commands record into no history. Give them one with SetHistory.");
    MTransactions* const Transactions = dynamic_cast<MTransactions*>(History);
    ENGINE_CHECKF(Transactions != nullptr, "The commands record into a history that has no world. Give them a world's MTransactions.");
    return *Transactions;
}

MTransactions::~MTransactions()
{
    // A history closed mid-change leaves that change in the world but out of any history
    if (Depth > 0)
    {
        LLogLibrary::Warning(LogTransactions, "'{}' is dropped from the history: the history closed before it ended.", Open.Info.Title);
    }
}

void MTransactions::Begin(FStringView Title, EChangeSource Source)
{
    if (Depth == 0)
    {
        Open = FRecord();
        Open.Info.Title = FString(Title);
        Open.Info.Source = Source;
        Open.Info.Time = static_cast<double>(LTraceLibrary::Now()) * 1.0e-9;
    }
    ++Depth;
}

void MTransactions::Modify(FEntity Entity)
{
    if (Depth == 0 || !Entity.IsValid() || Entity.GetWorld() != &World)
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
    if (Depth == 0 || !Entity.IsValid() || Entity.GetWorld() != &World || IsKept(Entity))
    {
        return;
    }
    Keep(Entity, FEntityState());
}

void MTransactions::AddStep(FTransactionStep Step)
{
    if (Depth > 0)
    {
        Open.Steps.Add(MoveTemp(Step));
    }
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

    // Kept only if an entity changed or an outside step was made
    Open.After = CaptureOpen();
    const bool bChanged = !Open.Steps.IsEmpty() || !(Open.After == Open.Before);
    OpenEntities.Clear();
    OpenNumbers.Clear();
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
    AddChange(Records.Last());
}

TResult<void> MTransactions::Cancel()
{
    if (Depth == 0)
    {
        return {};
    }
    FRecord Dropped = MoveTemp(Open);
    Dropped.After = CaptureOpen();
    Open = FRecord();
    Open.Info.Title = Dropped.Info.Title;
    Open.Info.Source = Dropped.Info.Source;
    Open.Info.Time = Dropped.Info.Time;
    OpenEntities.Clear();
    OpenNumbers.Clear();
    --Depth;

    // A step that cannot be taken back stays made
    const TResult<void> Done = RunSteps(Dropped, true);
    Apply(Dropped.Before, Dropped.After);

    // An entity that was removed came back as another one, so whoever keeps entities looks again
    if (!Dropped.Steps.IsEmpty() || !(Dropped.After == Dropped.Before))
    {
        AddChange(Dropped);
    }

    // The transactions around it still have the entities that they told of, so what these change from now on can be undone
    for (int32 Index = 0; Depth > 0 && Index < Dropped.Before.Num(); ++Index)
    {
        if (Dropped.Before[Index].bAlive)
        {
            Keep(World.FindById(Dropped.Before[Index].Id), MoveTemp(Dropped.Before[Index]));
        }
    }
    return Done;
}

TArray<MTransactions::FEntityState> MTransactions::CaptureOpen()
{
    TArray<FEntityState> States;
    for (const FEntity Entity : OpenEntities)
    {
        States.Add(Entity.IsValid() ? Capture(Entity) : FEntityState());
    }
    return States;
}

TResult<void> MTransactions::Undo()
{
    while (Depth > 0)
    {
        End();
    }
    if (!CanUndo())
    {
        return MakeError("There is nothing to undo.");
    }
    ENGINE_RETURN_IF_ERROR(RunSteps(Records[DoneCount - 1], true));
    --DoneCount;
    Apply(Records[DoneCount].Before, Records[DoneCount].After);
    AddChange(Records[DoneCount]);
    return {};
}

TResult<void> MTransactions::Redo()
{
    if (Depth > 0 || !CanRedo())
    {
        return MakeError("There is nothing to redo.");
    }
    ENGINE_RETURN_IF_ERROR(RunSteps(Records[DoneCount], false));
    Apply(Records[DoneCount].After, Records[DoneCount].Before);
    AddChange(Records[DoneCount]);
    ++DoneCount;
    return {};
}

TResult<void> MTransactions::RunSteps(const FRecord& Record, bool bUndo)
{
    const int32 Count = Record.Steps.Num();
    const auto GetStep = [&Record, bUndo, Count](int32 Index) -> const FTransactionStep&
    {
        return Record.Steps[bUndo ? Count - 1 - Index : Index];
    };
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const TResult<void> Done = bUndo ? GetStep(Index).Undo() : GetStep(Index).Redo();
        if (Done.IsOk())
        {
            continue;
        }
        for (int32 Earlier = Index - 1; Earlier >= 0; --Earlier)
        {
            (void)(bUndo ? GetStep(Earlier).Redo() : GetStep(Earlier).Undo());
        }
        return Done;
    }
    return {};
}

const FTransactionInfo& MTransactions::GetInfo(int32 Index) const
{
    return Records[Index].Info;
}

void MTransactions::Clear()
{
    Records.SetNum(0);
    DoneCount = 0;
    Changes.SetNum(0);
    ++ChangeCount;
}

TOptional<TSet<FEntityId>> MTransactions::FindChangedSince(uint64 Since) const
{
    if (Since > ChangeCount || ChangeCount - Since > static_cast<uint64>(Changes.Num()))
    {
        return {};
    }
    TSet<FEntityId> Entities;
    for (int32 Index = Changes.Num() - static_cast<int32>(ChangeCount - Since); Index < Changes.Num(); ++Index)
    {
        for (const FEntityId Id : Changes[Index])
        {
            Entities.Add(Id);
        }
    }
    return Entities;
}

void MTransactions::AddChange(const FRecord& Record)
{
    TSet<FEntityId> Entities;
    for (const TArray<FEntityState>* const States : {&Record.Before, &Record.After})
    {
        for (const FEntityState& State : *States)
        {
            // One that was made or removed has no id on one side
            if (State.bAlive)
            {
                Entities.Add(State.Id);
            }
        }
    }
    Changes.Add(MoveTemp(Entities));
    if (Changes.Num() > MaxTransactions)
    {
        Changes.RemoveAt(0);
    }
    ++ChangeCount;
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
    Open.Before.Add(MoveTemp(State));
    OpenEntities.Add(Entity);
    OpenNumbers.Add(Entity.GetNumber());
}
