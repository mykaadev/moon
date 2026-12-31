#include "World/Objects/MSession.h"

#include "Core/Settings/Registries/MSettingRegistry.h"
#include "World/Registries/MComponentRegistry.h"

MSession::~MSession()
{
    Stop();
}

void MSession::Start(const MComponentRegistry& Types)
{
    ENGINE_CHECKF(!bStarted, "The session starts once.");
    for (const FSubsystemType& Type : Types.GetSubsystemTypes())
    {
        if (Type.Scope == ESubsystemScope::Session && FindSubsystem(Type.Key) == nullptr)
        {
            FSubsystemEntry Entry(Type.Create(), Type.Key);
            Entry.Group = Type.Group;
            Entry.Phase = Type.Phase;
            Entry.Order = Type.GetOrder();
            Subsystems.Add(MoveTemp(Entry));
        }
    }
    Start();
}

void MSession::Start()
{
    ENGINE_CHECKF(!bStarted, "The session starts once.");

    // One that Initialize adds initializes as it joins
    bStarted = true;
    const int32 Count = Subsystems.Num();
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Subsystems[Index].Subsystem->Initialize(*this);
    }
    if (MSettingRegistry* const Settings = FindSubsystem<MSettingRegistry>())
    {
        Settings->AddOnStructChanged(this, [this](const FStructInfo& Struct)
        {
            for (int32 Index = 0; Index < Subsystems.Num(); ++Index)
            {
                Subsystems[Index].Subsystem->OnSettingsChanged(Struct);
            }
        });
    }
}

void MSession::Stop()
{
    if (bStarted)
    {
        if (MSettingRegistry* const Settings = FindSubsystem<MSettingRegistry>())
        {
            Settings->RemoveOnStructChanged(this);
        }
        for (int32 Index = Subsystems.Num() - 1; Index >= 0; --Index)
        {
            Subsystems[Index].Subsystem->Deinitialize();
        }
        bStarted = false;
    }
    while (!Subsystems.IsEmpty())
    {
        Subsystems.RemoveAt(Subsystems.Num() - 1);
    }
}

void MSession::RunPhase(EFramePhase Phase, float DeltaTime)
{
    FrameSeconds = DeltaTime;
    for (int32 Index = 0; Index < Subsystems.Num(); ++Index)
    {
        if (Subsystems[Index].Phase == Phase)
        {
            Subsystems[Index].Subsystem->OnFrame(DeltaTime);
        }
    }
}

void MSession::SetPaused(bool bPaused)
{
    for (int32 Index = 0; Index < Subsystems.Num(); ++Index)
    {
        Subsystems[Index].Subsystem->OnPaused(bPaused);
    }
}

void MSession::SetAway(bool bAway)
{
    for (int32 Index = 0; Index < Subsystems.Num(); ++Index)
    {
        Subsystems[Index].Subsystem->OnAway(bAway);
    }
}

void MSession::TakeUnstarted(TArray<SSubsystem*>& OutStarting)
{
    for (FSubsystemEntry& Entry : Subsystems)
    {
        if (!Entry.bStarted && !Entry.Phase.IsSet())
        {
            Entry.bStarted = true;
            OutStarting.Add(Entry.Subsystem.Get());
        }
    }
}

void MSession::ForgetStarts()
{
    for (FSubsystemEntry& Entry : Subsystems)
    {
        Entry.bStarted = false;
    }
}

void MSession::AddEntry(FSubsystemEntry Entry)
{
    SSubsystem& Subsystem = *Entry.Subsystem;
    Subsystems.Add(MoveTemp(Entry));
    if (bStarted)
    {
        Subsystem.Initialize(*this);
    }
}

SSubsystem* MSession::FindSubsystem(const void* Key) const
{
    for (const FSubsystemEntry& Entry : Subsystems)
    {
        if (Entry.Key == Key)
        {
            return Entry.Subsystem.Get();
        }
    }
    return nullptr;
}

void* MSession::FindSeeded(const void* Key, bool bAsConst) const
{
    for (const FSeededObject& Object : Seeded)
    {
        if (Object.Key == Key)
        {
            ENGINE_CHECKF(bAsConst || !Object.bReadOnly, "The session holds this object read-only. Find it as const.");
            return Object.Object;
        }
    }
    return nullptr;
}
