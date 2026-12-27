#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FVector.h"

// One particle to draw, as the particles' shader reads it
struct FRenderParticle final
{
    /** Its middle, in the world */
    FVector Position;

    /** How tall it is, in centimeters */
    float Size = 1.0f;

    /** Its color, eight bits per channel, red lowest */
    uint32 Color = 0xFFFFFFFF;

    /** How far it is turned: 65536 is a whole turn */
    uint16 Turn = 0;

    /** Which picture of a sheet it shows, in 256ths, so that one can blend into the next */
    uint16 Frame = 0;

    /** Which way it is stretched, folded from a sphere onto a square; from -32767 to 32767 */
    int16 AlongX = 0;
    int16 AlongY = 0;

    /** How much longer than its size it is along that way, in 256ths of its size */
    uint16 Stretch = 0;

    /** Which of the drawn emitters it is of. The renderer writes it */
    uint16 Group = 0;

    /** Sets the way it is stretched, of length 1 */
    void SetAlong(const FVector& Way)
    {
        const float Fold = 1.0f / LMathLibrary::Max(LMathLibrary::Abs(Way.X) + LMathLibrary::Abs(Way.Y) + LMathLibrary::Abs(Way.Z), 1.0e-6f);
        float X = Way.X * Fold;
        float Y = Way.Y * Fold;
        if (Way.Z < 0.0f)
        {
            const float Before = X;
            X = (1.0f - LMathLibrary::Abs(Y)) * (X >= 0.0f ? 1.0f : -1.0f);
            Y = (1.0f - LMathLibrary::Abs(Before)) * (Y >= 0.0f ? 1.0f : -1.0f);
        }
        AlongX = static_cast<int16>(X * 32767.0f);
        AlongY = static_cast<int16>(Y * 32767.0f);
    }

    /** The way it is stretched, about of length 1 */
    [[nodiscard]] FVector GetAlong() const
    {
        FVector Way = FVector(static_cast<float>(AlongX) / 32767.0f, static_cast<float>(AlongY) / 32767.0f, 0.0f);
        Way.Z = 1.0f - LMathLibrary::Abs(Way.X) - LMathLibrary::Abs(Way.Y);
        const float Under = LMathLibrary::Max(-Way.Z, 0.0f);
        Way.X += Way.X >= 0.0f ? -Under : Under;
        Way.Y += Way.Y >= 0.0f ? -Under : Under;
        return Way.GetSafeNormal();
    }
};
static_assert(sizeof(FRenderParticle) == 32, "The particles' shader reads 32 bytes per particle");

// The particles of one emitter and how they look
struct FRenderParticles final
{
    /** The particles, shared by every view that shows them */
    TSharedPtr<const TArray<FRenderParticle>> Each;

    /** Where their effect is, in the world. Farther effects are drawn first, and those of one place in the order of the view */
    FVector Place;

    /** The box around them, in the world */
    FVector BoundsMin;
    FVector BoundsMax;

    /** The picture on each; empty for a soft round dot */
    FAssetId Texture;

    /** The same once it is loaded, which the world's renderer finds */
    const class ATextureAsset* Image = nullptr;

    /** How many pictures the texture has across and down */
    int32 Columns = 1;
    int32 Rows = 1;

    /** How wide a particle is for each centimeter of its height */
    float Aspect = 1.0f;

    /** True when each picture of the sheet blends into the next */
    bool bBlendsFrames = false;

    /** True when they add their light to what is behind, such as sparks; false when they cover it, such as smoke */
    bool bAdds = false;

    /** True when the scene lights them; false when they have a light of their own */
    bool bLit = false;

    /** How bright that light is: 1 is white on the screen, and more glows */
    float Brightness = 1.0f;

    /** How far in front of a surface they start to fade into it, in centimeters */
    float Softness = 0.0f;

    /** Among 2D sprites, their place from the back to the front */
    int32 DrawOrder = 0;
};
