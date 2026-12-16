#include "World/MWorld.h"

void MWorld::FixedUpdate(float FixedDeltaTime)
{
    ENGINE_CHECKF(WorldType == EWorldType::Game, "An Edit world does not take steps. Its tool calls EditUpdate.");
    SettleMovedTransforms();
    RunStep(EStep::Fixed, FixedDeltaTime);
}

void MWorld::Update(float DeltaTime, float Blend)
{
    DrawnBlend = Blend;
    KeepOriginNearCamera();
    RunStep(EStep::Frame, DeltaTime);
}

void MWorld::RunStep(EStep Step, float DeltaTime)
{
    bStepping = true;
    StartNew();
    RunGroup(ETickGroup::PrePhysics, Step, DeltaTime);

    // The physics reads the world transforms of what gameplay moved just before it
    UpdateWorldTransforms(false);
    RunGroup(ETickGroup::Physics, Step, DeltaTime);
    RunGroup(ETickGroup::PostPhysics, Step, DeltaTime);
    UpdateWorldTransforms();
    RunGroup(ETickGroup::Late, Step, DeltaTime);

    // What moved last, such as a camera, belongs to this step's picture and not to the next one's
    UpdateWorldTransforms();
    bStepping = false;
    ApplyPendingDestroys();
}

void MWorld::StartNewSubsystems()
{
    // The session's first, then the world's in run order. One added by an OnStart starts in this same pass
    while (true)
    {
        TArray<MSubsystem*> Starting;
        if (MSession* const Running = GetRunSession())
        {
            Running->TakeUnstarted(Starting);
        }

        // The new ones join the others first, so each OnStart finds all of them
        TArray<FSubsystemEntry> Joining = MoveTemp(NewSubsystems);
        Joining.StableSort([](const FSubsystemEntry& A, const FSubsystemEntry& B)
        {
            return A.Order < B.Order;
        });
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
    ENGINE_CHECKF(WorldType == EWorldType::Edit, "MWorld::EditUpdate runs only an Edit world; a game's world takes steps.");
    bStepping = true;
    StartNewSubsystems();

    // Subsystems see the world transforms of what tools changed since the last update, and only
    // those count as moved, as a step counts only its own moves
    SettleMovedTransforms();
    UpdateWorldTransforms();
    for (const ETickGroup Group : {ETickGroup::PrePhysics, ETickGroup::Physics, ETickGroup::PostPhysics, ETickGroup::Late})
    {
        RunGroup(Group, EStep::Edit, DeltaTime);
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

void MWorld::RunGroup(ETickGroup Group, EStep Step, float DeltaTime)
{
    // A world subsystem made by the group before, such as with its first component, starts in time for this one
    if (!NewSubsystems.IsEmpty())
    {
        StartNewSubsystems();
    }

    // The session's subsystems in the order they were added, then the world's in run order
    const auto Run = [this, Step, DeltaTime](MSubsystem& Subsystem)
    {
        switch (Step)
        {
        case EStep::Fixed:
            Subsystem.OnFixedUpdate(*this, DeltaTime);
            break;
        case EStep::Frame:
            Subsystem.OnUpdate(*this, DeltaTime);
            break;
        case EStep::Edit:
            Subsystem.OnEditUpdate(*this, DeltaTime);
            break;
        }
    };
    ForEachSubsystem(Run, Group);
    if (Step == EStep::Edit)
    {
        return;
    }

    // Then the entities' behaviors of the group, in the order they were added; those added in this step wait for the next
    const int32 Count = Scheduled.Num();
    for (int32 Index = 0; Index < Count; ++Index)
    {
        MBehavior& Behavior = *Scheduled[Index];
        if (Behavior.TickGroup != Group || !Behavior.bStarted || !Behavior.bRunning || Behavior.bRemoved || !Behavior.bEnabled || !Behavior.Entity.IsActive())
        {
            continue;
        }
        if (Step == EStep::Fixed)
        {
            Behavior.OnFixedUpdate(DeltaTime);
        }
        else
        {
            Behavior.OnUpdate(DeltaTime);
        }
    }
}

MSubsystem* MWorld::GetRunning(const FSubsystemEntry& Entry, TOptional<ETickGroup> Group)
{
    const bool bInGroup = !Group.IsSet() || Entry.Group == *Group;
    return Entry.bStarted && bInGroup ? Entry.Subsystem.Get() : nullptr;
}
