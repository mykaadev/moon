#pragma once

#include "Assets/Types/FAssetId.h"
#include "Blockout/Components/CBlockoutMeshComponent.h"
#include "Core/CoreMinimal.h"
#include "MeshPartition/Partition/Objects/MMeshPartition.h"
#include "World/Objects/MWorld.h"
#include "World/Subsystems/SSubsystem.h"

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
    /** The pieces of a blockout mesh, one for each material */
    struct FPieces final
    {
        /** Their materials */
        TArray<FAssetId> Materials;

        /** Their meshes, or null */
        TUniquePtr<MMeshPartition> Meshes;
    };

    /** One blockout mesh */
    struct FMade final
    {
        /** Its entity */
        FEntity Entity;

        /** What it is made from */
        CBlockoutMeshComponent Values;

        /** What it shows */
        FPieces Shown;

        /** With other materials, what it shows together once every mesh is built */
        FPieces Next;
    };

private: // Functions
    /** Makes the meshes that changed again */
    void Refresh(MWorld& World);

    /** Gives Made the pieces of what it is made from */
    void SetPieces(FMade& Made) const;

    /** Shows the meshes that are finished, and waits for those of a new floor; bWait waits for all */
    void ShowFinished(bool bWait = false);

    /** Shows the next pieces of Made instead of the last ones */
    static void ShowNext(FMade& Made);

    /** Shows every piece of Made */
    static void ShowAll(const FMade& Made);

    /** True when bodies meet Made */
    [[nodiscard]] static bool Collides(const FMade& Made);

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
