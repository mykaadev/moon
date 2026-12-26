#pragma once

#include "Core/CoreMinimal.h"
#include "World/Subsystems/SSubsystem.h"

// Moves every Cloth of a world in each fixed step, and shows it on its mesh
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
    void AddToView(MWorld& World, struct FSceneView& View) override;
    //~ End SSubsystem

private: // Functions
    /** Makes what new Cloths need once their mesh is read, and lets go of those whose Cloth or mesh is gone */
    void FindCloths(MWorld& World);

    /** Works out the shape that Cloth takes from Data at Scale, or logs why it has none */
    static void MakeShape(struct FClothState& Cloth, const TSharedPtr<const struct FMeshData>& Data, const struct CClothComponent& Settings, const FVector& Scale);

    /** Writes where the entity of Cloth is, the wind there and what is close to it. False when it rests */
    [[nodiscard]] bool Prepare(MWorld& World, FClothState& Cloth) const;

    /** Runs Work for each of Count cloths, on several threads when there are */
    void RunEach(int32 Count, const TFunction<void(int32)>& Work) const;

private: // Variables
    /** Has the meshes; null when the session has none, and then nothing moves */
    class MAssetLoader* Loader = nullptr;

    /** Shares the work; null when the session has none */
    class MJobSystem* Jobs = nullptr;

    /** The cloths that move, each at a place that stays */
    TArray<TUniquePtr<FClothState>> Cloths;

    /** Where the views of the last frame look from; none before the first frame */
    TArray<FVector> Eyes;

    /** The same while the views of this frame are added */
    TArray<FVector> NextEyes;
};
