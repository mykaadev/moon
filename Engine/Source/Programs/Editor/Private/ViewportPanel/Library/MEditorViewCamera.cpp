#include "ViewportPanel/Data/MEditorViewCamera.h"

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

FViewPoint MEditorViewCamera::Project(const FVector& Location, FVector2 PictureSize) const
{
    const FVector Forward = GetForward();
    const FVector Right = GetRight();
    const FVector Up = GetUp();
    const FVector2 Center = PictureSize * 0.5f;
    if (IsOrthographic())
    {
        const FVector Offset = Location - Target;
        return {{Center.X + FVector::DotProduct(Offset, Right) * PixelsPerCentimeter, Center.Y - FVector::DotProduct(Offset, Up) * PixelsPerCentimeter}, FVector::DotProduct(Offset, Forward) + 1.0e6f};
    }
    const FVector Eye = Target - Forward * Distance;
    const FVector Offset = Location - Eye;
    const float Depth = FVector::DotProduct(Offset, Forward);
    const float Focal = PictureSize.Y * FocalPerHeight;
    const float Safe = FMath::Max(Depth, 1.0f);
    return {{Center.X + Focal * FVector::DotProduct(Offset, Right) / Safe, Center.Y - Focal * FVector::DotProduct(Offset, Up) / Safe}, Depth};
}

FVector MEditorViewCamera::Unproject(FVector2 Screen, FVector2 PictureSize) const
{
    const FVector2 Offset = Screen - PictureSize * 0.5f;
    if (IsOrthographic())
    {
        return Target + GetRight() * (Offset.X / PixelsPerCentimeter) - GetUp() * (Offset.Y / PixelsPerCentimeter);
    }

    // The ray through the pixel meets the ground, or the plane through the target when it looks up
    const FVector Forward = GetForward();
    const float Focal = PictureSize.Y * FocalPerHeight;
    const FVector Ray = (Forward + GetRight() * (Offset.X / Focal) - GetUp() * (Offset.Y / Focal)).GetSafeNormal();
    const FVector Eye = Target - Forward * Distance;
    if (Ray.Z < -1.0e-4f)
    {
        return Eye + Ray * ((Target.Z - Eye.Z) / Ray.Z);
    }
    return Eye + Ray * Distance;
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
