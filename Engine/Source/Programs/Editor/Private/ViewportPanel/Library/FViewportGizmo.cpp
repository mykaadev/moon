#include "ViewportPanel/Library/FViewportGizmo.h"

#include <cfloat>

// The axes' colors: X red, Y green, Z blue; and the color of the handle under the mouse or being dragged
static constexpr FColor GizmoAxisColors[] = {FColor(238, 107, 107, 255), FColor(125, 203, 122, 255), FColor(110, 155, 245, 255)};
static constexpr FColor GizmoHotColor = FColor(242, 204, 143, 255);

// The sizes of the handles, in UI pixels: the arrow's head, the boxes at the ends of the scale
// handles and in the middle, and the shortest handle that still shows
static constexpr float ArrowLength = 14.0f;
static constexpr float ArrowHalfWidth = 6.0f;
static constexpr float BoxHalf = 5.0f;
static constexpr float CenterHalf = 6.0f;
static constexpr float ShortestHandle = 8.0f;

// Where the squares between two axes start and end, and the rings' radius, as parts of a handle's length
static constexpr float PlaneStart = 0.2f;
static constexpr float PlaneEnd = 0.45f;
static constexpr float RingScale = 0.85f;

// A ring whose axis is this close to across the line of sight shows as almost a line, and hides
static constexpr float EdgeOnRing = 0.12f;

// The points that make a ring
static constexpr int32 RingSegments = 64;

FColor FViewportGizmo::GetAxisColor(int32 Index)
{
    return GizmoAxisColors[FMath::Clamp(Index, 0, 2)];
}

float FViewportGizmo::GetWorldPerPixel(const FCameraView& Camera, FVector2 PictureSize, const FVector& Point)
{
    if (Camera.bOrthographic)
    {
        return 1.0f / FMath::Max(Camera.PixelsPerCentimeter, 1.0e-6f);
    }
    const float Depth = FMath::Max(FVector::DotProduct(Point - Camera.Location, Camera.Forward), 1.0f);
    return Depth / (Camera.FocalPerHeight * FMath::Max(PictureSize.Y, 1.0f));
}

FGizmoFrame FViewportGizmo::MakeFrame(const FCameraView& Camera, FVector2 PictureSize, const FTransform& World,
    EGizmoSpace Space, EViewportTool Tool, float HandlePixels)
{
    FGizmoFrame Frame;
    Frame.Origin = World.Location;
    Frame.Length = HandlePixels * GetWorldPerPixel(Camera, PictureSize, World.Location);
    if (Space == EGizmoSpace::Local || Tool == EViewportTool::Scale)
    {
        Frame.Axes[0] = World.Rotation.RotateVector(FVector::Forward()).GetSafeNormal();
        Frame.Axes[1] = World.Rotation.RotateVector(FVector::Right()).GetSafeNormal();
        Frame.Axes[2] = World.Rotation.RotateVector(FVector::Up()).GetSafeNormal();
    }
    return Frame;
}

bool FViewportGizmo::ToCanvas(const FCameraView& Camera, FVector2 PictureSize, float Density, const FVector& Point, FVector2& OutPoint)
{
    const FCameraPoint Projected = Camera.Project(Point, PictureSize);
    OutPoint = Projected.Screen / Density;
    return Projected.Depth > 1.0f;
}

TArray<FGizmoShape> FViewportGizmo::BuildShapes(const FGizmoFrame& Frame, EViewportTool Tool, const FCameraView& Camera,
    FVector2 PictureSize, float Density, EGizmoPart Hot)
{
    TArray<FGizmoShape> Shapes;
    FVector2 Center;
    if (Tool == EViewportTool::Select || !ToCanvas(Camera, PictureSize, Density, Frame.Origin, Center))
    {
        return Shapes;
    }

    // Rings around each axis, the half that faces the eye
    if (Tool == EViewportTool::Rotate)
    {
        for (int32 Index = 0; Index < 3; ++Index)
        {
            const EGizmoPart Part = static_cast<EGizmoPart>(static_cast<int32>(EGizmoPart::RingX) + Index);
            AddRing(Shapes, Frame, Index, Camera, PictureSize, Density,
                Hot == Part ? GizmoHotColor : GetAxisColor(Index), Hot == Part ? 3.5f : 2.5f);
        }
        return Shapes;
    }

    // Squares between two axes, which move or scale across that plane, under an arrow or a box along each axis
    for (int32 Index = 0; Index < 3; ++Index)
    {
        AddPlaneSquare(Shapes, Frame, Index, Camera, PictureSize, Density, Hot);
    }
    for (int32 Index = 0; Index < 3; ++Index)
    {
        AddAxisHandle(Shapes, Frame, Index, Tool, Center, Camera, PictureSize, Density, Hot);
    }

    // The middle: moves along the view's plane, or scales evenly
    const float Half = Tool == EViewportTool::Scale ? CenterHalf : CenterHalf - 1.5f;
    const FColor CenterColor = Hot == EGizmoPart::Center
        ? GizmoHotColor
        : FColor(228, 231, 236, Tool == EViewportTool::Scale ? static_cast<uint8>(255) : static_cast<uint8>(200));
    AddArea(Shapes, EGizmoPart::Center, MakeSquare(Center, Half), CenterColor);
    return Shapes;
}

void FViewportGizmo::AddArea(TArray<FGizmoShape>& Shapes, EGizmoPart Part, TArray<FVector2> Corners, FColor Color)
{
    FGizmoShape Area;
    Area.Part = Part;
    Area.Points = MoveTemp(Corners);
    Area.Color = Color;
    Area.Width = 0.0f;
    Area.bFilled = true;
    Area.bClosed = true;
    Shapes.Add(MoveTemp(Area));
}

void FViewportGizmo::AddPlaneSquare(TArray<FGizmoShape>& Shapes, const FGizmoFrame& Frame, int32 Index,
    const FCameraView& Camera, FVector2 PictureSize, float Density, EGizmoPart Hot)
{
    // Across the two axes other than Index; one seen edge-on hides
    const FVector First = Frame.Axes[(Index + 1) % 3] * Frame.Length;
    const FVector Second = Frame.Axes[(Index + 2) % 3] * Frame.Length;
    const FVector Corners3D[] = {Frame.Origin + First * PlaneStart + Second * PlaneStart,
        Frame.Origin + First * PlaneEnd + Second * PlaneStart, Frame.Origin + First * PlaneEnd + Second * PlaneEnd,
        Frame.Origin + First * PlaneStart + Second * PlaneEnd};
    TArray<FVector2> Corners;
    for (const FVector& Corner : Corners3D)
    {
        FVector2 Point;
        if (ToCanvas(Camera, PictureSize, Density, Corner, Point))
        {
            Corners.Add(Point);
        }
    }
    if (Corners.Num() != 4)
    {
        return;
    }
    float Area = 0.0f;
    for (int32 Corner = 0; Corner < 4; ++Corner)
    {
        const FVector2 From = Corners[Corner];
        const FVector2 To = Corners[(Corner + 1) % 4];
        Area += From.X * To.Y - To.X * From.Y;
    }
    if (FMath::Abs(Area) * 0.5f < 30.0f)
    {
        return;
    }
    const EGizmoPart Part = static_cast<EGizmoPart>(static_cast<int32>(EGizmoPart::PlaneYZ) + Index);
    const FColor Color = Hot == Part ? GizmoHotColor : GetAxisColor(Index);
    AddArea(Shapes, Part, Corners, Color.WithAlpha(Hot == Part ? 150 : 60));
    FGizmoShape Edge;
    Edge.Part = Part;
    Edge.Points = MoveTemp(Corners);
    Edge.Color = Color.WithAlpha(220);
    Edge.Width = 1.0f;
    Edge.bClosed = true;
    Shapes.Add(MoveTemp(Edge));
}

void FViewportGizmo::AddAxisHandle(TArray<FGizmoShape>& Shapes, const FGizmoFrame& Frame, int32 Index,
    EViewportTool Tool, FVector2 Center, const FCameraView& Camera, FVector2 PictureSize, float Density, EGizmoPart Hot)
{
    // A line ending in an arrow to move or a box to scale; one that points at the eye hides
    FVector2 End;
    if (!ToCanvas(Camera, PictureSize, Density, Frame.Origin + Frame.Axes[Index] * Frame.Length, End))
    {
        return;
    }
    const FVector2 Along = End - Center;
    const float Length = Along.Length();
    if (Length < ShortestHandle)
    {
        return;
    }
    const EGizmoPart Part = static_cast<EGizmoPart>(static_cast<int32>(EGizmoPart::AxisX) + Index);
    const FColor Color = Hot == Part ? GizmoHotColor : GetAxisColor(Index);
    const FVector2 Direction = Along / Length;
    const FVector2 Side = FVector2(-Direction.Y, Direction.X);
    FGizmoShape Line;
    Line.Part = Part;
    Line.Points = {Center, End};
    Line.Color = Color;
    Line.Width = Hot == Part ? 3.5f : 2.5f;
    Shapes.Add(MoveTemp(Line));
    TArray<FVector2> Tip = Tool == EViewportTool::Move
        ? TArray<FVector2>{End + Side * ArrowHalfWidth, End + Direction * ArrowLength, End - Side * ArrowHalfWidth}
        : MakeSquare(End, BoxHalf);
    AddArea(Shapes, Part, MoveTemp(Tip), Color);
}

TArray<FVector2> FViewportGizmo::MakeSquare(FVector2 Center, float Half)
{
    return {Center + FVector2(-Half, -Half), Center + FVector2(Half, -Half), Center + FVector2(Half, Half), Center + FVector2(-Half, Half)};
}

void FViewportGizmo::AddRing(TArray<FGizmoShape>& Shapes, const FGizmoFrame& Frame, int32 Index,
    const FCameraView& Camera, FVector2 PictureSize, float Density, FColor Color, float Width)
{
    const FVector Axis = Frame.Axes[Index];
    const FVector ToEye = Camera.bOrthographic ? -Camera.Forward : (Camera.Location - Frame.Origin).GetSafeNormal();
    if (FMath::Abs(FVector::DotProduct(Axis, ToEye)) < EdgeOnRing)
    {
        return;
    }
    const EGizmoPart Part = static_cast<EGizmoPart>(static_cast<int32>(EGizmoPart::RingX) + Index);
    const FVector First = Frame.Axes[(Index + 1) % 3];
    const FVector Second = Frame.Axes[(Index + 2) % 3];
    const float Radius = Frame.Length * RingScale;
    FGizmoShape Run;
    Run.Part = Part;
    Run.Color = Color;
    Run.Width = Width;
    for (int32 Step = 0; Step <= RingSegments; ++Step)
    {
        const float Angle = 2.0f * FMath::Pi * static_cast<float>(Step) / static_cast<float>(RingSegments);
        const FVector Offset = (First * FMath::Cos(Angle) + Second * FMath::Sin(Angle)) * Radius;
        FVector2 Point;
        if (FVector::DotProduct(Offset, ToEye) >= -0.02f * Radius && ToCanvas(Camera, PictureSize, Density, Frame.Origin + Offset, Point))
        {
            Run.Points.Add(Point);
            continue;
        }
        if (Run.Points.Num() >= 2)
        {
            Shapes.Add(Run);
        }
        Run.Points.SetNum(0);
    }
    if (Run.Points.Num() >= 2)
    {
        Shapes.Add(Run);
    }
}

float FViewportGizmo::GetSegmentDistance(FVector2 Point, FVector2 From, FVector2 To)
{
    const FVector2 Along = To - From;
    const float LengthSquared = FVector2::DotProduct(Along, Along);
    const float T = LengthSquared > 1.0e-6f ? FMath::Clamp(FVector2::DotProduct(Point - From, Along) / LengthSquared, 0.0f, 1.0f) : 0.0f;
    return (From + Along * T - Point).Length();
}

bool FViewportGizmo::IsInside(TArrayView<const FVector2> Corners, FVector2 Point)
{
    // Inside when the point is on the same side of every edge
    float Sign = 0.0f;
    for (int32 Index = 0; Index < Corners.Num(); ++Index)
    {
        const FVector2 Edge = Corners[(Index + 1) % Corners.Num()] - Corners[Index];
        const FVector2 ToPoint = Point - Corners[Index];
        const float Cross = Edge.X * ToPoint.Y - Edge.Y * ToPoint.X;
        if (FMath::Abs(Cross) < 1.0e-4f)
        {
            continue;
        }
        if (Sign != 0.0f && (Cross > 0.0f) != (Sign > 0.0f))
        {
            return false;
        }
        Sign = Cross;
    }
    return Corners.Num() >= 3;
}

EGizmoPart FViewportGizmo::HitTest(TArrayView<const FGizmoShape> Shapes, FVector2 Point, float Reach)
{
    EGizmoPart Best = EGizmoPart::None;
    float BestScore = FLT_MAX;
    for (const FGizmoShape& Shape : Shapes)
    {
        if (Shape.Part == EGizmoPart::None || Shape.Points.IsEmpty())
        {
            continue;
        }
        float Distance = Shape.bFilled && IsInside(Shape.Points, Point) ? 0.0f : FLT_MAX;
        const int32 Count = Shape.Points.Num();
        const int32 Segments = Shape.bClosed ? Count : Count - 1;
        for (int32 Index = 0; Index < Segments && Distance > 0.0f; ++Index)
        {
            Distance = FMath::Min(Distance, GetSegmentDistance(Point, Shape.Points[Index], Shape.Points[(Index + 1) % Count]));
        }
        if (Distance > Reach)
        {
            continue;
        }

        // The middle wins over what passes near it; of the others the nearest, and of equals the one drawn last
        const float Score = Distance - (Shape.Part == EGizmoPart::Center ? Reach * 2.0f : 0.0f);
        if (Score <= BestScore)
        {
            Best = Shape.Part;
            BestScore = Score;
        }
    }
    return Best;
}

FViewRay FViewportGizmo::GetRay(const FCameraView& Camera, FVector2 PictureSize, FVector2 Pixel)
{
    FViewRay Ray = FViewRay(Camera.GetRayStart(Pixel, PictureSize), Camera.GetRayDirection(Pixel, PictureSize));
    if (Camera.bOrthographic)
    {
        Ray.Start = Ray.Start - Ray.Direction * FCameraView::OrthographicDepth;
    }
    return Ray;
}

float FViewportGizmo::GetAxisDistance(
    const FCameraView& Camera, FVector2 PictureSize, const FVector& Origin, const FVector& Axis, FVector2 Pixel)
{
    // The points of the axis line and of the line of sight nearest each other: with the sight
    // Start + D s and the axis Origin + A t, both directions of length 1, the gap is shortest where
    // t = e + b s and s = (b e - d) / (1 - b b), for b = D.A, d = D.W, e = A.W, W = Start - Origin
    const FViewRay Ray = GetRay(Camera, PictureSize, Pixel);
    const FVector Offset = Ray.Start - Origin;
    const float B = FVector::DotProduct(Ray.Direction, Axis);
    const float D = FVector::DotProduct(Ray.Direction, Offset);
    const float E = FVector::DotProduct(Axis, Offset);
    const float Denominator = 1.0f - B * B;
    if (Denominator < 1.0e-6f)
    {
        return E;
    }
    const float S = (B * E - D) / Denominator;
    return E + B * S;
}

TOptional<FVector> FViewportGizmo::GetPlanePoint(
    const FCameraView& Camera, FVector2 PictureSize, const FVector& Origin, const FVector& Normal, FVector2 Pixel)
{
    const FViewRay Ray = GetRay(Camera, PictureSize, Pixel);
    const float Facing = FVector::DotProduct(Ray.Direction, Normal);
    if (FMath::Abs(Facing) < 1.0e-6f)
    {
        return {};
    }
    const float Distance = FVector::DotProduct(Origin - Ray.Start, Normal) / Facing;
    if (Distance < 0.0f)
    {
        return {};
    }
    return Ray.Start + Ray.Direction * Distance;
}

float FViewportGizmo::GetRingAngle(const FCameraView& Camera, FVector2 PictureSize, const FVector& Origin,
    const FVector& Axis, FVector2 From, FVector2 To)
{
    // Where the drag meets the ring's plane, while the plane faces the eye enough to tell
    const FVector ToEye = Camera.bOrthographic ? -Camera.Forward : (Camera.Location - Origin).GetSafeNormal();
    if (FMath::Abs(FVector::DotProduct(Axis, ToEye)) >= 0.2f)
    {
        const TOptional<FVector> Start = GetPlanePoint(Camera, PictureSize, Origin, Axis, From);
        const TOptional<FVector> End = GetPlanePoint(Camera, PictureSize, Origin, Axis, To);
        if (Start.IsSet() && End.IsSet())
        {
            const FVector A = Start.GetValue() - Origin;
            const FVector B = End.GetValue() - Origin;
            if (A.LengthSquared() > 1.0e-6f && B.LengthSquared() > 1.0e-6f)
            {
                return FMath::Atan2(FVector::DotProduct(FVector::CrossProduct(A, B), Axis), FVector::DotProduct(A, B));
            }
        }
    }

    // Seen almost edge-on: the turn of the drag on the screen around the middle, counterclockwise
    // positive, against the axis when it points at the eye
    const FVector2 Center = Camera.Project(Origin, PictureSize).Screen;
    const FVector2 A = From - Center;
    const FVector2 B = To - Center;
    float Angle = FMath::Atan2(-B.Y, B.X) - FMath::Atan2(-A.Y, A.X);
    Angle = Angle > FMath::Pi ? Angle - 2.0f * FMath::Pi : (Angle < -FMath::Pi ? Angle + 2.0f * FMath::Pi : Angle);
    return FVector::DotProduct(Axis, ToEye) > 0.0f ? -Angle : Angle;
}

float FViewportGizmo::Snap(float Value, float Step)
{
    return Step > 0.0f ? FMath::Round(Value / Step) * Step : Value;
}

float FViewportGizmo::Unwrap(float PreviousDegrees, float RawDegrees)
{
    return RawDegrees + 360.0f * FMath::Round((PreviousDegrees - RawDegrees) / 360.0f);
}

int32 FViewportGizmo::GetAxisIndex(EGizmoPart Part)
{
    if (IsAxis(Part))
    {
        return static_cast<int32>(Part) - static_cast<int32>(EGizmoPart::AxisX);
    }
    if (IsPlane(Part))
    {
        return static_cast<int32>(Part) - static_cast<int32>(EGizmoPart::PlaneYZ);
    }
    if (IsRing(Part))
    {
        return static_cast<int32>(Part) - static_cast<int32>(EGizmoPart::RingX);
    }
    return -1;
}
