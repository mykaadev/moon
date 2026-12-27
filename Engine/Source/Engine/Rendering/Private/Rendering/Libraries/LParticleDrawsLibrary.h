#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/FDrawList.h"

// Puts the particles that a view sees in the order they are drawn in
class LParticleDrawsLibrary final
{
public: // Functions
    LParticleDrawsLibrary() = delete;

    /** The places in the view's Particles of those that Scene sees, farthest first */
    [[nodiscard]] static TArray<int32> FindSeen(const FDrawScene& Scene);

    /** How many particles those at Seen have together */
    [[nodiscard]] static int32 Count(const FDrawScene& Scene, TArrayView<const int32> Seen);

    /** Writes the particles at Seen to Out, and how they look to OutGroups. Those that cover what is behind them come farthest first */
    static void Write(const FDrawScene& Scene, TArrayView<const int32> Seen, FRenderParticle* Out, FDrawParticleGroup* OutGroups);

private:
    /** True when some of the box from Min to Max, relative to the eye, may be on the picture */
    [[nodiscard]] static bool IsSeen(const FMatrix44& ViewProjection, const FVector& Min, const FVector& Max);

    /** The places of Particles in Out, farthest along Forward first */
    static void SortByDistance(TArrayView<const FRenderParticle> Particles, const FVector& Forward, TArray<uint32>& Out, TArray<uint32>& Room);
};
