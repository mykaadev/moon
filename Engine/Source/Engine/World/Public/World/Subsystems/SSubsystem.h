#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"
#include "World/Types/WorldTypes.h"

// A manager there is one of, found by its type, such as a score keeper or the physics
class SSubsystem
{
public: // Functions
    /** Virtual, so a world or the session can destroy any subsystem */
    virtual ~SSubsystem() = default;

    /** Runs once when Session starts or the subsystem joins a started session */
    virtual void Initialize([[maybe_unused]] class MSession& Session) {}

    /** Runs once when its session stops or its world ends, in reverse order of Initialize */
    virtual void Deinitialize() {}

    /** Runs on a session subsystem after a setting of the settings struct Settings changed */
    virtual void OnSettingsChanged([[maybe_unused]] const struct FStructInfo& Settings) {}

    /** Runs once per program frame in the frame phase it was registered for, with real time */
    virtual void OnFrame([[maybe_unused]] float DeltaTime) {}

    /** Runs when the game world holds or goes on; the editor holds it while editing */
    virtual void OnPaused([[maybe_unused]] bool bPaused) {}

    /** Runs when the program goes away, such as a minimized window or a game in the background of a phone, and when it is back. No frame runs in
     * between, and a phone may end the program there, so what must be kept is saved here */
    virtual void OnAway([[maybe_unused]] bool bAway) {}

    /** Runs once in World, before the subsystem's first step there */
    virtual void OnStart([[maybe_unused]] class MWorld& World) {}

    /** Runs once for each fixed step of World */
    virtual void OnFixedUpdate([[maybe_unused]] class MWorld& World, [[maybe_unused]] float FixedDeltaTime) {}

    /** Runs once for each frame of World, with real time */
    virtual void OnUpdate([[maybe_unused]] class MWorld& World, [[maybe_unused]] float DeltaTime) {}

    /** Runs once per frame of an Edit world that does not play, for editor subsystems */
    virtual void OnEditUpdate([[maybe_unused]] class MWorld& World, [[maybe_unused]] float DeltaTime) {}

    /** Runs when World's origin moved by Offset: every location in it is now Offset less */
    virtual void OnOriginShifted([[maybe_unused]] class MWorld& World, [[maybe_unused]] const FVector& Offset) {}

    /** Adds to Out the shapes of World that Debug shows, Alpha of the way from the last step */
    virtual void AddDebugShapes([[maybe_unused]] class MWorld& World, [[maybe_unused]] const class SDebugDrawSubsystem& Debug,
        [[maybe_unused]] float Alpha, [[maybe_unused]] TArray<struct FDebugShape>& Out) const
    {
    }

    /** Adds to View what this subsystem gives the picture, such as a sky */
    virtual void AddToView([[maybe_unused]] class MWorld& World, [[maybe_unused]] struct FSceneView& View) const {}

    /** Writes to OutMin and OutMax the box in the world around what this subsystem itself shows of Entity, for the editor to look at; false for
     * nothing */
    [[nodiscard]] virtual bool FindBounds([[maybe_unused]] FEntity Entity, [[maybe_unused]] FVector& OutMin, [[maybe_unused]] FVector& OutMax) const
    {
        return false;
    }

    /** What it knows to be solid, for wind, particles and sounds to meet; null for nothing. The same all the time */
    [[nodiscard]] virtual class ISolids* GetSolids() { return nullptr; }

    /** True while it still makes something the picture will show, such as chunked ground */
    [[nodiscard]] virtual bool IsLoading() const { return false; }
};

// A key unique to each subsystem type: the address of a constant that each type has its own of
template <typename SubsystemType>
inline constexpr char SubsystemTypeKey = 0;
