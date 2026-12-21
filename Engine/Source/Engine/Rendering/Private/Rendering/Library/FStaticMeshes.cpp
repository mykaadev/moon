#include "Rendering/Library/FStaticMeshes.h"

#include "Meshes/Data/FMeshData.h"
#include "Meshes/Library/FMeshDetail.h"
#include "Meshes/Library/FMeshes.h"
#include "Rendering/MStaticMesh.h"
#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanAssetStore.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

static constexpr FLogCategory LogRendering = FLogCategory("Rendering");

TResult<void> FStaticMeshes::Fill(MStaticMesh& Mesh, const FMeshData& Data, TArrayView<const uint32> ImageTextures,
    const FFindAssetTexture& FindAssetTexture, FStringView Name)
{
    const TArray<int32> Levels = GetDrawnLevels(Data, Name, Mesh);
    const TArray<FGpuMaterial> Materials = AddSections(Data, Levels, ImageTextures, FindAssetTexture, Mesh);

    const TArrayView<const FMeshTangent> Tangents = Data.Tangents.Num() == Data.Vertices.Num()
        ? TArrayView<const FMeshTangent>(Data.Tangents)
        : TArrayView<const FMeshTangent>();
    TResult<FMeshRange> Range = Mesh.Store->AllocateMesh(
        Data.Vertices, Tangents, Data.Indices, Materials, Data.Clusters.IsEmpty() ? nullptr : &Data);
    if (Range.IsError())
    {
        return MakeError("Cannot place the mesh '{}' in GPU memory: {}", Name, Range.GetError().Message);
    }
    Mesh.Range = MakeUnique<FMeshRange>(Range.GetValue());
    for (MStaticMesh::FSection& Section : Mesh.Sections)
    {
        Section.Material += Mesh.Range->FirstMaterial;
    }
    Mesh.Lights = Data.Lights;
    Mesh.BoundsMin = Data.BoundsMin;
    Mesh.GridStart = Data.BoundsMin + Data.GridOffset;
    Mesh.BoundsMax = Data.BoundsMax;
    for (const FMeshPart& Part : Data.Parts)
    {
        MStaticMesh::FPart Drawn;
        Drawn.Key = Data.Nodes.IsValidIndex(Part.Node) ? FMeshes::GetPartKey(Data.Nodes[Part.Node].Name) : 0;
        Drawn.BoundsMin = Part.BoundsMin;
        Drawn.BoundsMax = Part.BoundsMax;
        Mesh.Parts.Add(Drawn);
    }
    return {};
}

TArray<int32> FStaticMeshes::GetDrawnLevels(const FMeshData& Data, FStringView Name, MStaticMesh& Mesh)
{
    // Levels with triangles are numbered again in order, so bad runs leave no gap
    TArray<int32> Levels = FMeshes::GetDrawnLevels(Data);
    if (Levels.Num() > MStaticMesh::MostLods)
    {
        FLog::Warning(LogRendering, "The mesh '{}' has {} levels of detail; only the first {} are drawn.", Name,
            Levels.Num(), MStaticMesh::MostLods);
        Levels.SetNum(MStaticMesh::MostLods);
    }

    // Culling picks a level by its error, so each strays at least as far as the one before
    Mesh.LodErrors.Add(0.0f);
    for (int32 Level = 1; Level < Levels.Num(); ++Level)
    {
        if (!Data.LodErrors.IsValidIndex(Levels[Level]))
        {
            FLog::Warning(LogRendering,
                "The mesh '{}' draws only its first {} levels of detail: level {} has no measured error.", Name, Level,
                Levels[Level]);
            Levels.SetNum(Level);
            break;
        }
        Mesh.LodErrors.Add(FMath::Max(Data.LodErrors[Levels[Level]], Mesh.LodErrors.Last()));
    }
    return Levels;
}

TArray<FGpuMaterial> FStaticMeshes::AddSections(const FMeshData& Data, const TArray<int32>& Levels,
    TArrayView<const uint32> ImageTextures, const FFindAssetTexture& FindAssetTexture, MStaticMesh& Mesh)
{
    // The clusters of a section lie side by side, and so do their groups and blocks
    TArray<MStaticMesh::FSection> Cut;
    Cut.SetNum(Data.Sections.Num());
    for (int32 Index = 0; Index < Data.Clusters.Num(); ++Index)
    {
        MStaticMesh::FSection& Section = Cut[Data.Clusters[Index].Section];
        Section.FirstCluster = Section.ClusterCount == 0 ? Index : Section.FirstCluster;
        ++Section.ClusterCount;
        Section.MostShown += Data.Clusters[Index].Level == 0 ? 1 : 0;
    }
    for (int32 Index = Data.ClusterGroups.Num() - 1; Index >= 0; --Index)
    {
        MStaticMesh::FSection& Section = Cut[Data.ClusterGroups[Index].Section];
        Section.FirstGroup = Index;
        ++Section.GroupCount;
    }
    const TArray<FMeshClusterBlock> Blocks = FMeshDetail::GetClusterBlocks(Data);
    for (int32 Index = 0; Index < Blocks.Num(); ++Index)
    {
        const FMeshClusterBlock& Block = Blocks[Index];
        MStaticMesh::FSection& Section = Cut[Block.Section];
        if (Block.FirstCluster == Section.FirstCluster)
        {
            Section.FirstBlock = Index;
            Section.DetailCenter = Block.DetailCenter;
            Section.DetailRadius = Block.DetailRadius;
        }
        FMeshDetail::Enclose(Section.DetailCenter, Section.DetailRadius, Block.DetailCenter, Block.DetailRadius);
    }
    Mesh.bClusterLevels = !Data.ClusterGroups.IsEmpty();

    // One material slot per section, side by side, filled once
    TArray<FGpuMaterial> Materials;
    for (int32 Index = 0; Index < Data.Sections.Num(); ++Index)
    {
        const FMeshSection& Section = Data.Sections[Index];
        const int32 Lod = FMeshes::HasTriangles(Data, Section) ? Levels.Find(FMath::Max(Section.Lod, 0)) : IndexNone;
        if (Lod == IndexNone)
        {
            continue;
        }
        const FMeshMaterial Material =
            Data.Materials.IsValidIndex(Section.Material) ? Data.Materials[Section.Material] : FMeshMaterial();
        MStaticMesh::FSection Drawn = Cut[Index];
        Drawn.FirstIndex = Section.FirstIndex;
        Drawn.IndexCount = Section.IndexCount;
        Drawn.Material = AddMaterial(Material, ImageTextures, FindAssetTexture, Mesh, Materials);
        Drawn.Lod = Lod;
        Drawn.bMasked = Material.AlphaCutoff > 0.0f;
        Drawn.bTwoSided = Material.bDoubleSided;
        Drawn.Part = Data.Parts.IsValidIndex(Section.Part) ? Section.Part : -1;
        Drawn.bClosed = Section.bClosed;
        Mesh.Sections.Add(Drawn);
        Mesh.TriangleCount += Lod == 0 ? static_cast<int32>(Section.IndexCount / 3) : 0;
        Mesh.LodCount = FMath::Max(Mesh.LodCount, Lod + 1);
    }
    return Materials;
}

uint32 FStaticMeshes::GetAssetTexture(
    FAssetId Id, bool bSrgb, const FFindAssetTexture& FindAssetTexture, TArray<TSharedPtr<MTexture>>& OutTextures)
{
    // Image assets are shared with every mesh that names them, and kept while one of them lives
    const TSharedPtr<MTexture> Texture =
        Id.IsValid() && FindAssetTexture.IsSet() ? FindAssetTexture(Id, bSrgb) : TSharedPtr<MTexture>();
    if (!Texture.IsValid())
    {
        return 0;
    }
    OutTextures.AddUnique(Texture);
    return Texture->Image->TextureIndex;
}

FGpuMaterial FStaticMeshes::MakeMaterial(const FMeshMaterial& Material, TArrayView<const uint32> ImageTextures,
    const FFindAssetTexture& FindAssetTexture, TArray<TSharedPtr<MTexture>>& OutTextures)
{
    const auto TextureOf = [&](int32 Image, FAssetId Asset, bool bSrgb)
    {
        return Asset.IsValid() ? GetAssetTexture(Asset, bSrgb, FindAssetTexture, OutTextures)
                               : (ImageTextures.IsValidIndex(Image) ? ImageTextures[Image] : 0u);
    };
    FGpuMaterial Gpu;
    Gpu.BaseColor = Material.BaseColor;
    Gpu.Emissive = FVector(Material.Emissive.R, Material.Emissive.G, Material.Emissive.B);
    Gpu.AlphaCutoff = Material.AlphaCutoff;
    Gpu.Metallic = Material.Metallic;
    Gpu.Roughness = Material.Roughness;
    Gpu.NormalScale = Material.NormalScale;
    Gpu.OcclusionStrength = Material.OcclusionStrength;
    Gpu.BaseColorTexture = TextureOf(Material.BaseColorImage, Material.ColorMap, true);
    Gpu.NormalTexture = TextureOf(Material.NormalImage, Material.NormalMap, false);
    Gpu.MetalRoughTexture = TextureOf(Material.MetalRoughImage, Material.OrmMap, false);
    Gpu.OcclusionTexture = TextureOf(Material.OcclusionImage, Material.OrmMap, false);
    Gpu.EmissiveTexture = TextureOf(Material.EmissiveImage, FAssetId(), true);
    Gpu.Tiling = Material.Tiling;
    Gpu.CellColumns = static_cast<uint32>(FMath::Max(Material.CellColumns, 1));
    Gpu.CellRows = static_cast<uint32>(FMath::Max(Material.CellRows, 1));
    Gpu.LayerWeightsTexture = GetAssetTexture(Material.LayerWeights, false, FindAssetTexture, OutTextures);
    Gpu.LineColor = Material.LineColor.GetPacked();
    Gpu.Square = Material.Square;
    return Gpu;
}

uint32 FStaticMeshes::AddMaterial(const FMeshMaterial& Material, TArrayView<const uint32> ImageTextures,
    const FFindAssetTexture& FindAssetTexture, MStaticMesh& Mesh, TArray<FGpuMaterial>& Materials)
{
    const int32 LayerCount = FMath::Min(Material.Layers.Num(), FMeshMaterial::MaxLayers);
    Materials.Add(MakeMaterial(Material, ImageTextures, FindAssetTexture, Mesh.AssetTextures));
    Materials.Last().LayerCount = static_cast<uint32>(LayerCount);
    const uint32 Slot = static_cast<uint32>(Materials.Num() - 1);
    for (int32 Index = 0; Index < LayerCount; ++Index)
    {
        // Without an ORM image a layer reads white: fully rough and not metal
        const FMaterialLayer& Layer = Material.Layers[Index];
        FGpuMaterial Gpu;
        Gpu.Metallic = Layer.Orm.IsValid() ? 1.0f : 0.0f;
        Gpu.Roughness = 1.0f;
        Gpu.BaseColorTexture = GetAssetTexture(Layer.BaseColor, true, FindAssetTexture, Mesh.AssetTextures);
        Gpu.NormalTexture = GetAssetTexture(Layer.Normal, false, FindAssetTexture, Mesh.AssetTextures);
        Gpu.MetalRoughTexture = GetAssetTexture(Layer.Orm, false, FindAssetTexture, Mesh.AssetTextures);
        Gpu.Tiling = FMath::Max(Layer.Tiling, 0.001f);
        Materials.Add(Gpu);
    }
    return Slot;
}
