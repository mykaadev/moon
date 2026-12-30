#pragma once

#include "World/Solids/Interfaces/ISolids.h"

// All that is solid in a world, whichever of its subsystems knows it. What only has to know where something is, such as wind,
// particles or sounds, asks here, and works in 2D and in 3D without a word about either physics
class MWorldSolids final : public ISolids
{
public: // Functions
    /** Adds what a subsystem knows. It lives as long as the world */
    void Add(ISolids& Solids) { All.Add(&Solids); }

    /** True when no subsystem of the world knows of solid things */
    [[nodiscard]] bool IsEmpty() const { return All.IsEmpty(); }

    //~ Begin ISolids
    [[nodiscard]] TOptional<FSolidHit> FindSolid(const FVector& From, const FVector& To) const override;
    [[nodiscard]] TOptional<FVector> FindLastStill(const FVector& From, const FVector& To) const override;
    [[nodiscard]] uint64 GetStillNumber(const FVector& Min, const FVector& Max) const override;
    [[nodiscard]] bool MayHaveSolid(const FVector& Min, const FVector& Max) const override;
    [[nodiscard]] bool HasSolid(const FVector& Min, const FVector& Max) const override;
    void AddBodies(class MWorld& World, const FVector& Min, const FVector& Max, TArray<FSolidBody>& Out) const override;
    [[nodiscard]] TOptional<FCharacterBody> FindCharacterBody(FEntity Entity) const override;
    [[nodiscard]] FCharacterMoved MoveCharacter(const FCharacterMove& Move, float DeltaTime) const override;
    TOptional<float> Push(FEntity Entity, const FVector& Direction, float Speed, float MostImpulse) override;
    [[nodiscard]] TOptional<FLooseBody> FindLooseBody(FEntity Entity) const override;
    void AddForceAt(FEntity Entity, const FVector& Force, const FVector& Point) override;
    //~ End ISolids

private: // Variables
    /** What each subsystem knows */
    TArray<ISolids*> All;
};
