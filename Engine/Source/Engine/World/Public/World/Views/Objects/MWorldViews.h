#pragma once

#include "Core/CoreMinimal.h"
#include "World/Views/Types/FWorldView.h"

// Who looks at a world: the pictures that were drawn of it in the last frame. Systems ask it what may rest or be less exact, such
// as a cloth behind the camera. While nobody has drawn the world, as in a test, everything counts as seen from close up
class MWorldViews final
{
public: // Functions
    /** Tells that View is drawn of the world. The first one of a frame takes the place of those of the frame before */
    void Add(const FWorldView& View);

    /** Tells that the next picture is one of a new frame; the world calls it once for each frame */
    void EndFrame() { bEnded = true; }

    /** Moves the views with the world's origin, by Offset */
    void Shift(const FVector& Offset);

    /** The pictures of the last frame, in the order they were drawn */
    [[nodiscard]] TArrayView<const FWorldView> GetAll() const { return Views; }

    /** True when some of the ball around Middle may be on a picture */
    [[nodiscard]] bool MaySee(const FVector& Middle, float Radius) const;

    /** The same for something that throws a shadow, which may be on a picture when the thing itself is not */
    [[nodiscard]] bool MaySeeWithShadow(const FVector& Middle, float Radius) const { return MaySee(Middle, Radius + ShadowReach); }

    /** How far Location is from the closest eye, in centimeters */
    [[nodiscard]] float GetDistance(const FVector& Location) const;

    /** How large something of Size centimeters at Middle is on the picture that shows it largest, in the lines of a large picture */
    [[nodiscard]] float GetPixels(const FVector& Middle, float Size) const;

public: // Variables
    /** The lines of a large picture, for work that must suit any size of the picture */
    static constexpr float Lines = 2160.0f;

    /** How far away from a thing its shadow is expected, in centimeters */
    static constexpr float ShadowReach = 1500.0f;

private: // Variables
    /** The pictures */
    TArray<FWorldView> Views;

    /** True once the frame of Views is over */
    bool bEnded = false;
};
