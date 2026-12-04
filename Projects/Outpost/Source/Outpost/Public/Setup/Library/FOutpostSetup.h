#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Setup/Components/FOutpostGameComponent.h"
#include "World/MWorld.h"

// Turns a loaded scene into a place to drive: gives its props and buildings their physics, the
// scene the Moon's gravity, places the rover at the start, the chase camera, and the crates of
// the stress test. The game calls it once as it starts; tests call it on worlds of their own
//
//     const FOutpostGameComponent Settings = FOutpostSetup::FindSettings(Assets.GetRegistry(), Prefabs).GetValue();
//     FOutpostSetup::AddPropPhysics(World, Prefabs, Types, Settings.PropPhysics);
//     const MEntity Rover = FOutpostSetup::PlaceRover(World, Prefabs, Settings.Rover, Start, Settings.StartLift).GetValue();
class FOutpostSetup final
{
public: // Functions
    FOutpostSetup() = delete;

    /** The Outpost Game settings of the one prefab of Registry whose root has them. Fails when no prefab, or more than one, has them */
    [[nodiscard]] static TResult<FOutpostGameComponent> FindSettings(const class MAssetRegistry& Registry, class MPrefabLibrary& Prefabs);

    /**
     * Gives each entity of World that shows a mesh shown by a child of the prefab PropPhysics,
     * and has no collider yet, that child's Body 3D, Collider 3D and Cargo, and copies of the
     * entities under that child. Returns how many entities it dressed; fails when the prefab is missing
     */
    static TResult<int32> AddPropPhysics(MWorld& World, class MPrefabLibrary& Prefabs, const class MComponentRegistry& Types, FAssetId PropPhysics);

    /** Gives World's scene settings Physics 3D with Gravity, in cm/s², when they have none. True when it added them */
    static bool AddGravity(MWorld& World, const FVector& Gravity);

    /** Where the rover starts: at the entity named Settings' Player Start Name, turned only about up, or at Settings' Fallback Start without one */
    [[nodiscard]] static FTransform FindStart(MWorld& World, const FOutpostGameComponent& Settings);

    /** Places an instance of the prefab Rover at Start, Lift centimeters higher. Fails when the prefab cannot be placed */
    static TResult<MEntity> PlaceRover(MWorld& World, class MPrefabLibrary& Prefabs, FAssetId Rover, const FTransform& Start, float Lift);

    /** Places an instance of the prefab Camera where the scene's camera is, with its lens and a higher priority, keeping the prefab's exposure. Fails when the prefab cannot be placed */
    static TResult<MEntity> PlaceCamera(MWorld& World, class MPrefabLibrary& Prefabs, FAssetId Camera);

    /** Drops Count crates of Settings' crate prefab in layers above its drop point. Returns how many it placed */
    static TResult<int32> DropCrates(MWorld& World, class MPrefabLibrary& Prefabs, const FOutpostGameComponent& Settings, int32 Count);

    /** The waypoints of the route prefab Route, in centimeters: the root's children, in the order of their names */
    [[nodiscard]] static TArray<FVector> ReadRoute(class MPrefabLibrary& Prefabs, FAssetId Route);

private:
    /** Gives To a copy of From's component of ComponentType, when From has one and To has none */
    template <typename ComponentType>
    static void CopyComponent(MEntity From, MEntity To)
    {
        if (const ComponentType* const Found = From.Find<ComponentType>(); Found != nullptr && !To.Has<ComponentType>())
        {
            To.Add<ComponentType>(*Found);
        }
    }

    /** True when Entity or an entity under it has a body or a collider */
    [[nodiscard]] static bool HasPhysics(MEntity Entity);
};
