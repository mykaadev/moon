#include "Water/Library/FWaterMeshes.h"

#include "Meshes/Library/FMeshes.h"

FMeshData FWaterMeshes::MakeSheet(TArray<FMeshVertex> Corners, int32 Columns)
{
    TArray<uint32> Indices;
    const int32 Rows = Corners.Num() / FMath::Max(Columns, 1);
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

FMeshData FWaterMeshes::Finish(TArray<FMeshVertex> Vertices, TArray<uint32> Indices)
{
    FMeshData Data;
    Data.Vertices = MoveTemp(Vertices);
    Data.Indices = MoveTemp(Indices);
    FMeshSection Section;
    Section.IndexCount = static_cast<uint32>(Data.Indices.Num());
    Data.Sections.Add(Section);
    Data.Materials.Add({});
    FMeshes::Finish(Data);
    return Data;
}
