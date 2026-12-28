#include "World/Debug/Libraries/LDebugLinesLibrary.h"

/** The straight pieces a circle is drawn with */
static constexpr int32 CircleSegments = 24;

/** How long the head of an arrow is, and how far it goes to each side, as shares of the arrow */
static constexpr float HeadLength = 0.3f;
static constexpr float HeadSide = 0.12f;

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

void LDebugLinesLibrary::AddArrow(TArray<FDebugShape>& Out, FColor Color, const FVector& From, const FVector& To, float Thickness)
{
    const FVector Way = To - From;
    const float Length = Way.Length();
    if (Length < LMathLibrary::SmallNumber)
    {
        return;
    }

    // Four strokes back from the tip, so the head shows from every side
    const FVector Along = Way / Length;
    const FVector Side = FVector::CrossProduct(Along, LMathLibrary::Abs(Along.Z) < 0.9f ? FVector::Up() : FVector::Forward()).GetSafeNormal();
    const FVector Other = FVector::CrossProduct(Along, Side);
    AddLine(Out, Color, From, To, Thickness);
    for (const FVector& Across : {Side, -Side, Other, -Other})
    {
        AddLine(Out, Color, To, To - Way * HeadLength + Across * (Length * HeadSide), Thickness);
    }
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
    AddLine(Out, Color, A, B);
    AddLine(Out, Color, B, C);
    AddLine(Out, Color, C, A);
}

void LDebugLinesLibrary::AddCircle(
    TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FVector& A, const FVector& B, float Radius)
{
    FVector Last = Center + A * Radius;
    for (int32 Segment = 1; Segment <= CircleSegments; ++Segment)
    {
        const float Angle = 2.0f * LMathLibrary::Pi * static_cast<float>(Segment) / static_cast<float>(CircleSegments);
        const FVector Next = Center + (A * LMathLibrary::Cos(Angle) + B * LMathLibrary::Sin(Angle)) * Radius;
        AddLine(Out, Color, Last, Next);
        Last = Next;
    }
}

void LDebugLinesLibrary::AddBox(
    TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FVector& Size, const FQuat& Rotation)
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
                AddLine(Out, Color, Corners[Corner], Corners[Corner | Bit]);
            }
        }
    }
}

void LDebugLinesLibrary::AddSphere(
    TArray<FDebugShape>& Out, FColor Color, const FVector& Center, const FQuat& Rotation, float Radius)
{
    const FVector Forward = Rotation.RotateVector(FVector::Forward());
    const FVector Right = Rotation.RotateVector(FVector::Right());
    const FVector Up = Rotation.RotateVector(FVector::Up());
    AddCircle(Out, Color, Center, Forward, Right, Radius);
    AddCircle(Out, Color, Center, Forward, Up, Radius);
    AddCircle(Out, Color, Center, Right, Up, Radius);
}

void LDebugLinesLibrary::AddCapsule(TArray<FDebugShape>& Out, FColor Color, const FVector& Start, const FVector& End,
    const FQuat& Rotation, float Radius)
{
    AddSphere(Out, Color, Start, Rotation, Radius);
    if (Start == End)
    {
        return;
    }
    AddSphere(Out, Color, End, Rotation, Radius);

    // Four lines along the sides, square to the capsule's axis
    const FVector Along = (End - Start).GetSafeNormal();
    const FVector Up = Rotation.RotateVector(FVector::Up());
    const FVector Forward = Rotation.RotateVector(FVector::Forward());
    const FVector Side = LMathLibrary::Abs(FVector::DotProduct(Along, Up)) < 0.9f
        ? FVector::CrossProduct(Along, Up).GetSafeNormal()
        : FVector::CrossProduct(Along, Forward).GetSafeNormal();
    const FVector Other = FVector::CrossProduct(Along, Side);
    for (const FVector Offset : {Side, -Side, Other, -Other})
    {
        AddLine(Out, Color, Start + Offset * Radius, End + Offset * Radius);
    }
}
