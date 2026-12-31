#include "Rendering/Types/FFlatFog.h"

#include "Rendering/Types/RenderingTypes.h"

TOptional<FFlatFog> FFlatFog::Find(const FSceneView& View, const FScenePlane& Plane)
{
    if (!Plane.bFlat || !View.Fog.IsSet() || !View.Look.IsPicture())
    {
        return {};
    }

    // As in a 3D scene: at the end of the visibility, a fiftieth of the contrast is left
    static constexpr float AtVisibility = 3.912f;
    const FRenderFog& Seen = View.Fog.GetValue();
    FFlatFog Fog;
    Fog.Plane = Plane;
    Fog.Density = AtVisibility / LMathLibrary::Max(Seen.Visibility, 1.0f);
    Fog.Base = View.Eye.Z - Seen.Above;
    Fog.Height = LMathLibrary::Max(Seen.Height, 1.0f);
    Fog.Color = Seen.Color;
    Fog.bLightShafts = Seen.bLightShafts;
    return Fog;
}

float FFlatFog::GetThickness(float Depth) const
{
    // From the side, all that lies between the plane and it. From above, all the air over it
    const float Above = Depth - Base;
    const float Way = IsThinner() ? LMathLibrary::Max(Depth, 0.0f)
        : Above > 0.0f ? Height * LMathLibrary::Exp(-Above / Height) : Height - Above;

    // In as many steps as a color has
    static constexpr float Steps = 255.0f;
    const float Hidden = LMathLibrary::Floor((1.0f - LMathLibrary::Exp(-Density * Way)) * Steps + 0.5f) / Steps;
    return -LMathLibrary::Log(1.0f - LMathLibrary::Min(Hidden, 0.999f));
}
