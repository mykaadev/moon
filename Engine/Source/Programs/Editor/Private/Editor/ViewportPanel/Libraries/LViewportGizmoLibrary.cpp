#include "Editor/ViewportPanel/Libraries/LViewportGizmoLibrary.h"

#include <cfloat>

// The axes' colors: X red, Y green, Z blue; and the color of the handle in use
static constexpr FColor GizmoAxisColors[] = {FColor(238, 107, 107, 255), FColor(125, 203, 122, 255), FColor(110, 155, 245, 255)};
static constexpr FColor GizmoHotColor = FColor(242, 204, 143, 255);

// The handle sizes in UI pixels: arrow head, scale boxes, and the shortest handle
static constexpr float ArrowLength = 14.0f;
static constexpr float ArrowHalfWidth = 6.0f;
static constexpr float BoxHalf = 5.0f;
static constexpr float CenterHalf = 6.0f;
static constexpr float ShortestHandle = 8.0f;

// Where the squares between two axes start and end, and the rings' radius
static constexpr float PlaneStart = 0.2f;
static constexpr float PlaneEnd = 0.45f;
static constexpr float RingScale = 0.85f;

// A ring whose axis is this close to across the line of sight shows as almost a line, and hides
static constexpr float EdgeOnRing = 0.12f;

// The points that make a ring
static constexpr int32 RingSegments = 64;

FColor LViewportGizmoLibrary::GetAxisColor(int32 Index)
{
    return GizmoAxisColors[LMathLibrary::Clamp(Index, 0, 2)];
}

float LViewportGizmoLibrary::GetWorldPerPixel(const FCameraView& Camera, FVector2 PictureSize, const FVector& Point)
{
    if (Camera.bOrthographic)
    {
        return 1.0f / LMathLibrary::Max(Camera.PixelsPerCentimeter, 1.0e-6f);
    }
    const float Depth = LMathLibrary::Max(FVector::DotProduct(Point - Camera.Location, Camera.Forward), 1.0f);
    return Depth / (Camera.FocalPerHeight * LMathLibrary::Max(PictureSize.Y, 1.0f));
}

FGizmoFrame LViewportGizmoLibrary::MakeFrame(const FCameraView& Camera, FVector2 PictureSize, const FTransform& World,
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

bool LViewportGizmoLibrary::ToCanvas(const FCameraView& Camera, FVector2 PictureSize, float Density, const FVector& Point, FVector2& OutPoint)
{
    const FCameraPoint Projected = Camera.Project(Point, PictureSize);
    OutPoint = Projected.Screen / Density;
    return Projected.Depth > 1.0f;
}

TArray<FGizmoShape> LViewportGizmoLibrary::BuildShapes(const FGizmoFrame& Frame, EViewportTool Tool, const FCameraView& Camera,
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

    // Squares between two axes, which move or scale across that plane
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

void LViewportGizmoLibrary::AddArea(TArray<FGizmoShape>& Shapes, EGizmoPart Part, TArray<FVector2> Corners, FColor Color)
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

void LViewportGizmoLibrary::AddPlaneSquare(TArray<FGizmoShape>& Shapes, const FGizmoFrame& Frame, int32 Index,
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
    if (LMathLibrary::Abs(Area) * 0.5f < 30.0f)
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

void LViewportGizmoLibrary::AddAxisHandle(TArray<FGizmoShape>& Shapes, const FGizmoFrame& Frame, int32 Index,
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

TArray<FVector2> LViewportGizmoLibrary::MakeSquare(FVector2 Center, float Half)
{
    return {Center + FVector2(-Half, -Half), Center + FVector2(Half, -Half), Center + FVector2(Half, Half), Center + FVector2(-Half, Half)};
}

void LViewportGizmoLibrary::AddRing(TArray<FGizmoShape>& Shapes, const FGizmoFrame& Frame, int32 Index,
    const FCameraView& Camera, FVector2 PictureSize, float Density, FColor Color, float Width)
{
    const FVector Axis = Frame.Axes[Index];
    const FVector ToEye = Camera.bOrthographic ? -Camera.Forward : (Camera.Location - Frame.Origin).GetSafeNormal();
    if (LMathLibrary::Abs(FVector::DotProduct(Axis, ToEye)) < EdgeOnRing)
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
        const float Angle = 2.0f * LMathLibrary::Pi * static_cast<float>(Step) / static_cast<float>(RingSegments);
        const FVector Offset = (First * LMathLibrary::Cos(Angle) + Second * LMathLibrary::Sin(Angle)) * Radius;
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

float LViewportGizmoLibrary::GetSegmentDistance(FVector2 Point, FVector2 From, FVector2 To)
{
    const FVector2 Along = To - From;
    const float LengthSquared = FVector2::DotProduct(Along, Along);
    const float T = LengthSquared > 1.0e-6f ? LMathLibrary::Clamp(FVector2::DotProduct(Point - From, Along) / LengthSquared, 0.0f, 1.0f) : 0.0f;
    return (From + Along * T - Point).Length();
}

bool LViewportGizmoLibrary::IsInside(TArrayView<const FVector2> Corners, FVector2 Point)
{
    // Inside when the point is on the same side of every edge
    float Sign = 0.0f;
    for (int32 Index = 0; Index < Corners.Num(); ++Index)
    {
        const FVector2 Edge = Corners[(Index + 1) % Corners.Num()] - Corners[Index];
        const FVector2 ToPoint = Point - Corners[Index];
        const float Cross = Edge.X * ToPoint.Y - Edge.Y * ToPoint.X;
        if (LMathLibrary::Abs(Cross) < 1.0e-4f)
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

EGizmoPart LViewportGizmoLibrary::HitTest(TArrayView<const FGizmoShape> Shapes, FVector2 Point, float Reach)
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
            Distance = LMathLibrary::Min(Distance, GetSegmentDistance(Point, Shape.Points[Index], Shape.Points[(Index + 1) % Count]));
        }
        if (Distance > Reach)
        {
            continue;
        }

        // The middle wins over what passes near it; of the others the nearest
        const float Score = Distance - (Shape.Part == EGizmoPart::Center ? Reach * 2.0f : 0.0f);
        if (Score <= BestScore)
        {
            Best = Shape.Part;
            BestScore = Score;
        }
    }
    return Best;
}

FViewRay LViewportGizmoLibrary::GetRay(const FCameraView& Camera, FVector2 PictureSize, FVector2 Pixel)
{
    FViewRay Ray = FViewRay(Camera.GetRayStart(Pixel, PictureSize), Camera.GetRayDirection(Pixel, PictureSize));
    if (Camera.bOrthographic)
    {
        Ray.Start = Ray.Start - Ray.Direction * FCameraView::OrthographicDepth;
    }
    return Ray;
}

float LViewportGizmoLibrary::GetAxisDistance(
    const FCameraView& Camera, FVector2 PictureSize, const FVector& Origin, const FVector& Axis, FVector2 Pixel)
{
    // The points of the axis line and the sight line nearest each other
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

TOptional<FVector> LViewportGizmoLibrary::GetPlanePoint(
    const FCameraView& Camera, FVector2 PictureSize, const FVector& Origin, const FVector& Normal, FVector2 Pixel)
{
    const FViewRay Ray = GetRay(Camera, PictureSize, Pixel);
    const float Facing = FVector::DotProduct(Ray.Direction, Normal);
    if (LMathLibrary::Abs(Facing) < 1.0e-6f)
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

float LViewportGizmoLibrary::GetRingAngle(const FCameraView& Camera, FVector2 PictureSize, const FVector& Origin,
    const FVector& Axis, FVector2 From, FVector2 To)
{
    // Where the drag meets the ring's plane, while the plane faces the eye enough to tell
    const FVector ToEye = Camera.bOrthographic ? -Camera.Forward : (Camera.Location - Origin).GetSafeNormal();
    if (LMathLibrary::Abs(FVector::DotProduct(Axis, ToEye)) >= 0.2f)
    {
        const TOptional<FVector> Start = GetPlanePoint(Camera, PictureSize, Origin, Axis, From);
        const TOptional<FVector> End = GetPlanePoint(Camera, PictureSize, Origin, Axis, To);
        if (Start.IsSet() && End.IsSet())
        {
            const FVector A = Start.GetValue() - Origin;
            const FVector B = End.GetValue() - Origin;
            if (A.LengthSquared() > 1.0e-6f && B.LengthSquared() > 1.0e-6f)
            {
                return LMathLibrary::Atan2(FVector::DotProduct(FVector::CrossProduct(A, B), Axis), FVector::DotProduct(A, B));
            }
        }
    }

    // Seen almost edge-on: the drag's turn on screen around the middle, counterclockwise positive
    const FVector2 Center = Camera.Project(Origin, PictureSize).Screen;
    const FVector2 A = From - Center;
    const FVector2 B = To - Center;
    float Angle = LMathLibrary::Atan2(-B.Y, B.X) - LMathLibrary::Atan2(-A.Y, A.X);
    Angle = Angle > LMathLibrary::Pi ? Angle - 2.0f * LMathLibrary::Pi : (Angle < -LMathLibrary::Pi ? Angle + 2.0f * LMathLibrary::Pi : Angle);
    return FVector::DotProduct(Axis, ToEye) > 0.0f ? -Angle : Angle;
}

float LViewportGizmoLibrary::Snap(float Value, float Step)
{
    return Step > 0.0f ? LMathLibrary::Round(Value / Step) * Step : Value;
}

float LViewportGizmoLibrary::Unwrap(float PreviousDegrees, float RawDegrees)
{
    return RawDegrees + 360.0f * LMathLibrary::Round((PreviousDegrees - RawDegrees) / 360.0f);
}

int32 LViewportGizmoLibrary::GetAxisIndex(EGizmoPart Part)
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
