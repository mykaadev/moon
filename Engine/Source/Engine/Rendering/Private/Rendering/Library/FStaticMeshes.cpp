#include "Rendering/Library/FStaticMeshes.h"

#include "Meshes/Data/FMeshData.h"
#include "Meshes/Library/FMeshDetail.h"
#include "Meshes/Library/FMeshes.h"
#include "Rendering/MStaticMesh.h"
#include "Rendering/MTexture.h"
#include "Rendering/RenderingTypes.h"
#include "Rendering/Vulkan/MVulkanAssetStore.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

TResult<void> FStaticMeshes::Fill(MStaticMesh& Mesh, const FMeshData& Data, TArrayView<const uint32> ImageTextures,
    const FFindAssetTexture& FindAssetTexture, FStringView Name)
{
    const TArray<FGpuMaterial> Materials = AddSections(Data, ImageTextures, FindAssetTexture, Mesh);

    const TArrayView<const FMeshTangent> Tangents = Data.Tangents.Num() == Data.Vertices.Num()
        ? TArrayView<const FMeshTangent>(Data.Tangents)
        : TArrayView<const FMeshTangent>();
    TResult<FMeshRange> Range = Mesh.Store->AllocateMesh(Data.Vertices, Tangents, Data.Indices, Materials, &Data);
    if (Range.IsError())
    {
        return MakeError("Cannot place the mesh '{}' in GPU memory: {}", Name, Range.GetError().Message);
    }
    Mesh.Range = MakeUnique<FMeshRange>(Range.GetValue());
    for (MStaticMesh::FSection& Section : Mesh.Sections)
    {
        Section.Material += Mesh.Range->FirstMaterial;
    }
    Mesh.CornerCount = Data.Vertices.Num();
    Mesh.BoneCount = Data.Weights.IsEmpty() ? 0 : Data.Bones.Num();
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

TResult<void> FStaticMeshes::FillPosed(
    MStaticMesh& Mesh, const TSharedPtr<const MStaticMesh>& Rest, const FMeshData& Data)
{
    // The runs of the body in full detail, drawn whole: the clusters are cut for the mesh at rest
    uint32 IndexCount = 0;
    for (const MStaticMesh::FSection& Section : Rest->Sections)
    {
        if (Section.Part != -1)
        {
            continue;
        }
        MStaticMesh::FSection& Drawn = Mesh.Sections.Emplace();
        Drawn.FirstIndex = Section.FirstIndex;
        Drawn.IndexCount = Section.IndexCount;
        Drawn.Material = Section.Material;
        Drawn.bMasked = Section.bMasked;
        Drawn.Kind = Section.Kind;
        Drawn.Wind = Section.Wind;
        Drawn.bTwoSided = Section.bTwoSided;
        IndexCount = FMath::Max(IndexCount, Section.FirstIndex + Section.IndexCount);
    }
    TResult<FMeshRange> Range = Mesh.Store->AllocatePosedMesh(
        Rest->CornerCount, TArrayView<const uint32>(Data.Indices.GetData(), static_cast<int32>(IndexCount)));
    ENGINE_RETURN_IF_ERROR(Range);
    Mesh.Range = MakeUnique<FMeshRange>(Range.GetValue());
    Mesh.Rest = Rest;
    Mesh.BoundsMin = Rest->BoundsMin;
    Mesh.BoundsMax = Rest->BoundsMax;
    Mesh.GridStart = Rest->GridStart;
    Mesh.TriangleCount = Rest->TriangleCount;
    Mesh.CornerCount = Rest->CornerCount;
    Mesh.BoneCount = Rest->BoneCount;
    return {};
}

TArray<FGpuMaterial> FStaticMeshes::AddSections(const FMeshData& Data, TArrayView<const uint32> ImageTextures,
    const FFindAssetTexture& FindAssetTexture, MStaticMesh& Mesh)
{
    // The clusters of a section lie side by side, and so do their groups and blocks
    TArray<MStaticMesh::FSection> Cut;
    Cut.SetNum(Data.Sections.Num());
    for (int32 Index = 0; Index < Data.Clusters.Num(); ++Index)
    {
        MStaticMesh::FSection& Section = Cut[Data.Clusters[Index].Section];
        Section.FirstCluster = Section.ClusterCount == 0 ? Index : Section.FirstCluster;
        ++Section.ClusterCount;
        Section.MostShown += Data.Clusters[Index].Group == -1 ? 1 : 0;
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

    // One material slot per section, side by side, filled once
    TArray<FGpuMaterial> Materials;
    for (int32 Index = 0; Index < Data.Sections.Num(); ++Index)
    {
        const FMeshSection& Section = Data.Sections[Index];
        if (!FMeshes::HasTriangles(Data, Section))
        {
            continue;
        }
        const FMeshMaterial Material =
            Data.Materials.IsValidIndex(Section.Material) ? Data.Materials[Section.Material] : FMeshMaterial();
        MStaticMesh::FSection Drawn = Cut[Index];
        Drawn.FirstIndex = Section.FirstIndex;
        Drawn.IndexCount = Section.IndexCount;
        Drawn.Material = AddMaterial(Material, ImageTextures, FindAssetTexture, Mesh, Materials);
        Drawn.bMasked = Material.AlphaCutoff > 0.0f;
        Drawn.Kind = Material.Kind;
        Drawn.Wind = Material.Wind;
        Drawn.bTwoSided = Material.bDoubleSided;
        Drawn.Part = Data.Parts.IsValidIndex(Section.Part) ? Section.Part : -1;
        Drawn.bClosed = Section.bClosed;
        Mesh.Sections.Add(Drawn);
        Mesh.TriangleCount += static_cast<int32>(Section.IndexCount / 3);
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
    Gpu.PaintColumns = static_cast<uint32>(FMath::Max(Material.PaintColumns, 1));
    Gpu.PaintRows = static_cast<uint32>(FMath::Max(Material.PaintRows, 1));
    Gpu.HeightBlend = FMath::Clamp(Material.LayerHeightBlend, 0.0f, 1.0f);
    Gpu.Clearness = FMath::Max(Material.Water.Clearness, 1.0f);
    Gpu.WaveHeight = FMath::Max(Material.Water.WaveHeight, 0.0f);
    Gpu.WaveLength = FMath::Max(Material.Water.WaveLength, 1.0f);
    Gpu.Flow = Material.Water.Flow;
    Gpu.Foam = FMath::Max(Material.Water.Foam, 0.0f);

    // From degrees for each meter to radians for each centimeter
    Gpu.Sway.Bend = FMath::DegreesToRadians(FMath::Max(Material.Wind.Bend, 0.0f)) * 0.01f;
    Gpu.Sway.Swings = FMath::Round(Material.Wind.Swings * FRenderWind::TimeAround) / FRenderWind::TimeAround;
    Gpu.Sway.Flutter = FMath::Max(Material.Wind.Flutter, 0.0f);
    Gpu.Sway.HeldAt = static_cast<uint32>(Material.Wind.HeldAt);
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
        Gpu.BaseColor = FLinearColor::FromColor(Layer.Color);
        Gpu.Metallic = Layer.Orm.IsValid() ? 1.0f : 0.0f;
        Gpu.Roughness = Layer.Roughness;
        Gpu.BaseColorTexture = GetAssetTexture(Layer.BaseColor, true, FindAssetTexture, Mesh.AssetTextures);
        Gpu.NormalTexture = GetAssetTexture(Layer.Normal, false, FindAssetTexture, Mesh.AssetTextures);
        Gpu.MetalRoughTexture = GetAssetTexture(Layer.Orm, false, FindAssetTexture, Mesh.AssetTextures);
        Gpu.Tiling = FMath::Max(Layer.Tiling, 0.001f);
        if (Layer.bWrapSteep && Material.LayerSpan.X > 0.0f && Material.LayerSpan.Y > 0.0f)
        {
            Gpu.SideRepeatX = Gpu.Tiling / Material.LayerSpan.X;
            Gpu.SideRepeatY = Gpu.Tiling / Material.LayerSpan.Y;
        }
        if (Index % 4 == 0)
        {
            // The first of each four carries the images that weigh all of them
            const auto FindImage = [&](const TArray<FAssetId>& Images, int32 Place)
            {
                return Images.IsValidIndex(Place)
                    ? GetAssetTexture(Images[Place], false, FindAssetTexture, Mesh.AssetTextures)
                    : 0u;
            };
            Gpu.LayerWeightsTexture = FindImage(Material.MoreLayerWeights, Index / 4 - 1);
            Gpu.PaintTexture = FindImage(Material.LayerPaint, Index / 4);
        }
        Materials.Add(Gpu);
    }
    return Slot;
}
