#include "ViewportPanel/MEditorViewCamera.h"

#include <cmath>

FVector MEditorViewCamera::GetForward() const
{
    switch (View)
    {
    case EEditorView::Top:         return {0.0f, 0.0f, -1.0f};
    case EEditorView::Bottom:      return {0.0f, 0.0f, 1.0f};
    case EEditorView::Front:       return {1.0f, 0.0f, 0.0f};
    case EEditorView::Back:        return {-1.0f, 0.0f, 0.0f};
    case EEditorView::Right:       return {0.0f, -1.0f, 0.0f};
    case EEditorView::Left:        return {0.0f, 1.0f, 0.0f};
    case EEditorView::Perspective: break;
    }
    const float YawRadians = FMath::DegreesToRadians(Yaw);
    const float PitchRadians = FMath::DegreesToRadians(Pitch);
    return {FMath::Cos(PitchRadians) * FMath::Cos(YawRadians), FMath::Cos(PitchRadians) * FMath::Sin(YawRadians), -FMath::Sin(PitchRadians)};
}

FVector MEditorViewCamera::GetRight() const
{
    switch (View)
    {
    case EEditorView::Top:         return {0.0f, 1.0f, 0.0f};
    case EEditorView::Bottom:      return {0.0f, -1.0f, 0.0f};
    case EEditorView::Front:       return {0.0f, 1.0f, 0.0f};
    case EEditorView::Back:        return {0.0f, -1.0f, 0.0f};
    case EEditorView::Right:       return {1.0f, 0.0f, 0.0f};
    case EEditorView::Left:        return {-1.0f, 0.0f, 0.0f};
    case EEditorView::Perspective: break;
    }
    return FVector::CrossProduct({0.0f, 0.0f, 1.0f}, GetForward()).GetSafeNormal();
}

FVector MEditorViewCamera::GetUp() const
{
    switch (View)
    {
    case EEditorView::Top:         return {1.0f, 0.0f, 0.0f};
    case EEditorView::Bottom:      return {1.0f, 0.0f, 0.0f};
    case EEditorView::Perspective: break;
    default:                       return {0.0f, 0.0f, 1.0f};
    }
    return FVector::CrossProduct(GetForward(), GetRight());
}

FCameraView MEditorViewCamera::GetCameraView() const
{
    if (IsOrthographic())
    {
        return FCameraView::Orthographic(Target, GetForward(), GetRight(), GetUp(), PixelsPerCentimeter);
    }
    return FCameraView::Perspective(Target - GetForward() * Distance, GetForward(), GetRight(), GetUp(), FocalPerHeight);
}

FCameraPoint MEditorViewCamera::Project(const FVector& Location, FVector2 PictureSize) const
{
    return GetCameraView().Project(Location, PictureSize);
}

FVector MEditorViewCamera::Unproject(FVector2 Screen, FVector2 PictureSize) const
{
    const FCameraView Camera = GetCameraView();
    const FVector Start = Camera.GetRayStart(Screen, PictureSize);
    if (IsOrthographic())
    {
        return Start;
    }

    // The ray through the pixel meets the ground, or the plane through the target when it looks up
    const FVector Ray = Camera.GetRayDirection(Screen, PictureSize);
    if (Ray.Z < -1.0e-4f)
    {
        return Start + Ray * ((Target.Z - Start.Z) / Ray.Z);
    }
    return Start + Ray * Distance;
}

void MEditorViewCamera::Pan(FVector2 Delta)
{
    const float Scale = IsOrthographic() ? 1.0f / PixelsPerCentimeter : Distance / 800.0f;
    Target = Target - GetRight() * (Delta.X * Scale) + GetUp() * (Delta.Y * Scale);
}

void MEditorViewCamera::Zoom(float Steps, FVector2 ScreenPoint, FVector2 PictureSize)
{
    if (!IsOrthographic())
    {
        Distance = FMath::Clamp(Distance * std::pow(1.15f, -Steps), 100.0f, 200000.0f);
        return;
    }
    const FVector Before = Unproject(ScreenPoint, PictureSize);
    PixelsPerCentimeter = FMath::Clamp(PixelsPerCentimeter * std::pow(1.15f, Steps), 0.005f, 20.0f);
    const FVector After = Unproject(ScreenPoint, PictureSize);
    Target = Target + Before - After;
}

void MEditorViewCamera::Orbit(FVector2 Delta)
{
    Yaw += Delta.X * 0.35f;
    Pitch = FMath::Clamp(Pitch + Delta.Y * 0.25f, -10.0f, 89.0f);
}

FStringView MEditorViewCamera::GetName(EEditorView View)
{
    switch (View)
    {
    case EEditorView::Perspective: return "Perspective";
    case EEditorView::Top:         return "Top";
    case EEditorView::Bottom:      return "Bottom";
    case EEditorView::Front:       return "Front";
    case EEditorView::Back:        return "Back";
    case EEditorView::Right:       return "Right";
    case EEditorView::Left:        return "Left";
    }
    return "";
}

FStringView MEditorViewCamera::GetShortcut(EEditorView View)
{
    switch (View)
    {
    case EEditorView::Perspective: return "5";
    case EEditorView::Top:         return "7";
    case EEditorView::Bottom:      return "Ctrl 7";
    case EEditorView::Front:       return "1";
    case EEditorView::Back:        return "Ctrl 1";
    case EEditorView::Right:       return "3";
    case EEditorView::Left:        return "Ctrl 3";
    }
    return "";
}
