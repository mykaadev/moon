#include "Water/Libraries/LWaterMeshesLibrary.h"

#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Water/Types/WaterTypes.h"

void LWaterMeshesLibrary::SetSpline(FWaterSource& Source, MSplinePath Spline)
{
    // Places nearer to one another than this count as one, in centimeters
    static constexpr float Same = 1.0f;
    TArray<FVector2>& Outline = Source.Outline;
    Outline.Clear();
    Source.OutlineHeight = LMathLibrary::MaxFloat;
    Source.Min = FVector2(LMathLibrary::MaxFloat, LMathLibrary::MaxFloat);
    Source.Max = Source.Min * -1.0f;
    for (const FSplinePlace& Place : Spline.GetPlaces())
    {
        const FVector2 Point = FVector2(Place.Location.X, Place.Location.Y);
        const FVector2 Around = FVector2(Place.Width, Place.Width) * 0.5f;
        const FVector2 Low = Point - Around;
        const FVector2 High = Point + Around;
        Source.Min = FVector2(LMathLibrary::Min(Source.Min.X, Low.X), LMathLibrary::Min(Source.Min.Y, Low.Y));
        Source.Max = FVector2(LMathLibrary::Max(Source.Max.X, High.X), LMathLibrary::Max(Source.Max.Y, High.Y));
        Source.OutlineHeight = LMathLibrary::Min(Source.OutlineHeight, Place.Location.Z);
        if (Outline.IsEmpty() || (Point - Outline.Last()).LengthSquared() > Same)
        {
            Outline.Add(Point);
        }
    }
    while (Outline.Num() > 1 && (Outline.Last() - Outline[0]).LengthSquared() <= Same)
    {
        Outline.Pop();
    }
    if (Outline.Num() < 3)
    {
        Outline.Clear();
    }
    Source.Spline = MoveTemp(Spline);
}

FMeshData LWaterMeshesLibrary::MakeSheet(TArray<FMeshVertex> Corners, int32 Columns)
{
    TArray<uint32> Indices;
    const int32 Rows = Corners.Num() / LMathLibrary::Max(Columns, 1);
    for (int32 Row = 0; Row + 1 < Rows; ++Row)
    {
        for (int32 Column = 0; Column + 1 < Columns; ++Column)
        {
            const uint32 A = static_cast<uint32>(Row * Columns + Column);
            const uint32 B = A + 1;
            const uint32 C = A + static_cast<uint32>(Columns);
            const uint32 D = C + 1;
            const FMeshVertex& First = Corners[static_cast<int32>(A)];
            const FVector Across = Corners[static_cast<int32>(B)].Position - First.Position;
            const FVector Down = Corners[static_cast<int32>(C)].Position - First.Position;

            // A front face turns against its normal
            if (FVector::DotProduct(FVector::CrossProduct(Across, Down), First.Normal) < 0.0f)
            {
                Indices.Append({A, B, C, D, C, B});
            }
            else
            {
                Indices.Append({A, C, B, D, B, C});
            }
        }
    }
    return Finish(MoveTemp(Corners), MoveTemp(Indices));
}

FMeshData LWaterMeshesLibrary::Finish(TArray<FMeshVertex> Vertices, TArray<uint32> Indices)
{
    FMeshData Data;
    Data.Vertices = MoveTemp(Vertices);
    Data.Indices = MoveTemp(Indices);
    FMeshSection Section;
    Section.IndexCount = static_cast<uint32>(Data.Indices.Num());
    Data.Sections.Add(Section);
    Data.Materials.Add({});
    LMeshesLibrary::Finish(Data);
    return Data;
}
