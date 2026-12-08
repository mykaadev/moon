#pragma once

#include "CoreMinimal.h"
#include "World/WorldTypes.h"

// A manager there is one of, which other code finds by its type: a score keeper, a spawner, a
// save system, the physics. A scene subsystem belongs to one world and lives as long as it; a
// session subsystem lives across the whole session, through every world the program makes, such
// as when Play stops or another scene opens. Each runs in its tick group, before the behaviors
// of the entities:
//
//     World.AddSubsystem<MSpawner>(ETickGroup::PrePhysics);              // a scene subsystem
//     Application.GetSession().AddSubsystem<MRecords>(ETickGroup::Late); // a session subsystem
//     MRecords* Records = World.GetSubsystem<MRecords>();
class MSubsystem
{
public: // Functions
    /** Virtual, so a world or the session can destroy any subsystem */
    virtual ~MSubsystem() = default;

    /** Runs once in World, before the subsystem's first step there */
    virtual void OnStart([[maybe_unused]] class MWorld& World) {}

    /** Runs once for each fixed step of World */
    virtual void OnFixedUpdate([[maybe_unused]] class MWorld& World, [[maybe_unused]] float FixedDeltaTime) {}

    /** Runs once for each frame of World, with real time */
    virtual void OnUpdate([[maybe_unused]] class MWorld& World, [[maybe_unused]] float DeltaTime) {}

    /** Runs once per frame of an Edit world that does not play, for a subsystem registered for the editor */
    virtual void OnEditUpdate([[maybe_unused]] class MWorld& World, [[maybe_unused]] float DeltaTime) {}

    /** Runs when World's origin moved by Offset: every location in it is now Offset less */
    virtual void OnOriginShifted([[maybe_unused]] class MWorld& World, [[maybe_unused]] const FVector& Offset) {}

    /** Adds to Out the shapes of its overlays that Debug shows, such as outlines drawn on the ground */
    virtual void AddDebugShapes([[maybe_unused]] const class MDebugDraw& Debug, [[maybe_unused]] TArray<struct FDebugShape>& Out) const {}

    /** True while it still makes, on the workers, something the picture will show, such as ground built in chunks */
    [[nodiscard]] virtual bool IsLoading() const { return false; }
};

// A key unique to each subsystem type: the address of a constant that each type has its own of
template <typename SubsystemType>
inline constexpr char SubsystemTypeKey = 0;
