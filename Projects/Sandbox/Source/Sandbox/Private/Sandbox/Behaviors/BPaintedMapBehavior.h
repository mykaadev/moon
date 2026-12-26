#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"

// Paints an image made in code with a brush that goes around, and shows it on its terrain and on a ball above
class BPaintedMapBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnStart() override;
    void OnFixedUpdate(float FixedDeltaTime) override;
    void OnDestroy() override;
    //~ End BBehavior

private: // Functions
    /** Paints one dab of the brush around the pixel X, Y */
    void Paint(int32 X, int32 Y);

private: // Variables
    /** How many pixels the image is wide and high */
    MPROPERTY(EditAnywhere, ClampMin(16), ClampMax(4096))
    int32 Size = 2048;

    /** How many pixels the brush reaches */
    MPROPERTY(EditAnywhere, ClampMin(1), ClampMax(1024), Units("px"))
    int32 Radius = 160;

    /** True to show the image's pixels as sharp squares */
    MPROPERTY(EditAnywhere)
    bool bSharpPixels = false;

    /** The image and the ball that shows it, made at the start */
    FAssetId Image;
    FAssetId Ball;

    /** Keeps both; null before the start */
    class MAssetLoader* Loader = nullptr;

    /** How many dabs were painted */
    int32 Dabs = 0;
};
