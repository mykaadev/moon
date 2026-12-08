#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Setup/Data/FOutpostGameSettings.h"
#include "World/MWorld.h"

// Turns a loaded scene into a place to drive: finds where the rover starts, places the rover,
// the chase camera, and the crates of the stress test, and reads the autopilot's route. The
// scene brings its own colliders, gravity, cargo and delivery bay. The game calls it once as it
// starts; tests call it on worlds of their own
//
//     const FOutpostGameSettings Settings = Application.ReadGameSettings<FOutpostGameSettings>().GetValue();
//    const MEntity Rover = FOutpostSetup::PlaceRover(World, Prefabs, Settings.Rover, FOutpostSetup::FindStart(World,
// Settings), Settings.StartLift).GetValue();
class FOutpostSetup final
{
public: // Functions
    FOutpostSetup() = delete;

    /** Where the rover starts: at the entity named Settings' Player Start Name, turned only about up, or at Settings'
     *  the origin facing +X without one */
    [[nodiscard]] static FTransform FindStart(MWorld& World, const FOutpostGameSettings& Settings);

    /** Places an instance of the prefab Rover at Start, Lift centimeters higher. Fails when the prefab cannot be
     *  placed */
    static TResult<MEntity> PlaceRover(MWorld& World, class MPrefabLibrary& Prefabs, FAssetId Rover,
        const FTransform& Start, float Lift);

    /** Places an instance of the prefab Camera where the scene's camera is, with its lens and a higher priority,
     *  keeping the prefab's exposure. Fails when the prefab cannot be placed */
    static TResult<MEntity> PlaceCamera(MWorld& World, class MPrefabLibrary& Prefabs, FAssetId Camera);

    /** Drops Count crates of Settings' crate prefab in layers above its drop point. Returns how many it placed */
    static TResult<int32> DropCrates(MWorld& World, class MPrefabLibrary& Prefabs, const FOutpostGameSettings& Settings,
        int32 Count);

    /** The points of the first Autopilot Route in World, where they lie in the world, in centimeters; empty when there
     *  is none */
    [[nodiscard]] static TArray<FVector> ReadRoute(MWorld& World);
};
