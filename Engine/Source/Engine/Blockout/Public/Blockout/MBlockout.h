#pragma once

#include "Assets/FAssetId.h"
#include "Blockout/Components/BlockoutComponents.h"
#include "CoreMinimal.h"
#include "Partition/MMeshPartition.h"
#include "World/MSubsystem.h"
#include "World/MWorld.h"

// Shows the blockout meshes of a world as generated meshes, one for each material, and gives them collision
class MBlockout final : public MSubsystem
{
public: // Functions
    /** Lets go of the meshes */
    ~MBlockout() override;

    /** Registers the subsystem with the component type whose worlds need it */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    void Initialize(class MSession& Session) override;
    void OnStart(MWorld& World) override;
    void OnUpdate(MWorld& World, float DeltaTime) override;
    void OnEditUpdate(MWorld& World, float DeltaTime) override;

    [[nodiscard]] bool IsLoading() const override;

private: // Types
    /** One blockout mesh */
    struct FMade final
    {
        /** Its entity */
        MEntity Entity;

        /** What it is made from */
        FBlockoutMeshComponent Values;

        /** The materials of its pieces, in their order */
        TArray<FAssetId> Materials;

        /** Its meshes, one for each material */
        TUniquePtr<MMeshPartition> Pieces;
    };

private: // Functions
    /** Makes the meshes that changed again */
    void Refresh(MWorld& World);

    /** Gives Made the pieces of what it is made from */
    void SetPieces(FMade& Made) const;

    /** Shows the meshes that are finished; bWait waits for all */
    void ShowFinished(bool bWait = false);

    /** Shows the mesh of piece Piece of Made */
    static void ShowPiece(const FMade& Made, int32 Piece);

private: // Variables
    /** Runs the builds, or null; the application owns it */
    class MJobSystem* Jobs = nullptr;

    /** Keeps the meshes; the application owns it */
    class MAssetLoader* Loader = nullptr;

    /** Each blockout mesh */
    TArray<FMade> Meshes;

    /** The entities whose blockout mesh changed */
    int32 Changes = -1;
};
