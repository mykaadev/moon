#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/FPosedView.h"

// How much of a mesh that follows a pose the views of a frame need: the GPU moves only the corners that some view can tell apart
class LPosedDetailLibrary final
{
public: // Functions
    LPosedDetailLibrary() = delete;

    /** What View sees, for GetNeededError */
    [[nodiscard]] static FPosedView MakeView(const struct FDrawScene& Scene);

    /** The error that View allows a mesh whose detail rules give Values, in the sphere at Center, relative to the world's origin, in centimeters of the world: that of
     * the camera, or of its shadow when bCastsShadow. MaxFloat when it sees neither */
    [[nodiscard]] static float GetNeededError(
        const FPosedView& View, const FDetailValues& Values, const FVector& Center, float Radius, bool bCastsShadow);

private: // Functions
    /** True when a sphere at Center, relative to the eye, that moves by Way touches what Planes enclose */
    [[nodiscard]] static bool Touches(const TStaticArray<FPlane, 6>& Planes, const FVector& Center, float Radius, const FVector& Way);
};
