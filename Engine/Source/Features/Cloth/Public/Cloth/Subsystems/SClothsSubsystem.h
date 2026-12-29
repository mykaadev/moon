#pragma once

#include "Core/CoreMinimal.h"
#include "World/Subsystems/SSubsystem.h"

// Moves every Cloth of a world in each fixed step, and shows it on its mesh or its sprite
class SClothsSubsystem final : public SSubsystem
{
public: // Functions
    /** Constructor */
    SClothsSubsystem();

    /** Lets go of every cloth */
    ~SClothsSubsystem() override;

    /** Registers the subsystem with Types, which worlds make with their first Cloth */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    //~ Begin SSubsystem
    void Initialize(class MSession& Session) override;
    void OnFixedUpdate(class MWorld& World, float FixedDeltaTime) override;
    void OnUpdate(MWorld& World, float DeltaTime) override;
    void OnOriginShifted(MWorld& World, const FVector& Offset) override;
    //~ End SSubsystem

private: // Functions
    /** Makes what new Cloths need once their mesh is read, and lets go of those whose Cloth, mesh or sprite is gone */
    void FindCloths(MWorld& World);

    /** Brings Cloth to what its entity says now; false when it must be made again */
    [[nodiscard]] bool Follow(MWorld& World, struct FClothState& Cloth) const;

    /** Works out the shape that Cloth takes from the mesh Data, or logs why it has none */
    static void MakeShape(FClothState& Cloth, const struct FMeshData& Data);

    /** Lets Cloth be the picture of Sprite, which hangs on Plane. One that it already is, but mirrored or moved, turns over with it */
    static void PlacePicture(FClothState& Cloth, const struct FSpriteShape& Sprite, const struct FScenePlane& Plane);

    /** Writes where the entity of Cloth is, the wind there and what is close to it. False when it rests */
    [[nodiscard]] bool Prepare(MWorld& World, const TOptional<struct FRenderWind>& Wind, FClothState& Cloth) const;

private: // Variables
    /** Has the meshes; null when the session has none, and then nothing moves */
    class MAssetLoader* Loader = nullptr;

    /** Shares the work; null when the session has none */
    class MJobSystem* Jobs = nullptr;

    /** The cloths that move, each at a place that stays */
    TArray<TUniquePtr<FClothState>> Cloths;
};
