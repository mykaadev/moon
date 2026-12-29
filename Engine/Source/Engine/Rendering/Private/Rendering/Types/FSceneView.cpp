#include "Rendering/Types/RenderingTypes.h"

// The narrowest and the widest vertical field of view drawn, in degrees
static constexpr float MinFieldOfView = 1.0f;
static constexpr float MaxFieldOfView = 170.0f;

// How far depth reaches each way around the eye without perspective, in centimeters
static constexpr float OrthographicDepth = 1000000.0f;

FMatrix44 FSceneView::GetViewProjection(FVector2 ViewportSize) const
{
    const FVector2 Shown = GetShownSize(ViewportSize, 1.0f);
    const FMatrix44 Lens = IsPerspective()
        ? FMatrix44::Perspective(LMathLibrary::DegreesToRadians(LMathLibrary::Clamp(FieldOfView, MinFieldOfView, MaxFieldOfView)),
              Shown.X / Shown.Y, LMathLibrary::Max(NearClip, 0.01f))
        : FMatrix44::Orthographic(Shown.X, Shown.Y, -OrthographicDepth, OrthographicDepth);

    // Drawing is relative to the eye, so places far from the world's origin keep their precision
    return Lens * FMatrix44::View(FVector::Zero(), Rotation);
}

FVector2 FSceneView::GetShownSize(FVector2 ViewportSize, float Depth) const
{
    const float Aspect = LMathLibrary::Max(ViewportSize.X, 1.0f) / LMathLibrary::Max(ViewportSize.Y, 1.0f);
    if (IsPerspective())
    {
        const float Height = 2.0f * Depth * GetTanHalfFieldOfView();
        return FVector2(Height * Aspect, Height);
    }

    // Without perspective, the view's shorter side shows ViewSize
    const float Shorter = LMathLibrary::Max(ViewSize, 1.0f);
    return Aspect >= 1.0f ? FVector2(Shorter * Aspect, Shorter) : FVector2(Shorter, Shorter / Aspect);
}

float FSceneView::GetTanHalfFieldOfView() const
{
    return LMathLibrary::Tan(LMathLibrary::DegreesToRadians(LMathLibrary::Clamp(FieldOfView, MinFieldOfView, MaxFieldOfView)) * 0.5f);
}

FWorldView FSceneView::GetWorldView() const
{
    FWorldView View;
    View.Eye = Eye;
    View.Forward = GetForward();
    (IsPerspective() ? View.HalfHeightAway : View.HalfHeight) = IsPerspective() ? GetTanHalfFieldOfView() : LMathLibrary::Max(ViewSize, 1.0f) * 0.5f;
    return View;
}
