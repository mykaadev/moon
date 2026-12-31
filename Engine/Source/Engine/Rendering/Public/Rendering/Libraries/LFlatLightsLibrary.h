#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/FFlatLights.h"

// How the lights of a 2D scene fall on its sprites: how bright they are, and where what is solid keeps them out
class LFlatLightsLibrary final
{
public: // Functions
    LFlatLightsLibrary() = delete;

    /** True when the sprites of Frame show the light of its scene: a 2D scene with any light, seen as it is */
    [[nodiscard]] static bool AreLit(const struct FRenderFrame& Frame);

    /** The lights of Frame that reach the plane between Min and Max, without shadows; the exposure is not set yet */
    [[nodiscard]] static FFlatLights Make(const struct FRenderFrame& Frame, FVector2 Min, FVector2 Max);

    /** Gives each light of Lights that casts shadows its distances, from what is solid: Bodies, Alpha of the way from the step before to the last
     * one. A light inside something solid shines out of it, and each solid thing is lit itself: the shadow starts behind it */
    static void AddShadows(TArrayView<const struct FSolidBody> Bodies, float Alpha, FFlatLights& Lights);

    /** The light that Lights send to the point At of the plane, in lux, without shadows */
    [[nodiscard]] static FLinearColor GetLight(const FFlatLights& Lights, FVector2 At);

    /** The exposure value that an eye which sees the plane between Min and Max turns to */
    [[nodiscard]] static float Measure(const FFlatLights& Lights, FVector2 Min, FVector2 Max);

    /** What light in lux is multiplied by at the exposure value Ev */
    [[nodiscard]] static float GetScale(float Ev);

private: // Functions
    /** The corners of Body on Plane, counterclockwise */
    [[nodiscard]] static TArray<FVector2> GetOutline(const FSolidBody& Body, float Alpha, const FScenePlane& Plane);

    /** Keeps in Closeness how close to Light the thing with Corners ends and starts, where nothing is closer */
    static void AddShadow(TArrayView<const FVector2> Corners, const FFlatLight& Light, float* Closeness);
};
