#pragma once

#include "World/MBehavior.h"

// A component with a number, for the tests
struct FCounterComponent final
{
    /** The number */
    int32 Count = 0;
};

// Adds one to its entity's counter, and writes into a log when it starts, runs and goes
class MCount : public MBehavior
{
public: // Functions
    /** A behavior in Group that writes Name into Log */
    MCount(TArray<FString>& InLog, FStringView InName, ETickGroup Group = ETickGroup::PrePhysics)
        : Log(InLog), Name(InName)
    {
        SetTickGroup(Group);
    }

    /** Writes that it started */
    void OnStart() override { Log.Add(FString::Format("{} start", Name)); }

    /** Adds one to the counter */
    void OnFixedUpdate(float) override
    {
        Log.Add(Name);
        if (FCounterComponent* const Counter = GetEntity().FindComponentToEdit<FCounterComponent>())
        {
            ++Counter->Count;
        }
    }

    /** Writes that it went */
    void OnDestroy() override { Log.Add(FString::Format("{} gone", Name)); }

private: // Variables
    /** Where the behavior writes */
    TArray<FString>& Log;

    /** Its name in the log */
    FString Name;
};

// A count that a test finds by its own type and by its base
class MSpecialCount final : public MCount
{
public: // Functions
    using MCount::MCount;
};

// A behavior that logs every call of its lifecycle, and can add a partner in OnSetup
class MLifecycle final : public MBehavior
{
public: // Functions
    MLifecycle(TArray<FString>& InLog, FString InName, bool bInAddPartner = false)
        : Log(InLog), Name(MoveTemp(InName)), bAddPartner(bInAddPartner)
    {
    }

    void OnSetup() override
    {
        Log.Add(FString::Format("{} setup", Name));
        if (bAddPartner)
        {
            GetEntity().AddBehavior<MLifecycle>(Log, FString::Format("{}'s partner", Name));
        }
    }
    void OnEnable() override { Log.Add(FString::Format("{} enable", Name)); }
    void OnStart() override { Log.Add(FString::Format("{} start", Name)); }
    void OnFixedUpdate(float) override { Log.Add(FString::Format("{} step", Name)); }
    void OnDisable() override { Log.Add(FString::Format("{} disable", Name)); }
    void OnDestroy() override { Log.Add(FString::Format("{} destroy", Name)); }

private: // Variables
    TArray<FString>& Log;
    FString Name;
    bool bAddPartner = false;
};

// A behavior that loops over the world and destroys a helper when it goes, and logs when it went and when it was freed
class MFarewell final : public MBehavior
{
public: // Functions
    /** A behavior that writes into InLog and takes InHelper along; bInDestroysItself destroys its entity in a step */
    MFarewell(TArray<FString>& InLog, MEntity InHelper, bool bInDestroysItself)
        : Log(InLog), Helper(InHelper), bDestroysItself(bInDestroysItself)
    {
    }

    ~MFarewell() override { Log.Add("freed"); }

    void OnFixedUpdate(float) override
    {
        if (bDestroysItself)
        {
            GetEntity().Destroy();
        }
    }

    void OnDestroy() override
    {
        // Not read from the behavior after the loop, so a test sees a wrong order and not a crash
        TArray<FString>& Lines = Log;
        const MEntity Taken = Helper;
        GetWorld().Each<FCounterComponent>([](MEntity, const FCounterComponent&) {});
        Taken.Destroy();
        Lines.Add("went");
    }

private: // Variables
    TArray<FString>& Log;
    MEntity Helper;
    bool bDestroysItself = false;
};

// Settings of a test service
struct FTestServiceSettings final
{
    /** The area of these settings */
    static constexpr FStringView Prefix = "test";

    /** The section of the settings panels that shows them */
    static constexpr FStringView Section = "Test";

    /** How fast the service runs */
    MPROPERTY(Setting, Tooltip("How fast the service runs"))
    float Speed = 1.0f;
};

// A behavior that counts what it hears
class MWorldTestListener final : public MBehavior
{
public: // Functions
    void OnHeard(int32 Amount) { Heard += Amount; }

public: // Variables
    /** The sum of what it heard */
    int32 Heard = 0;
};
