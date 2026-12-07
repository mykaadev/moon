#include "World/MWorld.h"

void MWorld::FixedUpdate(float FixedDeltaTime)
{
    ENGINE_CHECKF(Kind == EWorldKind::Game, "An Edit world does not take steps. Its tool calls EditUpdate.");
    SettleMovedTransforms();
    RunStep(true, FixedDeltaTime);
}

void MWorld::Update(float DeltaTime)
{
    KeepOriginNearCamera();
    RunStep(false, DeltaTime);
}

void MWorld::RunStep(bool bFixed, float DeltaTime)
{
    bStepping = true;
    StartNew();
    RunGroup(ETickGroup::PrePhysics, bFixed, DeltaTime);

    // The physics reads the world transforms of what gameplay moved just before it
    UpdateWorldTransforms(false);
    RunGroup(ETickGroup::Physics, bFixed, DeltaTime);
    RunGroup(ETickGroup::PostPhysics, bFixed, DeltaTime);
    UpdateWorldTransforms();
    RunGroup(ETickGroup::Late, bFixed, DeltaTime);
    bStepping = false;
    ApplyPendingDestroys();
}

void MWorld::StartNewSubsystems()
{
    // The session's first, then the world's in run order. One added by an OnStart starts in this same pass
    while (true)
    {
        TArray<MSubsystem*> Starting;
        for (int32 Index = 0; Session != nullptr && Index < Session->Subsystems.Num(); ++Index)
        {
            if (!Session->Subsystems[Index].bStarted)
            {
                Session->Subsystems[Index].bStarted = true;
                Starting.Add(Session->Subsystems[Index].Subsystem.Get());
            }
        }

        // The new ones join the others first, so each OnStart finds all of them
        TArray<FSubsystemEntry> Joining = MoveTemp(NewSubsystems);
        NewSubsystems.Clear();
        Joining.StableSort([](const FSubsystemEntry& A, const FSubsystemEntry& B)
            { return A.Order < B.Order; });
        for (FSubsystemEntry& Entry : Joining)
        {
            int32 At = Subsystems.Num();
            while (At > 0 && Subsystems[At - 1].Order > Entry.Order)
            {
                --At;
            }
            Entry.bStarted = true;
            Starting.Add(Entry.Subsystem.Get());
            Subsystems.Insert(MoveTemp(Entry), At);
        }
        if (Starting.IsEmpty())
        {
            return;
        }
        for (MSubsystem* const Subsystem : Starting)
        {
            Subsystem->OnStart(*this);
        }
    }
}

void MWorld::EditUpdate(float DeltaTime)
{
    ENGINE_CHECKF(Kind == EWorldKind::Edit, "MWorld::EditUpdate runs only an Edit world; a game's world takes steps.");
    bStepping = true;
    StartNewSubsystems();

    // Subsystems see the world transforms of what tools changed since the last update, and only
    // those count as moved, as a step counts only its own moves
    SettleMovedTransforms();
    UpdateWorldTransforms();
    for (const ETickGroup Group : {ETickGroup::PrePhysics, ETickGroup::Physics, ETickGroup::PostPhysics, ETickGroup::Late})
    {
        // One made by the group before starts in time for this one
        if (!NewSubsystems.IsEmpty())
        {
            StartNewSubsystems();
        }
        for (int32 Index = 0; Index < Subsystems.Num(); ++Index)
        {
            if (Subsystems[Index].Group == Group)
            {
                Subsystems[Index].Subsystem->OnEditUpdate(*this, DeltaTime);
            }
        }
    }
    bStepping = false;
    ApplyPendingDestroys();
    RefreshTransforms();
}

void MWorld::StartNew()
{
    StartNewSubsystems();

    // Then the behaviors, in three rounds so each sees the others set up: OnSetup, then OnEnable or
    // OnDisable, then OnStart. What these calls add goes through the same rounds in this pass
    for (int32 Seen = -1; Seen != Scheduled.Num();)
    {
        Seen = Scheduled.Num();
        for (int32 Index = 0; Index < Scheduled.Num(); ++Index)
        {
            MBehavior& Behavior = *Scheduled[Index];
            if (!Behavior.bSetUp && !Behavior.bRemoved && Behavior.Entity.IsActive())
            {
                Behavior.bSetUp = true;
                Behavior.OnSetup();
            }
        }
        for (int32 Index = 0; Index < Scheduled.Num(); ++Index)
        {
            UpdateRunning(*Scheduled[Index]);
        }
        for (int32 Index = 0; Index < Scheduled.Num(); ++Index)
        {
            MBehavior& Behavior = *Scheduled[Index];
            if (Behavior.bRunning && !Behavior.bStarted && !Behavior.bRemoved)
            {
                Behavior.bStarted = true;
                Behavior.OnStart();
            }
        }
    }
}

void MWorld::UpdateRunning(MBehavior& Behavior)
{
    const bool bShouldRun = Behavior.bSetUp && !Behavior.bRemoved && Behavior.bEnabled && Behavior.Entity.IsActive();
    if (bShouldRun != Behavior.bRunning)
    {
        Behavior.bRunning = bShouldRun;
        if (bShouldRun)
        {
            Behavior.OnEnable();
        }
        else
        {
            Behavior.OnDisable();
        }
    }
}

void MWorld::RunGroup(ETickGroup Group, bool bFixed, float DeltaTime)
{
    // A world subsystem made by the group before, such as with its first component, starts in time for this one
    if (!NewSubsystems.IsEmpty())
    {
        StartNewSubsystems();
    }

    // The session's subsystems in the order they were added, then the world's in run order
    ForEachSubsystem([this, Group, bFixed, DeltaTime](const FSubsystemEntry& Entry)
        {
        if (Entry.Group != Group || !Entry.bStarted)
        {
            return;
        }
        if (bFixed)
        {
            Entry.Subsystem->OnFixedUpdate(*this, DeltaTime);
        }
        else
        {
            Entry.Subsystem->OnUpdate(*this, DeltaTime);
        } });

    // Then the entities' behaviors of the group, in the order they were added; those added in this step wait for the next
    const int32 Count = Scheduled.Num();
    for (int32 Index = 0; Index < Count; ++Index)
    {
        MBehavior& Behavior = *Scheduled[Index];
        if (Behavior.TickGroup != Group || !Behavior.bStarted || !Behavior.bRunning || Behavior.bRemoved || !Behavior.bEnabled || !Behavior.Entity.IsActive())
        {
            continue;
        }
        if (bFixed)
        {
            Behavior.OnFixedUpdate(DeltaTime);
        }
        else
        {
            Behavior.OnUpdate(DeltaTime);
        }
    }
}
