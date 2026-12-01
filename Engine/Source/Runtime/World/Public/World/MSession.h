#pragma once

#include "CoreMinimal.h"
#include "World/Data/FBehaviourEntry.h"
#include "World/MSubsystem.h"
#include "World/WorldTypes.h"

// The subsystems that live across the whole session. Every world that the application steps
// runs them, in their tick group, before the world's own behaviours; they keep their state when
// a world ends. The application owns the session:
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

private: // Variables
    /** The subsystems, in the order they were added */
    TArray<FBehaviourEntry> Subsystems;
};

template <typename SubsystemType, typename... ArgumentTypes>
SubsystemType& MSession::AddSubsystem(ETickGroup Group, ArgumentTypes&&... Arguments)
{
    static_assert(std::is_base_of_v<MSubsystem, SubsystemType>, "AddSubsystem takes a class that derives from MSubsystem.");
    ENGINE_CHECKF(GetSubsystem<SubsystemType>() == nullptr, "The session has one subsystem of each type.");
    TUniquePtr<SubsystemType> Subsystem = MakeUnique<SubsystemType>(Forward<ArgumentTypes>(Arguments)...);
    SubsystemType& Result = *Subsystem;
    Subsystems.Add({.Group = Group, .Behaviour = MoveTemp(Subsystem), .SubsystemType = &SubsystemTypeKey<SubsystemType>});
    return Result;
}

template <typename SubsystemType>
SubsystemType* MSession::GetSubsystem() const
{
    for (const FBehaviourEntry& Entry : Subsystems)
    {
        if (Entry.SubsystemType == &SubsystemTypeKey<SubsystemType>)
        {
            return static_cast<SubsystemType*>(Entry.Behaviour.Get());
        }
    }
    return nullptr;
}
