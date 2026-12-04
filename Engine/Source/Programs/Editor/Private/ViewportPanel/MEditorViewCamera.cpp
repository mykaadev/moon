#include "ViewportPanel/MEditorViewCamera.h"

#include <cmath>

// How far a drag of one pixel turns the perspective view, in degrees: around the target, and around the eye
static constexpr float OrbitYawPerPixel = 0.35f;
static constexpr float OrbitPitchPerPixel = 0.25f;
static constexpr float LookPerPixel = 0.2f;

// How far the perspective view may look up or down, in degrees
static constexpr float PitchLimit = 89.0f;

// The range of the orthographic zoom, in pixels per centimeter, and of the flying speed, in centimeters per second
static constexpr float MinimumPixelsPerCentimeter = 0.005f;
static constexpr float MaximumPixelsPerCentimeter = 20.0f;
static constexpr float MinimumFlySpeed = 10.0f;
static constexpr float MaximumFlySpeed = 200000.0f;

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
    // Level with the ground whatever the pitch, so the view never rolls
    const float YawRadians = FMath::DegreesToRadians(Yaw);
    return {-FMath::Sin(YawRadians), FMath::Cos(YawRadians), 0.0f};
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

FVector MEditorViewCamera::GetEye() const
{
    return IsOrthographic() ? Target : Target - GetForward() * Distance;
}

FQuat MEditorViewCamera::GetRotation() const
{
    // The rotation matrix whose columns are forward, right and up, as a quaternion
    const FVector Forward = GetForward();
    const FVector Right = GetRight();
    const FVector Up = GetUp();
    const float M00 = Forward.X, M10 = Forward.Y, M20 = Forward.Z;
    const float M01 = Right.X, M11 = Right.Y, M21 = Right.Z;
    const float M02 = Up.X, M12 = Up.Y, M22 = Up.Z;
    const float Trace = M00 + M11 + M22;
    if (Trace > 0.0f)
    {
        const float S = FMath::Sqrt(Trace + 1.0f) * 2.0f;
        return FQuat{(M21 - M12) / S, (M02 - M20) / S, (M10 - M01) / S, 0.25f * S}.GetNormalized();
    }
    if (M00 > M11 && M00 > M22)
    {
        const float S = FMath::Sqrt(1.0f + M00 - M11 - M22) * 2.0f;
        return FQuat{0.25f * S, (M01 + M10) / S, (M02 + M20) / S, (M21 - M12) / S}.GetNormalized();
    }
    if (M11 > M22)
    {
        const float S = FMath::Sqrt(1.0f + M11 - M00 - M22) * 2.0f;
        return FQuat{(M01 + M10) / S, 0.25f * S, (M12 + M21) / S, (M02 - M20) / S}.GetNormalized();
    }
    const float S = FMath::Sqrt(1.0f + M22 - M00 - M11) * 2.0f;
    return FQuat{(M02 + M20) / S, (M12 + M21) / S, 0.25f * S, (M10 - M01) / S}.GetNormalized();
}

float MEditorViewCamera::GetFieldOfView()
{
    return FMath::RadiansToDegrees(2.0f * std::atan(0.5f / FocalPerHeight));
}

FCameraView MEditorViewCamera::GetCameraView() const
{
    if (IsOrthographic())
    {
        return FCameraView::Orthographic(Target, GetForward(), GetRight(), GetUp(), PixelsPerCentimeter);
    }
    return FCameraView::Perspective(GetEye(), GetForward(), GetRight(), GetUp(), FocalPerHeight);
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

FVector MEditorViewCamera::UnprojectToGround(FVector2 Screen, FVector2 PictureSize) const
{
    const FCameraView Camera = GetCameraView();
    const FVector Start = Camera.GetRayStart(Screen, PictureSize);
    const FVector Ray = Camera.GetRayDirection(Screen, PictureSize);
    if (IsOrthographic() || Ray.Z > -1.0e-4f || Start.Z <= 0.0f)
    {
        return Unproject(Screen, PictureSize);
    }
    return Start + Ray * (-Start.Z / Ray.Z);
}

void MEditorViewCamera::Pan(FVector2 Delta, FVector2 PictureSize)
{
    // The world size of a pixel at the target, so the point there stays under the mouse
    const float Scale = IsOrthographic() ? 1.0f / PixelsPerCentimeter : Distance / (FocalPerHeight * FMath::Max(PictureSize.Y, 1.0f));
    Target = Target - GetRight() * (Delta.X * Scale) + GetUp() * (Delta.Y * Scale);
}

void MEditorViewCamera::Zoom(float Steps, FVector2 ScreenPoint, FVector2 PictureSize)
{
    const float Factor = std::pow(1.15f, -Steps);
    if (!IsOrthographic())
    {
        if (Steps < 0.0f)
        {
            Distance = FMath::Clamp(Distance * Factor, MinimumDistance, MaximumDistance);
            return;
        }

        // The eye moves toward the target; near it, the target moves on too, so the view goes through it
        const float Advance = FMath::Max(Distance * (1.0f - Factor), MinimumDistance * (1.0f - Factor));
        const float Left = Distance - Advance;
        if (Left < MinimumDistance)
        {
            Target = Target + GetForward() * (MinimumDistance - Left);
        }
        Distance = FMath::Max(Left, MinimumDistance);
        return;
    }
    const FVector Before = Unproject(ScreenPoint, PictureSize);
    PixelsPerCentimeter = FMath::Clamp(PixelsPerCentimeter / Factor, MinimumPixelsPerCentimeter, MaximumPixelsPerCentimeter);
    const FVector After = Unproject(ScreenPoint, PictureSize);
    Target = Target + Before - After;
}

void MEditorViewCamera::Orbit(FVector2 Delta)
{
    Yaw += Delta.X * OrbitYawPerPixel;
    Pitch = FMath::Clamp(Pitch + Delta.Y * OrbitPitchPerPixel, -PitchLimit, PitchLimit);
}

void MEditorViewCamera::Look(FVector2 Delta)
{
    const FVector Eye = GetEye();
    Yaw += Delta.X * LookPerPixel;
    Pitch = FMath::Clamp(Pitch + Delta.Y * LookPerPixel, -PitchLimit, PitchLimit);
    Target = Eye + GetForward() * Distance;
}

void MEditorViewCamera::Fly(const FVector& Move, float Seconds)
{
    const FVector Offset = GetForward() * Move.X + GetRight() * Move.Y + FVector::Up() * Move.Z;
    Target = Target + Offset * (FlySpeed * Seconds);
}

void MEditorViewCamera::ChangeFlySpeed(float Steps)
{
    FlySpeed = FMath::Clamp(FlySpeed * std::pow(1.25f, Steps), MinimumFlySpeed, MaximumFlySpeed);
}

void MEditorViewCamera::LookFrom(const FVector& Eye, const FVector& Forward)
{
    const FVector Direction = Forward.GetSafeNormal();
    if (Direction.LengthSquared() <= 0.0f)
    {
        return;
    }
    View = EEditorView::Perspective;
    Yaw = FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
    Pitch = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(-Direction.Z, -1.0f, 1.0f)));
    Target = Eye + GetForward() * Distance;
}

void MEditorViewCamera::Frame(const FVector& Min, const FVector& Max, FVector2 PictureSize)
{
    // The sphere around the box fits inside the narrower angle of the view, with a little room
    static constexpr float Room = 1.15f;
    Target = (Min + Max) * 0.5f;
    const float Radius = FMath::Max((Max - Min).Length() * 0.5f, 25.0f);
    if (PictureSize.X < 1.0f || PictureSize.Y < 1.0f)
    {
        return;
    }
    if (IsOrthographic())
    {
        PixelsPerCentimeter = FMath::Clamp(FMath::Min(PictureSize.X, PictureSize.Y) / (Radius * 2.0f * Room), MinimumPixelsPerCentimeter, MaximumPixelsPerCentimeter);
        return;
    }
    const float HalfHeight = std::atan(0.5f / FocalPerHeight);
    const float HalfWidth = std::atan(0.5f * PictureSize.X / (PictureSize.Y * FocalPerHeight));
    Distance = FMath::Clamp(Radius * Room / FMath::Sin(FMath::Min(HalfHeight, HalfWidth)), MinimumDistance, MaximumDistance);
}

void MEditorViewCamera::SwitchView(EEditorView NewView, FVector2 PictureSize)
{
    // A pixel at the target covers as much of the world before and after
    const float Height = PictureSize.Y;
    if (Height >= 1.0f && IsOrthographic() && NewView == EEditorView::Perspective)
    {
        Distance = FMath::Clamp(FocalPerHeight * Height / PixelsPerCentimeter, MinimumDistance, MaximumDistance);
    }
    else if (Height >= 1.0f && !IsOrthographic() && NewView != EEditorView::Perspective)
    {
        PixelsPerCentimeter = FMath::Clamp(FocalPerHeight * Height / Distance, MinimumPixelsPerCentimeter, MaximumPixelsPerCentimeter);
    }
    View = NewView;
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
