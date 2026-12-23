#include "Blockout/Library/FBlockoutMeshes.h"

#include "Blockout/Library/FBlockoutSolids.h"
#include "Meshes/Library/FMeshes.h"
#include "Misc/Library/FHash.h"

/** How many images go over a centimeter */
static constexpr float ImagesPerCentimeter = 0.01f;

TArray<FAssetId> FBlockoutMeshes::GetMaterials(const FBlockoutSolid& Solid)
{
    TArray<FAssetId> Materials;
    for (const FBlockoutFace& Face : Solid.Faces)
    {
        if (!Materials.Contains(Face.Material))
        {
            Materials.Add(Face.Material);
        }
    }
    return Materials;
}

FMeshData FBlockoutMeshes::Build(const FBlockoutSolid& Solid, FAssetId Material)
{
    FMeshData Data;
    for (int32 Face = 0; Face < Solid.Faces.Num(); ++Face)
    {
        if (Solid.Faces[Face].Material != Material)
        {
            continue;
        }

        // Each face has corners of its own, so its edges stay sharp
        const FVector Normal = FBlockoutSolids::GetNormal(Solid, Face);
        FVector X;
        FVector Y;
        (void)FBlockoutSolids::Lay(Solid, Face, X, Y);
        TMap<int32, uint32> Corners;
        for (const int32 Point : FBlockoutSolids::Fill(Solid, Face))
        {
            if (!Corners.Contains(Point))
            {
                const FVector Location = Solid.Points[Point];
                Corners.Add(Point, static_cast<uint32>(Data.Vertices.Num()));
                FMeshVertex Vertex;
                Vertex.Position = Location;
                Vertex.Normal = Normal;

                // An image's rows go down, so its top is up on a wall
                Vertex.TextureCoordinate = FVector2(FVector::DotProduct(Location, X), -FVector::DotProduct(Location, Y)) * ImagesPerCentimeter;
                Data.Vertices.Add(Vertex);
            }
            Data.Indices.Add(Corners.FindRef(Point));
        }
    }
    FMeshSection Section;
    Section.IndexCount = static_cast<uint32>(Data.Indices.Num());
    Data.Sections.Add(Section);
    Data.Materials.Add({});
    FMeshes::Finish(Data);
    return Data;
}

uint64 FBlockoutMeshes::GetKey(const FBlockoutSolid& Solid, FAssetId Material)
{
    uint64 Key = 0xB10C;
    for (const FBlockoutFace& Face : Solid.Faces)
    {
        if (Face.Material != Material)
        {
            continue;
        }
        Key = HashCombine(Key, static_cast<uint64>(Face.Corners.Num()));
        for (const int32 Corner : Face.Corners)
        {
            const FVector& Point = Solid.Points[Corner];
            const TArray<float> Place = {Point.X, Point.Y, Point.Z};
            Key = FHash::Floats(Key, Place);
        }
    }
    return Key;
}
