#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "World/Subsystems/SSubsystem.h"

// Makes a very detailed rock in code, cut into clusters with levels as cooking a model does
class SRockMakerSubsystem final : public SSubsystem
{
public: // Functions
    //~ Begin SSubsystem
    void Initialize(class MSession& Session) override;
    //~ End SSubsystem

    /** The rock whose six sides are each cut Side by Side squares, made now if it was not before */
    [[nodiscard]] FAssetId GetRock(int32 Side) const;

private: // Functions
    /** The rock's mesh: a ball with ridges and dents */
    [[nodiscard]] static struct FMeshData MakeRock(int32 Side);

    /** Where line Index of a side of the cube lies, from -1 to 1, so that the lines are spread evenly on the ball */
    [[nodiscard]] static float GetSpread(int32 Index, int32 Side);

    /** Where the rock's surface lies in the direction Way from its middle */
    [[nodiscard]] static FVector GetSurface(const FVector& Way);

private: // Variables
    /** The rock's radius without its ridges, in centimeters */
    static constexpr float Radius = 250.0f;

    /** Keeps the rocks, for the renderer to find */
    class MAssetLoader* Loader = nullptr;

    /** Shares the work of cutting; null works on this thread */
    class MJobSystem* Jobs = nullptr;
};
