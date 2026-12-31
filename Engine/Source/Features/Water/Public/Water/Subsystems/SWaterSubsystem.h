#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "MeshPartition/Partition/Objects/MPieceChildren.h"
#include "Water/Components/CWaterComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Splines/Components/CSplineComponent.h"
#include "World/Subsystems/SSubsystem.h"
#include "World/Types/FScenePlane.h"
#include "World/Types/TEntityFollower.h"

// Shows the water of a world, as generated meshes or among the sprites of a 2D scene, says where its surface is, and holds up what floats
class SWaterSubsystem final : public SSubsystem
{
public: // Functions
    /** Constructor */
    SWaterSubsystem();

    /** Lets go of the meshes */
    ~SWaterSubsystem() override;

    /** Registers the subsystem with the component types whose worlds need it */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    void Initialize(class MSession& Session) override;
    void OnStart(MWorld& World) override;
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;
    void OnUpdate(MWorld& World, float DeltaTime) override;
    void OnEditUpdate(MWorld& World, float DeltaTime) override;
    void AddToView(MWorld& World, struct FSceneView& View) const override;
    bool FindBounds(FEntity Entity, FVector& OutMin, FVector& OutMax) const override;
    void AddDebugShapes(MWorld& World, const class SDebugDrawSubsystem& Debug, float Alpha, TArray<struct FDebugShape>& Out) const override;

    /** Registers the overlays of the surfaces of water and of what floats in Categories */
    static void RegisterCategories(class MDebugCategoryRegistry& Categories);

    /** The surface of the water that Point is in, or else that of the highest water below it; unset with neither. Waves are left out */
    [[nodiscard]] TOptional<FWaterSurface> FindSurface(const FVector& Point) const;

    /** How deep Point is under water, in centimeters; 0 out of it. In a 2D scene seen from above, how far it is from the shore */
    [[nodiscard]] float GetDepth(const FVector& Point) const;

    /** How much higher the waves are now at Surface, which FindSurface gave, in centimeters; below 0 between two waves */
    [[nodiscard]] float GetWaveHeight(const FWaterSurface& Surface) const;

    [[nodiscard]] bool IsLoading() const override;

private: // Types
    /** One body of water */
    struct FMade final
    {
        /** Its entity */
        FEntity Entity;

        /** Where that is */
        FTransform Space;

        /** What it is made from */
        CWaterComponent Values;

        /** What its body gets, shared with the builds */
        TSharedPtr<const FWaterSource> Source;

        /** Its surface in a 3D scene */
        TUniquePtr<MPieceChildren> Surface;

        /** What a 2D scene shows of it in place of that, and the cuts through it when it is seen from the side */
        TSharedPtr<const struct FFlatWaterMesh> Flat;
        TArray<FWaterCut> Cuts;
    };

private: // Functions
    /** Finds out where each body of water is now. True when one moved */
    bool TakePlaces();

    /** Makes Made anew from what its entity says now */
    void Make(FMade& Made) const;

    /** Gives Made its pieces, for a 3D scene */
    void SetPieces(FMade& Made) const;

    /** Gives Made its triangles, for a 2D scene */
    void SetFlat(FMade& Made) const;

    /** From how deep on Values looks the same, in centimeters */
    [[nodiscard]] static float GetReach(const CWaterComponent& Values);

    /** What the surface of Values looks like */
    [[nodiscard]] static FMeshMaterial MakeMaterial(const CWaterComponent& Values);

private: // Variables
    /** Runs the builds, or null; the application owns it */
    class MJobSystem* Jobs = nullptr;

    /** Keeps the meshes; the application owns it */
    class MAssetLoader* Loader = nullptr;

    /** The plane of the scene that the water was made for */
    FScenePlane Plane;

    /** Each body of water */
    TEntityFollower<FMade, CWaterComponent, CSplineComponent> Waters;

    /** What floats on it */
    TUniquePtr<class MFloatingBodies> Floating;

    /** How far the waves are, in seconds, as the renderer counts it */
    float WaveTime = 0.0f;
};
