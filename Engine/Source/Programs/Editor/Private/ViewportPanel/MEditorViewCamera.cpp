#include "ViewportPanel/MEditorViewCamera.h"

#include <cmath>

// How far a drag of one pixel turns the perspective view, in degrees: around a point, and around the eye
static constexpr float OrbitYawPerPixel = 0.35f;
static constexpr float OrbitPitchPerPixel = 0.25f;
static constexpr float LookPerPixel = 0.2f;

// How far the perspective view may look up or down, in degrees
static constexpr float PitchLimit = 89.0f;

// The nearest and farthest the target may be from the eye in perspective, in centimeters
static constexpr float MinimumDistance = 50.0f;
static constexpr float MaximumDistance = 2000000.0f;

// The range of the orthographic zoom, in pixels per centimeter
static constexpr float MinimumPixelsPerCentimeter = 0.005f;
static constexpr float MaximumPixelsPerCentimeter = 20.0f;

// The range of the field of view a lens may have, in degrees
static constexpr float MinimumFieldOfView = 1.0f;
static constexpr float MaximumFieldOfView = 170.0f;

// How fast a smooth move closes in on its goal: the share of the way left that remains after a second is e to the minus this
static constexpr float SmoothRate = 12.0f;

// A smooth move ends when what is left is smaller than these: a share of the view's size, a share of the distance or zoom, and degrees
static constexpr float SnapPlace = 0.0005f;
static constexpr float SnapRatio = 0.0005f;
static constexpr float SnapDegrees = 0.01f;

FVector MEditorViewCamera::GetForward() const
{
    switch (Pose.View)
    {
    case EEditorView::Top:         return {0.0f, 0.0f, -1.0f};
    case EEditorView::Bottom:      return {0.0f, 0.0f, 1.0f};
    case EEditorView::Front:       return {1.0f, 0.0f, 0.0f};
    case EEditorView::Back:        return {-1.0f, 0.0f, 0.0f};
    case EEditorView::Right:       return {0.0f, -1.0f, 0.0f};
    case EEditorView::Left:        return {0.0f, 1.0f, 0.0f};
    case EEditorView::Perspective: break;
    }
    const float YawRadians = FMath::DegreesToRadians(Pose.Yaw);
    const float PitchRadians = FMath::DegreesToRadians(Pose.Pitch);
    return {FMath::Cos(PitchRadians) * FMath::Cos(YawRadians), FMath::Cos(PitchRadians) * FMath::Sin(YawRadians), -FMath::Sin(PitchRadians)};
}

FVector MEditorViewCamera::GetRight() const
{
    switch (Pose.View)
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
    const float YawRadians = FMath::DegreesToRadians(Pose.Yaw);
    return {-FMath::Sin(YawRadians), FMath::Cos(YawRadians), 0.0f};
}

FVector MEditorViewCamera::GetUp() const
{
    switch (Pose.View)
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
    return IsOrthographic() ? Pose.Target : Pose.Target - GetForward() * Pose.Distance;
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

FCameraView MEditorViewCamera::GetCameraView() const
{
    if (IsOrthographic())
    {
        return FCameraView::Orthographic(Pose.Target, GetForward(), GetRight(), GetUp(), Pose.PixelsPerCentimeter);
    }
    return FCameraView::Perspective(GetEye(), GetForward(), GetRight(), GetUp(), GetFocalPerHeight());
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
        return Start + Ray * ((Pose.Target.Z - Start.Z) / Ray.Z);
    }
    return Start + Ray * Pose.Distance;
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
    Goal.Reset();
    const float Scale = IsOrthographic() ? 1.0f / Pose.PixelsPerCentimeter : Pose.Distance / (GetFocalPerHeight() * FMath::Max(PictureSize.Y, 1.0f));
    Pose.Target = Pose.Target - GetRight() * (Delta.X * Scale) + GetUp() * (Delta.Y * Scale);
}

void MEditorViewCamera::Zoom(float Steps, FVector2 ScreenPoint, FVector2 PictureSize)
{
    Goal.Reset();
    const float Factor = std::pow(1.15f, -Steps);
    if (!IsOrthographic())
    {
        if (Steps < 0.0f)
        {
            Pose.Distance = FMath::Clamp(Pose.Distance * Factor, MinimumDistance, MaximumDistance);
            return;
        }

        // The eye moves toward the target; near it, the target moves on too, so the view goes through it
        const float Advanced = FMath::Max(Pose.Distance * (1.0f - Factor), MinimumDistance * (1.0f - Factor));
        const float Left = Pose.Distance - Advanced;
        if (Left < MinimumDistance)
        {
            Pose.Target = Pose.Target + GetForward() * (MinimumDistance - Left);
        }
        Pose.Distance = FMath::Max(Left, MinimumDistance);
        return;
    }
    const FVector Before = Unproject(ScreenPoint, PictureSize);
    Pose.PixelsPerCentimeter = FMath::Clamp(Pose.PixelsPerCentimeter / Factor, MinimumPixelsPerCentimeter, MaximumPixelsPerCentimeter);
    const FVector After = Unproject(ScreenPoint, PictureSize);
    Pose.Target = Pose.Target + Before - After;
}

void MEditorViewCamera::Orbit(FVector2 Delta, const FVector& Pivot)
{
    Goal.Reset();
    if (IsOrthographic())
    {
        return;
    }

    // The eye seen from the pivot, in the view's own axes, stays the same in the turned axes
    const FVector FromPivot = GetEye() - Pivot;
    const float Along = FVector::DotProduct(FromPivot, GetForward());
    const float Across = FVector::DotProduct(FromPivot, GetRight());
    const float Above = FVector::DotProduct(FromPivot, GetUp());
    Pose.Yaw += Delta.X * OrbitYawPerPixel;
    Pose.Pitch = FMath::Clamp(Pose.Pitch + Delta.Y * OrbitPitchPerPixel, -PitchLimit, PitchLimit);
    const FVector Eye = Pivot + GetForward() * Along + GetRight() * Across + GetUp() * Above;

    // The view now looks at the pivot's depth, so the wheel moves toward it
    Pose.Distance = FMath::Clamp(-Along, MinimumDistance, MaximumDistance);
    Pose.Target = Eye + GetForward() * Pose.Distance;
}

void MEditorViewCamera::Look(FVector2 Delta)
{
    Goal.Reset();
    const FVector Eye = GetEye();
    Pose.Yaw += Delta.X * LookPerPixel;
    Pose.Pitch = FMath::Clamp(Pose.Pitch + Delta.Y * LookPerPixel, -PitchLimit, PitchLimit);
    Pose.Target = Eye + GetForward() * Pose.Distance;
}

void MEditorViewCamera::Fly(const FVector& Offset)
{
    Goal.Reset();
    Pose.Target = Pose.Target + GetForward() * Offset.X + GetRight() * Offset.Y + FVector::Up() * Offset.Z;
}

void MEditorViewCamera::LookFrom(const FVector& Eye, const FVector& Forward)
{
    const FVector Direction = Forward.GetSafeNormal();
    if (Direction.LengthSquared() <= 0.0f)
    {
        return;
    }
    Goal.Reset();
    Pose.View = EEditorView::Perspective;
    Pose.Yaw = FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
    Pose.Pitch = FMath::Clamp(FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(-Direction.Z, -1.0f, 1.0f))), -PitchLimit, PitchLimit);
    Pose.Target = Eye + GetForward() * Pose.Distance;
}

void MEditorViewCamera::Frame(const FVector& Min, const FVector& Max, FVector2 PictureSize, bool bSmooth)
{
    // The sphere around the box fits inside the narrower angle of the view, with a little room
    static constexpr float Room = 1.15f;
    FEditorViewPose End = Pose;
    End.Target = (Min + Max) * 0.5f;
    const float Radius = FMath::Max((Max - Min).Length() * 0.5f, 25.0f);
    if (PictureSize.X >= 1.0f && PictureSize.Y >= 1.0f && IsOrthographic())
    {
        End.PixelsPerCentimeter = FMath::Min(PictureSize.X, PictureSize.Y) / (Radius * 2.0f * Room);
    }
    else if (PictureSize.X >= 1.0f && PictureSize.Y >= 1.0f)
    {
        const float HalfHeight = std::atan(0.5f / GetFocalPerHeight());
        const float HalfWidth = std::atan(0.5f * PictureSize.X / (PictureSize.Y * GetFocalPerHeight()));
        End.Distance = Radius * Room / FMath::Sin(FMath::Min(HalfHeight, HalfWidth));
    }
    if (bSmooth)
    {
        Goal = Clamp(End);
        return;
    }
    MoveTo(End);
}

void MEditorViewCamera::SwitchView(EEditorView NewView, FVector2 PictureSize)
{
    // A pixel at the target covers as much of the world before and after
    Goal.Reset();
    const float Height = PictureSize.Y;
    if (Height >= 1.0f && IsOrthographic() && NewView == EEditorView::Perspective)
    {
        Pose.Distance = FMath::Clamp(GetFocalPerHeight() * Height / Pose.PixelsPerCentimeter, MinimumDistance, MaximumDistance);
    }
    else if (Height >= 1.0f && !IsOrthographic() && NewView != EEditorView::Perspective)
    {
        Pose.PixelsPerCentimeter = FMath::Clamp(GetFocalPerHeight() * Height / Pose.Distance, MinimumPixelsPerCentimeter, MaximumPixelsPerCentimeter);
    }
    Pose.View = NewView;
}

void MEditorViewCamera::MoveTo(const FEditorViewPose& NewPose)
{
    Goal.Reset();
    Pose = Clamp(NewPose);
}

void MEditorViewCamera::SetFieldOfView(float Degrees)
{
    FieldOfView = FMath::Clamp(Degrees, MinimumFieldOfView, MaximumFieldOfView);
}

void MEditorViewCamera::Advance(float Seconds)
{
    if (!Goal.IsSet())
    {
        return;
    }
    const FEditorViewPose& To = Goal.GetValue();
    Pose = Blend(Pose, To, 1.0f - FMath::Exp(-Seconds * SmoothRate));

    // Close enough: the move ends exactly at its goal
    const float Size = IsOrthographic() ? 1000.0f / To.PixelsPerCentimeter : To.Distance;
    const bool bPlaced = (Pose.Target - To.Target).Length() <= Size * SnapPlace;
    const bool bScaled = FMath::Abs(std::log(Pose.Distance / To.Distance)) <= SnapRatio && FMath::Abs(std::log(Pose.PixelsPerCentimeter / To.PixelsPerCentimeter)) <= SnapRatio;
    const bool bTurned = FMath::Abs(std::remainder(To.Yaw - Pose.Yaw, 360.0f)) <= SnapDegrees && FMath::Abs(To.Pitch - Pose.Pitch) <= SnapDegrees;
    if (bPlaced && bScaled && bTurned)
    {
        Pose = To;
        Goal.Reset();
    }
}

FEditorViewPose MEditorViewCamera::Clamp(const FEditorViewPose& Unclamped)
{
    FEditorViewPose Kept = Unclamped;
    Kept.Pitch = FMath::Clamp(Unclamped.Pitch, -PitchLimit, PitchLimit);
    Kept.Distance = FMath::Clamp(Unclamped.Distance, MinimumDistance, MaximumDistance);
    Kept.PixelsPerCentimeter = FMath::Clamp(Unclamped.PixelsPerCentimeter, MinimumPixelsPerCentimeter, MaximumPixelsPerCentimeter);
    return Kept;
}

FEditorViewPose MEditorViewCamera::Blend(const FEditorViewPose& From, const FEditorViewPose& To, float Alpha)
{
    FEditorViewPose Blended = To;
    Blended.Target = From.Target + (To.Target - From.Target) * Alpha;
    Blended.Distance = From.Distance * std::pow(To.Distance / From.Distance, Alpha);
    Blended.PixelsPerCentimeter = From.PixelsPerCentimeter * std::pow(To.PixelsPerCentimeter / From.PixelsPerCentimeter, Alpha);
    Blended.Yaw = From.Yaw + std::remainder(To.Yaw - From.Yaw, 360.0f) * Alpha;
    Blended.Pitch = FMath::Lerp(From.Pitch, To.Pitch, Alpha);
    return Blended;
}

float MEditorViewCamera::GetFocalPerHeight() const
{
    return 0.5f / std::tan(FMath::DegreesToRadians(FieldOfView) * 0.5f);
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
