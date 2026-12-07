#pragma once

#include "CoreMinimal.h"
#include "World/Data/FSubsystemEntry.h"
#include "World/MSubsystem.h"
#include "World/WorldTypes.h"

// The subsystems that live across the whole session. Every world that the application steps
// runs them, in their tick group, before the world's own subsystems and behaviors; they keep
// their state when a world ends. The application owns the session:
//
//     Application.GetSession().AddSubsystem<MScoreKeeper>(ETickGroup::PostPhysics);
//     MScoreKeeper* Scores = World.GetSubsystem<MScoreKeeper>();
class MSession final
{
public: // Functions
    /** Adds the session subsystem SubsystemType to Group, made with Arguments; there is one of each type */
    template <typename SubsystemType, typename... ArgumentTypes>
    SubsystemType& AddSubsystem(ETickGroup Group, ArgumentTypes&&... Arguments);

    /** The session subsystem of SubsystemType, or null */
    template <typename SubsystemType>
    [[nodiscard]] SubsystemType* GetSubsystem() const;

private:
    // Worlds run the session's subsystems
    friend class MWorld;

    /** Marks each subsystem that has not started as started and adds it to OutStarting, in the order they were added */
    void TakeUnstarted(TArray<MSubsystem*>& OutStarting);

private: // Variables
    /** The subsystems, in the order they were added */
    TArray<FSubsystemEntry> Subsystems;
};

template <typename SubsystemType, typename... ArgumentTypes>
SubsystemType& MSession::AddSubsystem(ETickGroup Group, ArgumentTypes&&... Arguments)
{
    static_assert(TIsDerivedFrom<SubsystemType, MSubsystem>, "AddSubsystem takes a class that derives from MSubsystem.");
    ENGINE_CHECKF(GetSubsystem<SubsystemType>() == nullptr, "The session has one subsystem of each type.");
    TUniquePtr<SubsystemType> Subsystem = MakeUnique<SubsystemType>(Forward<ArgumentTypes>(Arguments)...);
    SubsystemType& Result = *Subsystem;
    Subsystems.Add({.Group = Group, .Subsystem = MoveTemp(Subsystem), .Key = &SubsystemTypeKey<SubsystemType>});
    return Result;
}

inline void MSession::TakeUnstarted(TArray<MSubsystem*>& OutStarting)
{
    for (FSubsystemEntry& Entry : Subsystems)
    {
        if (!Entry.bStarted)
        {
            Entry.bStarted = true;
            OutStarting.Add(Entry.Subsystem.Get());
        }
    }
}

template <typename SubsystemType>
SubsystemType* MSession::GetSubsystem() const
{
    for (const FSubsystemEntry& Entry : Subsystems)
    {
        if (Entry.Key == &SubsystemTypeKey<SubsystemType>)
        {
            return static_cast<SubsystemType*>(Entry.Subsystem.Get());
        }
    }
    return nullptr;
}
