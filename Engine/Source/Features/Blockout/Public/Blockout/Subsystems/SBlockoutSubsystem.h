#pragma once

#include "Assets/Types/FAssetId.h"
#include "Blockout/Components/CBlockoutMeshComponent.h"
#include "Core/CoreMinimal.h"
#include "MeshPartition/Partition/Objects/MPieceChildren.h"
#include "World/Objects/MWorld.h"
#include "World/Subsystems/SSubsystem.h"
#include "World/Types/TEntityFollower.h"

// Shows the blockout meshes of a world as generated meshes, one for each material, and gives them collision
class SBlockoutSubsystem final : public SSubsystem
{
public: // Functions
    /** Lets go of the meshes */
    ~SBlockoutSubsystem() override;

    /** Registers the subsystem with the component type whose worlds need it */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    void Initialize(class MSession& Session) override;
    void OnStart(MWorld& World) override;
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;
    void OnUpdate(MWorld& World, float DeltaTime) override;
    void OnEditUpdate(MWorld& World, float DeltaTime) override;

    [[nodiscard]] bool IsLoading() const override;

private: // Types
    /** One blockout mesh */
    struct FMade final
    {
        /** Its entity */
        FEntity Entity;

        /** What it is made from */
        CBlockoutMeshComponent Values;

        /** Its meshes, one for each material; other materials are another layout */
        TUniquePtr<MPieceChildren> Pieces;
    };

private: // Functions
    /** Makes the meshes that changed again; true when any did */
    bool Refresh(MWorld& World);

    /** Gives Made the pieces of what its entity says now */
    void SetPieces(FMade& Made) const;

    /** Shows the meshes that are finished, and waits for those of a new floor; bWait waits for all */
    void ShowFinished(bool bWait = false);

    /** True when bodies meet Made */
    [[nodiscard]] static bool Collides(const FMade& Made);

    /** Gives Child, which shows a piece of Made, its shadows and what bodies meet */
    static void ShowPiece(const FMade& Made, FEntity Child);

private: // Variables
    /** Runs the builds, or null; the application owns it */
    class MJobSystem* Jobs = nullptr;

    /** Keeps the meshes; the application owns it */
    class MAssetLoader* Loader = nullptr;

    /** Each blockout mesh */
    TEntityFollower<FMade, CBlockoutMeshComponent> Meshes;
};
