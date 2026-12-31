#include "World/Debug/Libraries/LDebugLinesLibrary.h"

/** How wide the edges of triangles are, in pixels: thin, as a mesh has many close together */
static constexpr float TriangleThickness = 1.5f;

void LDebugLinesLibrary::AddLine(TArray<FDebugShape>& Out, FColor Color, const FVector& From, const FVector& To, float Thickness)
{
    FDebugShape Line;
    Line.Type = EDebugShape::Line3D;
    Line.From = From;
    Line.To = To;
    Line.Thickness = Thickness;
    Line.Color = Color;
    Out.Add(MoveTemp(Line));
}

void LDebugLinesLibrary::AddArrow(
    TArray<FDebugShape>& Out, FColor Color, const FVector& From, const FVector& To, float Thickness, const FDebugArrowHead& Head)
{
    if (From != To)
    {
        AddLine(Out, Color, From, To, Thickness);
        Out.Last().Type = EDebugShape::Arrow3D;
        Out.Last().Head = Head;
    }
}

void LDebugLinesLibrary::AddPoint(TArray<FDebugShape>& Out, FColor Color, const FVector& At, float Size)
{
    FDebugShape Point;
    Point.Type = EDebugShape::Point3D;
    Point.From = At;
    Point.Thickness = Size;
    Point.Color = Color;
    Out.Add(MoveTemp(Point));
}

void LDebugLinesLibrary::AddLoop(TArray<FDebugShape>& Out, FColor Color, TArrayView<const FVector> Points, float Thickness)
{
    for (int32 Index = 0; Index < Points.Num(); ++Index)
    {
        AddLine(Out, Color, Points[Index], Points[(Index + 1) % Points.Num()], Thickness);
    }
}

void LDebugLinesLibrary::AddTriangle(
    TArray<FDebugShape>& Out, FColor Color, const FVector& A, const FVector& B, const FVector& C)
{
    AddLine(Out, Color, A, B, TriangleThickness);
    AddLine(Out, Color, B, C, TriangleThickness);
    AddLine(Out, Color, C, A, TriangleThickness);
}

void LDebugLinesLibrary::AddCircle(TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FVector& A, const FVector& B,
    float Radius, float Thickness, int32 Segments)
{
    AddArc(Out, Color, Center, A, B, Radius, Thickness, Segments, Segments);
}

void LDebugLinesLibrary::AddArc(TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FVector& A, const FVector& B,
    float Radius, float Thickness, int32 Pieces, int32 Segments)
{
    FVector Last = Center + A * Radius;
    for (int32 Segment = 1; Segment <= Pieces; ++Segment)
    {
        const float Angle = 2.0f * LMathLibrary::Pi * static_cast<float>(Segment) / static_cast<float>(Segments);
        const FVector Next = Center + (A * LMathLibrary::Cos(Angle) + B * LMathLibrary::Sin(Angle)) * Radius;
        AddLine(Out, Color, Last, Next, Thickness);
        Last = Next;
    }
}

void LDebugLinesLibrary::AddBox(
    TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FVector& Size, const FQuat& Rotation, float Thickness)
{
    // Corner I is high on X for bit 0, Y for bit 1, Z for bit 2
    TStaticArray<FVector, 8> Corners;
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        Corners[Corner] = Center + Rotation.RotateVector((Size * 0.5f).GetBoxCorner(Corner));
    }
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        for (const int32 Bit : {1, 2, 4})
        {
            if ((Corner & Bit) == 0)
            {
                AddLine(Out, Color, Corners[Corner], Corners[Corner | Bit], Thickness);
            }
        }
    }
}

void LDebugLinesLibrary::AddSphere(TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FQuat& Rotation, float Radius,
    float Thickness, int32 Segments)
{
    const FVector Forward = Rotation.RotateVector(FVector::Forward());
    const FVector Right = Rotation.RotateVector(FVector::Right());
    const FVector Up = Rotation.RotateVector(FVector::Up());
    AddCircle(Out, Color, Center, Forward, Right, Radius, Thickness, Segments);
    AddCircle(Out, Color, Center, Forward, Up, Radius, Thickness, Segments);
    AddCircle(Out, Color, Center, Right, Up, Radius, Thickness, Segments);
}

void LDebugLinesLibrary::AddCapsule(TArray<FDebugShape>& Out, FColor Color, const FVector& Start, const FVector& End,
    const FQuat& Rotation, float Radius, float Thickness, int32 Segments)
{
    if (Start == End)
    {
        AddSphere(Out, Color, Start, Rotation, Radius, Thickness, Segments);
        return;
    }

    // Square to the capsule's axis
    const FVector Along = (End - Start).GetSafeNormal();
    const FVector Up = Rotation.RotateVector(FVector::Up());
    const FVector Forward = Rotation.RotateVector(FVector::Forward());
    const FVector Side = LMathLibrary::Abs(FVector::DotProduct(Along, Up)) < 0.9f
        ? FVector::CrossProduct(Along, Up).GetSafeNormal()
        : FVector::CrossProduct(Along, Forward).GetSafeNormal();
    const FVector Other = FVector::CrossProduct(Along, Side);

    // An even number of pieces, so the half circles end at the sides
    const int32 Half = LMathLibrary::Max(Segments / 2, 1);

    // A ring and two half circles at each end, and four lines along the sides
    for (const FVector& Across : {Side, Other})
    {
        AddArc(Out, Color, Start, Across, -Along, Radius, Thickness, Half, 2 * Half);
        AddArc(Out, Color, End, Across, Along, Radius, Thickness, Half, 2 * Half);
    }
    AddCircle(Out, Color, Start, Side, Other, Radius, Thickness, 2 * Half);
    AddCircle(Out, Color, End, Side, Other, Radius, Thickness, 2 * Half);
    for (const FVector Offset : {Side, -Side, Other, -Other})
    {
        AddLine(Out, Color, Start + Offset * Radius, End + Offset * Radius, Thickness);
    }
}
