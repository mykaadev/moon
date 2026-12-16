#pragma once

#include "CoreMinimal.h"
#include "World/WorldTypes.h"

// A manager there is one of, which other code finds by its type: a score keeper, a spawner, a
// save system, the physics. A scene subsystem belongs to one world and lives as long as it; a
// session subsystem lives across the whole session, through every world the program makes, such
// as when Play stops or another scene opens. Each runs in its tick group, before the behaviors
// of the entities; a session subsystem with a frame phase runs in that phase of every frame
// instead, with real time, whether or not a world runs:
//
//     World.AddSubsystem<MSpawner>(ETickGroup::PrePhysics);              // a scene subsystem
//     Application.GetSession().AddSubsystem<MRecords>(ETickGroup::Late); // a session subsystem
//     MRecords* Records = World.FindSubsystem<MRecords>();
class MSubsystem
{
public: // Functions
    /** Virtual, so a world or the session can destroy any subsystem */
    virtual ~MSubsystem() = default;

    /**
     * Runs once when Session starts or when the subsystem joins a started session; a scene subsystem's world runs it
     * as it makes the subsystem. Session finds the program's other services; a scene subsystem finds them with FindSubsystem
     * and works without the missing ones, as a tool's world may have none
     */
    virtual void Initialize([[maybe_unused]] class MSession& Session) {}

    /** Runs once when its session stops or its world ends, in the reverse order of Initialize, while the other services still exist */
    virtual void Deinitialize() {}

    /** Runs on a session subsystem after a setting of the registered settings struct Settings changed, so it reads the struct again; a world subsystem gets none */
    virtual void OnSettingsChanged([[maybe_unused]] const struct FStructInfo& Settings) {}

    /** Runs once per program frame in the frame phase it was registered for, with real time */
    virtual void OnFrame([[maybe_unused]] float DeltaTime) {}

    /** Runs when the game world holds, with bPaused true, and goes on, with bPaused false; the editor holds it while editing, so a service that tools use too ignores it */
    virtual void OnPaused([[maybe_unused]] bool bPaused) {}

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

    /** Adds to Out the shapes of World that Debug shows, such as colliders or outlines on the ground, placed Alpha of the way from the last step to this one; World is not const, as walking its entities needs it */
    virtual void AddDebugShapes([[maybe_unused]] class MWorld& World, [[maybe_unused]] const class MDebugDraw& Debug,
        [[maybe_unused]] float Alpha, [[maybe_unused]] TArray<struct FDebugShape>& Out) const
    {
    }

    /** Adds to View, a view of World with its eye set, what it gives the picture, such as a sky; View belongs to the renderer, which the world does not know */
    virtual void AddToView([[maybe_unused]] class MWorld& World, [[maybe_unused]] struct FSceneView& View) {}

    /** True while it still makes, on the workers, something the picture will show, such as ground built in chunks */
    [[nodiscard]] virtual bool IsLoading() const { return false; }
};

// A key unique to each subsystem type: the address of a constant that each type has its own of
template <typename SubsystemType>
inline constexpr char SubsystemTypeKey = 0;
