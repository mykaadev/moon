#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "MeshPartition/Partition/Objects/MMeshPartition.h"
#include "Water/Components/CWaterComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Splines/Components/CSplineComponent.h"
#include "World/Subsystems/SSubsystem.h"

// Shows the water of a world as generated meshes, and says where its surface is
class SWaterSubsystem final : public SSubsystem
{
public: // Functions
    /** Lets go of the meshes */
    ~SWaterSubsystem() override;

    /** Registers the subsystem with the component types whose worlds need it */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    void Initialize(class MSession& Session) override;
    void OnStart(MWorld& World) override;
    void OnUpdate(MWorld& World, float DeltaTime) override;
    void OnEditUpdate(MWorld& World, float DeltaTime) override;

    /** The surface of the water that Point is in, or else that of the highest water below it; unset with neither */
    [[nodiscard]] TOptional<FWaterSurface> FindSurface(const FVector& Point) const;

    /** How deep Point is under water, in centimeters; 0 out of it */
    [[nodiscard]] float GetDepth(const FVector& Point) const;

    [[nodiscard]] bool IsLoading() const override;

private: // Types
    /** One body of water */
    struct FMade final
    {
        /** Its entity */
        FEntity Entity;

        /** What it is made from */
        CWaterComponent Values;
        CSplineComponent Spline;

        /** What its body gets, shared with the builds */
        TSharedPtr<const FWaterSource> Source;

        /** Its surface */
        TUniquePtr<MMeshPartition> Pieces;

        /** Where each piece is in the space of the entity, its Level left out */
        TArray<FVector> Origins;
    };

private: // Functions
    /** Makes the water that changed again */
    void Refresh(MWorld& World);

    /** Gives Made the pieces of what it is made from */
    void SetPieces(FMade& Made) const;

    /** Shows the meshes that are finished */
    void ShowFinished();

    /** Shows the mesh of piece Piece of Made */
    static void ShowPiece(const FMade& Made, int32 Piece);

    /** What the surface of Values looks like */
    [[nodiscard]] static FMeshMaterial MakeMaterial(const CWaterComponent& Values);

private: // Variables
    /** Runs the builds, or null; the application owns it */
    class MJobSystem* Jobs = nullptr;

    /** Keeps the meshes; the application owns it */
    class MAssetLoader* Loader = nullptr;

    /** Each body of water */
    TArray<FMade> Waters;

    /** The entities whose water or spline changed */
    int32 Changes = -1;
};
