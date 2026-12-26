#include "EditorFramework/Views/Objects/MEditorViewCamera.h"

// How far a drag of one pixel turns the perspective view, in degrees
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

// The smallest radius Frame fits, in centimeters
static constexpr float SmallestFrame = 25.0f;
static constexpr float SmallestOrthographicFrame = 350.0f;

// How fast a smooth move closes in: the share left after a second is e to the minus this
static constexpr float SmoothRate = 12.0f;

// A smooth move ends when what is left is smaller than these: size share, distance and degrees
static constexpr float SnapPlace = 0.0005f;
static constexpr float SnapRatio = 0.0005f;
static constexpr float SnapDegrees = 0.01f;

FCameraView MEditorViewCamera::GetCameraView() const
{
    if (Pose.IsOrthographic())
    {
        return FCameraView::Orthographic(Pose.Target, Pose.GetForward(), Pose.GetRight(), Pose.GetUp(), Pose.PixelsPerCentimeter);
    }
    return FCameraView::Perspective(Pose.GetEye(), Pose.GetForward(), Pose.GetRight(), Pose.GetUp(), GetFocalPerHeight());
}

FCameraPoint MEditorViewCamera::Project(const FVector& Location, FVector2 PictureSize) const
{
    return GetCameraView().Project(Location, PictureSize);
}

FVector MEditorViewCamera::Unproject(FVector2 Screen, FVector2 PictureSize) const
{
    const FCameraView Camera = GetCameraView();
    const FVector Start = Camera.GetRayStart(Screen, PictureSize);
    if (Pose.IsOrthographic())
    {
        // In the plane view the place is on the plane itself, so what is dropped there lies on it
        return Pose.bPlane ? Start - Pose.GetForward() * FVector::DotProduct(Start, Pose.GetForward()) : Start;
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
    if (Pose.IsOrthographic() || Ray.Z > -1.0e-4f || Start.Z <= 0.0f)
    {
        return Unproject(Screen, PictureSize);
    }
    return Start + Ray * (-Start.Z / Ray.Z);
}

void MEditorViewCamera::Pan(FVector2 Delta, FVector2 PictureSize)
{
    // The world size of a pixel at the target, so the point there stays under the mouse
    Goal.Reset();
    const float Scale = Pose.IsOrthographic() ? 1.0f / Pose.PixelsPerCentimeter
                                              : Pose.Distance / (GetFocalPerHeight() * LMathLibrary::Max(PictureSize.Y, 1.0f));
    Pose.Target = Pose.Target - Pose.GetRight() * (Delta.X * Scale) + Pose.GetUp() * (Delta.Y * Scale);
}

void MEditorViewCamera::Zoom(float Steps, FVector2 ScreenPoint, FVector2 PictureSize)
{
    Goal.Reset();
    const float Factor = LMathLibrary::Pow(1.15f, -Steps);
    if (!Pose.IsOrthographic())
    {
        if (Steps < 0.0f)
        {
            Pose.Distance *= Factor;
            Pose = Clamp(Pose);
            return;
        }

        // The eye moves toward the target; near it, the target moves on too, so the view goes through it
        const float Advanced = LMathLibrary::Max(Pose.Distance * (1.0f - Factor), MinimumDistance * (1.0f - Factor));
        const float Left = Pose.Distance - Advanced;
        if (Left < MinimumDistance)
        {
            Pose.Target = Pose.Target + Pose.GetForward() * (MinimumDistance - Left);
        }
        Pose.Distance = Left;
        Pose = Clamp(Pose);
        return;
    }
    const FVector Before = Unproject(ScreenPoint, PictureSize);
    Pose.PixelsPerCentimeter /= Factor;
    Pose = Clamp(Pose);
    const FVector After = Unproject(ScreenPoint, PictureSize);
    Pose.Target = Pose.Target + Before - After;
}

void MEditorViewCamera::Orbit(FVector2 Delta, const FVector& Pivot)
{
    Goal.Reset();
    if (Pose.IsOrthographic())
    {
        return;
    }

    // The eye seen from the pivot, in the view's own axes, stays the same in the turned axes
    const FVector FromPivot = Pose.GetEye() - Pivot;
    const float Along = FVector::DotProduct(FromPivot, Pose.GetForward());
    const float Across = FVector::DotProduct(FromPivot, Pose.GetRight());
    const float Above = FVector::DotProduct(FromPivot, Pose.GetUp());
    Pose.Yaw += Delta.X * OrbitYawPerPixel;
    Pose.Pitch += Delta.Y * OrbitPitchPerPixel;
    Pose = Clamp(Pose);
    const FVector Eye = Pivot + Pose.GetForward() * Along + Pose.GetRight() * Across + Pose.GetUp() * Above;

    // The view now looks at the pivot's depth, so the wheel moves toward it
    Pose.Distance = -Along;
    Pose = Clamp(Pose);
    Pose.Target = Eye + Pose.GetForward() * Pose.Distance;
}

void MEditorViewCamera::Look(FVector2 Delta)
{
    Goal.Reset();
    const FVector Eye = Pose.GetEye();
    Pose.Yaw += Delta.X * LookPerPixel;
    Pose.Pitch += Delta.Y * LookPerPixel;
    Pose = Clamp(Pose);
    Pose.Target = Eye + Pose.GetForward() * Pose.Distance;
}

void MEditorViewCamera::Fly(const FVector& Offset)
{
    Goal.Reset();
    Pose.Target = Pose.Target + Pose.GetForward() * Offset.X + Pose.GetRight() * Offset.Y + FVector::Up() * Offset.Z;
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
    Pose.Yaw = LMathLibrary::RadiansToDegrees(LMathLibrary::Atan2(Direction.Y, Direction.X));
    Pose.Pitch = LMathLibrary::RadiansToDegrees(LMathLibrary::Asin(LMathLibrary::Clamp(-Direction.Z, -1.0f, 1.0f)));
    Pose = Clamp(Pose);
    Pose.Target = Eye + Pose.GetForward() * Pose.Distance;
}

void MEditorViewCamera::Frame(const FVector& Min, const FVector& Max, FVector2 PictureSize, bool bSmooth)
{
    // The sphere around the box fits inside the narrower angle of the view, with a little room
    static constexpr float Room = 1.15f;
    FEditorViewPose End = Pose;
    End.Target = (Min + Max) * 0.5f;
    const float Radius = LMathLibrary::Max((Max - Min).Length() * 0.5f, Pose.IsOrthographic() ? SmallestOrthographicFrame : SmallestFrame);
    if (PictureSize.X >= 1.0f && PictureSize.Y >= 1.0f && Pose.IsOrthographic())
    {
        End.PixelsPerCentimeter = LMathLibrary::Min(PictureSize.X, PictureSize.Y) / (Radius * 2.0f * Room);
    }
    else if (PictureSize.X >= 1.0f && PictureSize.Y >= 1.0f)
    {
        const float HalfHeight = LMathLibrary::Atan2(0.5f, GetFocalPerHeight());
        const float HalfWidth = LMathLibrary::Atan2(0.5f * PictureSize.X, PictureSize.Y * GetFocalPerHeight());
        End.Distance = Radius * Room / LMathLibrary::Sin(LMathLibrary::Min(HalfHeight, HalfWidth));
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
    if (Height >= 1.0f && Pose.IsOrthographic() && NewView == EEditorView::Perspective)
    {
        Pose.Distance = GetFocalPerHeight() * Height / Pose.PixelsPerCentimeter;
    }
    else if (Height >= 1.0f && !Pose.IsOrthographic() && NewView != EEditorView::Perspective)
    {
        Pose.PixelsPerCentimeter = GetFocalPerHeight() * Height / Pose.Distance;
    }
    Pose.View = NewView;
    Pose.bPlane = false;
    Pose = Clamp(Pose);
}

void MEditorViewCamera::TurnToPerspective(FVector2 PictureSize)
{
    // The yaw from the flat view's level right, the pitch from its forward
    if (Pose.IsOrthographic())
    {
        const FVector Forward = Pose.GetForward();
        const FVector Right = Pose.GetRight();
        Pose.Yaw = LMathLibrary::RadiansToDegrees(LMathLibrary::Atan2(-Right.X, Right.Y));
        Pose.Pitch = LMathLibrary::RadiansToDegrees(LMathLibrary::Asin(LMathLibrary::Clamp(-Forward.Z, -1.0f, 1.0f)));
    }
    SwitchView(EEditorView::Perspective, PictureSize);
}

void MEditorViewCamera::ShowPlane(EEditorView PlaneView, FVector2 PictureSize)
{
    SwitchView(PlaneView, PictureSize);
    Pose.bPlane = PlaneView != EEditorView::Perspective;
}

void MEditorViewCamera::MoveTo(const FEditorViewPose& NewPose)
{
    Goal.Reset();
    Pose = Clamp(NewPose);
}

void MEditorViewCamera::SetFieldOfView(float Degrees)
{
    FieldOfView = LMathLibrary::Clamp(Degrees, MinimumFieldOfView, MaximumFieldOfView);
}

void MEditorViewCamera::Advance(float Seconds)
{
    if (!Goal.IsSet())
    {
        return;
    }
    const FEditorViewPose& To = Goal.GetValue();
    Pose = Blend(Pose, To, 1.0f - LMathLibrary::Exp(-Seconds * SmoothRate));

    // Close enough: the move ends exactly at its goal
    const float Size = Pose.IsOrthographic() ? 1000.0f / To.PixelsPerCentimeter : To.Distance;
    const bool bPlaced = (Pose.Target - To.Target).Length() <= Size * SnapPlace;
    const bool bScaled = LMathLibrary::Abs(LMathLibrary::Log(Pose.Distance / To.Distance)) <= SnapRatio
        && LMathLibrary::Abs(LMathLibrary::Log(Pose.PixelsPerCentimeter / To.PixelsPerCentimeter)) <= SnapRatio;
    const bool bTurned = LMathLibrary::Abs(LMathLibrary::Remainder(To.Yaw - Pose.Yaw, 360.0f)) <= SnapDegrees
        && LMathLibrary::Abs(To.Pitch - Pose.Pitch) <= SnapDegrees;
    if (bPlaced && bScaled && bTurned)
    {
        Pose = To;
        Goal.Reset();
    }
}

FEditorViewPose MEditorViewCamera::Clamp(const FEditorViewPose& Unclamped)
{
    FEditorViewPose Kept = Unclamped;
    Kept.Pitch = LMathLibrary::Clamp(Unclamped.Pitch, -PitchLimit, PitchLimit);
    Kept.Distance = LMathLibrary::Clamp(Unclamped.Distance, MinimumDistance, MaximumDistance);
    Kept.PixelsPerCentimeter = LMathLibrary::Clamp(Unclamped.PixelsPerCentimeter, MinimumPixelsPerCentimeter, MaximumPixelsPerCentimeter);
    Kept.bPlane = Unclamped.bPlane && Unclamped.IsOrthographic();
    return Kept;
}

FEditorViewPose MEditorViewCamera::Blend(const FEditorViewPose& From, const FEditorViewPose& To, float Alpha)
{
    FEditorViewPose Blended = To;
    Blended.Target = From.Target + (To.Target - From.Target) * Alpha;
    Blended.Distance = From.Distance * LMathLibrary::Pow(To.Distance / From.Distance, Alpha);
    Blended.PixelsPerCentimeter = From.PixelsPerCentimeter * LMathLibrary::Pow(To.PixelsPerCentimeter / From.PixelsPerCentimeter, Alpha);
    Blended.Yaw = From.Yaw + LMathLibrary::Remainder(To.Yaw - From.Yaw, 360.0f) * Alpha;
    Blended.Pitch = LMathLibrary::Lerp(From.Pitch, To.Pitch, Alpha);
    return Blended;
}

float MEditorViewCamera::GetFocalPerHeight() const
{
    return 0.5f / LMathLibrary::Tan(LMathLibrary::DegreesToRadians(FieldOfView) * 0.5f);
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
