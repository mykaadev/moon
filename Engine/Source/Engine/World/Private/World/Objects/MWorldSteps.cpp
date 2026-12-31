#include "World/Objects/MWorld.h"

#include <typeinfo>

#if !ENGINE_BUILD_SHIPPING
/** The name of the zone of Subsystem in a trace: that of its class */
static const char* GetZoneName(const SSubsystem& Subsystem)
{
    // The compiler puts the length of the name before it
    const char* Name = typeid(Subsystem).name();
    while (*Name >= '0' && *Name <= '9')
    {
        ++Name;
    }
    return Name;
}
#endif

void MWorld::FixedUpdate(float FixedDeltaTime)
{
    ENGINE_CHECKF(WorldType == EWorldType::Game, "An Edit world does not take steps. Its tool calls EditUpdate.");
    SettleMovedTransforms();
    RunStep(EStep::Fixed, FixedDeltaTime);
}

void MWorld::Update(float DeltaTime, float Blend)
{
    DrawnBlend = Blend;
    Time += static_cast<double>(DeltaTime);
    KeepOriginNearCamera();
    Views.EndFrame();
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
    // The session's subsystems first, then the world's in run order
    while (true)
    {
        TArray<SSubsystem*> Starting;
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
        for (SSubsystem* const Subsystem : Starting)
        {
            Subsystem->OnStart(*this);
        }
    }
}

void MWorld::EditUpdate(float DeltaTime)
{
    ENGINE_CHECKF(WorldType == EWorldType::Edit, "MWorld::EditUpdate runs only an Edit world; a game's world takes steps.");
    bStepping = true;
    Time += static_cast<double>(DeltaTime);
    Views.EndFrame();
    StartNewSubsystems();

    // Subsystems see world transforms changed by tools since the last update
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

    // Then behaviors, once one is new or may have to run or stop. What the calls below change waits for the next step
    if (!bBehaviorsChanged)
    {
        return;
    }
    bBehaviorsChanged = false;

    // In three rounds, so each sees the others set up
    for (int32 Seen = -1; Seen != Scheduled.Num();)
    {
        Seen = Scheduled.Num();
        for (int32 Index = 0; Index < Scheduled.Num(); ++Index)
        {
            BBehavior& Behavior = *Scheduled[Index];
            if (!Behavior.bSetUp && !Behavior.bRemoved && IsEntityActive(Behavior))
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
            BBehavior& Behavior = *Scheduled[Index];
            if (Behavior.bRunning && !Behavior.bStarted && !Behavior.bRemoved)
            {
                Behavior.bStarted = true;
                Behavior.OnStart();
            }
        }
    }
}

void MWorld::UpdateRunning(BBehavior& Behavior)
{
    const bool bShouldRun = Behavior.bSetUp && !Behavior.bRemoved && Behavior.bEnabled && IsEntityActive(Behavior);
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

bool MWorld::IsEntityActive(BBehavior& Behavior) const
{
    if (Behavior.ActivitySeen != ActivityChanges)
    {
        Behavior.bEntityActive = Behavior.Entity.IsActive();
        Behavior.ActivitySeen = ActivityChanges;
    }
    return Behavior.bEntityActive;
}

void MWorld::RunGroup(ETickGroup Group, EStep Step, float DeltaTime)
{
    // A world subsystem made by the group before starts in time for this one
    if (!NewSubsystems.IsEmpty())
    {
        StartNewSubsystems();
    }

    // The session's subsystems in the order they were added, then the world's in run order
    const auto Run = [this, Step, DeltaTime](SSubsystem& Subsystem)
    {
#if !ENGINE_BUILD_SHIPPING
        const MTraceScope Zone(GetZoneName(Subsystem));
#endif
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

    // Then the group's entity behaviors in the order added; those added in this step wait
    ENGINE_TRACE_SCOPE("World.Behaviors");
    const TArray<BBehavior*>& Behaviors = GetStepped(Group, Step);
    const int32 Count = Behaviors.Num();
    for (int32 Index = 0; Index < Count; ++Index)
    {
        BBehavior& Behavior = *Behaviors[Index];
        if (!Behavior.bStarted || !Behavior.bRunning || Behavior.bRemoved || !Behavior.bEnabled || !IsEntityActive(Behavior))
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

SSubsystem* MWorld::GetRunning(const FSubsystemEntry& Entry, TOptional<ETickGroup> Group)
{
    const bool bInGroup = !Group.IsSet() || Entry.Group == *Group;
    return Entry.bStarted && bInGroup ? Entry.Subsystem.Get() : nullptr;
}
