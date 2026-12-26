#include "Core/Math/Libraries/LPolygonsLibrary.h"

#include "Core/Math/Libraries/LMathLibrary.h"

TArray<uint32> LPolygonsLibrary::Fill(TArrayView<const FVector2> Points)
{
    TArray<uint32> Left;
    for (int32 Index = 0; Index < Points.Num(); ++Index)
    {
        Left.Add(static_cast<uint32>(Index));
    }

    // Cuts off one corner after the other whose triangle holds no other point. The line back to the start is walked in
    // the direction in which the corners that can be cut turn from X to Y
    if (GetArea(Points) < 0.0f)
    {
        for (int32 Index = 0; Index < Left.Num() / 2; ++Index)
        {
            Swap(Left[Index], Left[Left.Num() - 1 - Index]);
        }
    }
    TArray<uint32> Indices;
    int32 Tries = 0;
    int32 Corner = 0;
    while (Left.Num() > 3 && Tries < Left.Num())
    {
        const int32 Count = Left.Num();
        Corner %= Count;
        const uint32 A = Left[(Corner + Count - 1) % Count];
        const uint32 B = Left[Corner];
        const uint32 C = Left[(Corner + 1) % Count];
        const FVector2 Tip[] = {Points[static_cast<int32>(A)], Points[static_cast<int32>(B)], Points[static_cast<int32>(C)]};
        const float Turn = GetTurn(Tip[0], Tip[1], Tip[2]);
        bool bEar = Turn >= 0.0f;
        for (int32 Other = 0; bEar && Turn > 0.0f && Other < Count; ++Other)
        {
            const uint32 Index = Left[Other];
            const FVector2 Point = Points[static_cast<int32>(Index)];
            bEar = Index == A || Index == B || Index == C || GetTurn(Tip[0], Tip[1], Point) < 0.0f
                || GetTurn(Tip[1], Tip[2], Point) < 0.0f || GetTurn(Tip[2], Tip[0], Point) < 0.0f;
        }
        if (!bEar)
        {
            ++Corner;
            ++Tries;
            continue;
        }
        if (Turn > 0.0f)
        {
            Indices.Append({A, C, B});
        }
        Left.RemoveAt(Corner);
        Tries = 0;

        // On from the next corner but one, so the triangles do not all meet in one point
        ++Corner;
    }
    if (Left.Num() == 3)
    {
        Indices.Append({Left[0], Left[2], Left[1]});
    }
    return Indices;
}

bool LPolygonsLibrary::IsInside(TArrayView<const FVector2> Points, FVector2 Point)
{
    // Inside is where a line to the side crosses the outline an odd number of times
    bool bInside = false;
    for (int32 Corner = 0; Corner < Points.Num(); ++Corner)
    {
        const FVector2 A = Points[Corner];
        const FVector2 B = Points[(Corner + 1) % Points.Num()];
        if ((A.Y > Point.Y) != (B.Y > Point.Y) && Point.X < (B.X - A.X) * (Point.Y - A.Y) / (B.Y - A.Y) + A.X)
        {
            bInside = !bInside;
        }
    }
    return bInside;
}

float LPolygonsLibrary::GetArea(TArrayView<const FVector2> Points)
{
    float Twice = 0.0f;
    for (int32 Index = 1; Index + 1 < Points.Num(); ++Index)
    {
        Twice += GetTurn(Points[0], Points[Index], Points[Index + 1]);
    }
    return Twice * 0.5f;
}

bool LPolygonsLibrary::CrossesItself(TArrayView<const FVector2> Points)
{
    const int32 Count = Points.Num();
    for (int32 First = 0; First < Count; ++First)
    {
        const FVector2 A = Points[First];
        const FVector2 B = Points[(First + 1) % Count];
        for (int32 Second = First + 2; Second < Count; ++Second)
        {
            if ((Second + 1) % Count == First)
            {
                continue;
            }
            const FVector2 C = Points[Second];
            const FVector2 D = Points[(Second + 1) % Count];
            if ((GetTurn(A, B, C) > 0.0f) != (GetTurn(A, B, D) > 0.0f) && (GetTurn(C, D, A) > 0.0f) != (GetTurn(C, D, B) > 0.0f))
            {
                return true;
            }
        }
    }
    return false;
}

float LPolygonsLibrary::GetTurn(FVector2 A, FVector2 B, FVector2 C)
{
    return (B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X);
}
