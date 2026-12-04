#include "Assets/MPhysics3DAssets.h"

#include "Assets/MAssetManager.h"
#include "Rendering/Library/FGltfFile.h"
#include "Rendering/Library/FImageFile.h"

MPhysics3DAssets::MPhysics3DAssets(const MAssetManager& InAssets)
    : Assets(InAssets)
{
}

TResult<TArray<FVector>> MPhysics3DAssets::LoadMeshPoints(FAssetId Id)
{
    const TResult<FString> SourcePath = Assets.FindSourcePath(Id, EAssetType::Mesh);
    if (SourcePath.IsError())
    {
        return SourcePath.GetError();
    }
    const TResult<FMeshData> Mesh = FGltfFile::Load(SourcePath.GetValue());
    if (Mesh.IsError())
    {
        return Mesh.GetError();
    }
    TArray<FVector> Points;
    Points.Reserve(Mesh.GetValue().Vertices.Num());
    for (const FMeshVertex& Vertex : Mesh.GetValue().Vertices)
    {
        Points.Add(Vertex.Position);
    }
    return Points;
}

TResult<FHeightMap3D> MPhysics3DAssets::LoadHeightMap(FAssetId Id)
{
    const TResult<FString> SourcePath = Assets.FindSourcePath(Id, EAssetType::Texture);
    if (SourcePath.IsError())
    {
        return SourcePath.GetError();
    }
    TResult<FGrayImage> Image = FImageFile::LoadGrayPng(SourcePath.GetValue());
    if (Image.IsError())
    {
        return Image.GetError();
    }
    FGrayImage Gray = Image.StealValue();
    return FHeightMap3D{.Columns = Gray.Width, .Rows = Gray.Height, .Samples = MoveTemp(Gray.Pixels)};
}
