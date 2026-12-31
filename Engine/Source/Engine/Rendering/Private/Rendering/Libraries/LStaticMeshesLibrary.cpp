#include "Rendering/Libraries/LStaticMeshesLibrary.h"

#include "Assets/Meshes/Libraries/LMeshDetailLibrary.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Rendering/Assets/AStaticMeshAsset.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Types/RenderingTypes.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

TResult<void> LStaticMeshesLibrary::Fill(AStaticMeshAsset& Mesh, const FMeshData& Data, TArrayView<const uint32> ImageTextures,
    const FFindAssetTexture& FindAssetTexture, FStringView Name, uint64 Shape)
{
    const TArray<FMeshClusterBlock> Blocks = LMeshDetailLibrary::GetClusterBlocks(Data);
    const TArray<FGpuMaterial> Materials = AddSections(Data, Blocks, ImageTextures, FindAssetTexture, Mesh);
    const TResult<TSharedPtr<const FMeshRange>> Range = Mesh.Store->AllocateMesh(Data, Blocks, Shape);
    if (Range.IsError())
    {
        return MakeError("Cannot place the mesh '{}' in GPU memory: {}", Name, Range.GetError().Message);
    }
    Mesh.Range = Range.GetValue();
    const TResult<FMaterialRange> Placed = Mesh.Store->AllocateMaterials(Materials);
    if (Placed.IsError())
    {
        return MakeError("Cannot place the materials of the mesh '{}' in GPU memory: {}", Name, Placed.GetError().Message);
    }
    Mesh.Materials = MakeUnique<FMaterialRange>(Placed.GetValue());
    for (AStaticMeshAsset::FSection& Section : Mesh.Sections)
    {
        Section.Material += Mesh.Materials->FirstMaterial;
    }
    Mesh.CornerCount = Data.Vertices.Num();
    Mesh.BoneCount = Data.Weights.IsEmpty() ? 0 : Data.Bones.Num();
    if (Mesh.BoneCount > 0)
    {
        // With fewer corners a section that is drawn whole has only its simplest triangles
        Mesh.CornerLevels = LMeshDetailLibrary::GetCornerLevels(Data);
        for (const AStaticMeshAsset::FSection& Section : Mesh.Sections)
        {
            Mesh.CornerLevels.SetNum(Section.SimplestCount > 0 || Section.Part != -1 ? Mesh.CornerLevels.Num() : 1);
        }
    }
    Mesh.Lights = Data.Lights;
    Mesh.BoundsMin = Data.BoundsMin;
    Mesh.GridStart = Data.BoundsMin + Data.GridOffset;
    Mesh.BoundsMax = Data.BoundsMax;
    for (const FMeshPart& Part : Data.Parts)
    {
        AStaticMeshAsset::FPart Drawn;
        Drawn.Key = Data.Nodes.IsValidIndex(Part.Node) ? LMeshesLibrary::GetPartKey(Data.Nodes[Part.Node].Name) : 0;
        Drawn.BoundsMin = Part.BoundsMin;
        Drawn.BoundsMax = Part.BoundsMax;
        Mesh.Parts.Add(Drawn);
    }
    return {};
}

TResult<TSharedPtr<const AStaticMeshAsset>> LStaticMeshesLibrary::MakePosed(
    const TSharedPtr<const AStaticMeshAsset>& Rest, bool bLevels, int32 CornerLevel)
{
    TUniquePtr<AStaticMeshAsset> Mesh(new AStaticMeshAsset(*Rest->Store));

    // The runs of the body: a part of the mesh follows no pose
    for (const AStaticMeshAsset::FSection& Section : Rest->Sections)
    {
        if (Section.Part == -1)
        {
            Mesh->Sections.Add(Section);
            Mesh->Sections.Last().ClusterCount = bLevels ? Section.ClusterCount : 0;
        }
    }
    const int32 CornerCount = CornerLevel > 0 ? Rest->CornerLevels[CornerLevel].CornerCount : Rest->CornerCount;
    const TResult<TSharedPtr<const FMeshRange>> Range = Rest->Store->AllocatePosedMesh(*Rest->Range, CornerCount);
    ENGINE_RETURN_IF_ERROR(Range);
    Mesh->Range = Range.GetValue();
    Mesh->Rest = Rest;
    Mesh->bPosedLevels = bLevels;
    Mesh->CornerLevel = CornerLevel;
    Mesh->BoundsMin = Rest->BoundsMin;
    Mesh->BoundsMax = Rest->BoundsMax;
    Mesh->GridStart = Rest->GridStart;
    Mesh->TriangleCount = Rest->TriangleCount;
    Mesh->CornerCount = CornerCount;
    Mesh->BoneCount = Rest->BoneCount;
    return TSharedPtr<const AStaticMeshAsset>(MoveTemp(Mesh));
}

TArray<FGpuMaterial> LStaticMeshesLibrary::AddSections(const FMeshData& Data, TArrayView<const FMeshClusterBlock> Blocks,
    TArrayView<const uint32> ImageTextures, const FFindAssetTexture& FindAssetTexture, AStaticMeshAsset& Mesh)
{
    // The clusters of a section lie side by side, and so do their groups and blocks
    TArray<AStaticMeshAsset::FSection> Cut;
    Cut.SetNum(Data.Sections.Num());
    for (int32 Index = 0; Index < Data.Clusters.Num(); ++Index)
    {
        AStaticMeshAsset::FSection& Section = Cut[Data.Clusters[Index].Section];
        Section.FirstCluster = Section.ClusterCount == 0 ? Index : Section.FirstCluster;
        ++Section.ClusterCount;
        Section.MostShown += Data.Clusters[Index].Group == -1 ? 1 : 0;
        if (const FMeshCluster& Cluster = Data.Clusters[Index]; Cluster.Parent == -1)
        {
            // The simplest ones come first in their section
            const uint32 First = static_cast<uint32>(Cluster.FirstTriangle) * 3;
            const bool bFirst = Section.ClusterCount == 1;
            const bool bInRow = bFirst || (Section.SimplestCount > 0 && First == Section.FirstSimplest + Section.SimplestCount);
            Section.FirstSimplest = bFirst ? First : Section.FirstSimplest;
            Section.SimplestCount = bInRow ? Section.SimplestCount + static_cast<uint32>(Cluster.TriangleCount) * 3 : 0;
        }
    }
    for (int32 Index = Data.ClusterGroups.Num() - 1; Index >= 0; --Index)
    {
        AStaticMeshAsset::FSection& Section = Cut[Data.ClusterGroups[Index].Section];
        Section.FirstGroup = Index;
        ++Section.GroupCount;
    }
    for (int32 Index = 0; Index < Blocks.Num(); ++Index)
    {
        const FMeshClusterBlock& Block = Blocks[Index];
        AStaticMeshAsset::FSection& Section = Cut[Block.Section];
        if (Block.FirstCluster == Section.FirstCluster)
        {
            Section.FirstBlock = Index;
            Section.DetailCenter = Block.DetailCenter;
            Section.DetailRadius = Block.DetailRadius;
        }
        LMeshDetailLibrary::Enclose(Section.DetailCenter, Section.DetailRadius, Block.DetailCenter, Block.DetailRadius);
    }

    // One material slot per section, side by side, filled once
    TArray<FGpuMaterial> Materials;
    for (int32 Index = 0; Index < Data.Sections.Num(); ++Index)
    {
        const FMeshSection& Section = Data.Sections[Index];
        if (!LMeshesLibrary::HasTriangles(Data, Section))
        {
            continue;
        }
        const FMeshMaterial Material =
            Data.Materials.IsValidIndex(Section.Material) ? Data.Materials[Section.Material] : FMeshMaterial();
        AStaticMeshAsset::FSection Drawn = Cut[Index];
        Drawn.FirstIndex = Section.FirstIndex;
        Drawn.IndexCount = Section.IndexCount;
        Drawn.Material = AddMaterial(Material, ImageTextures, FindAssetTexture, Mesh, Materials);
        Drawn.bMasked = Material.AlphaCutoff > 0.0f;
        Drawn.Kind = Material.Kind;
        Drawn.Wind = Material.Wind;
        Drawn.bTwoSided = Material.Sides != EMaterialSides::Front;
        Drawn.Part = Data.Parts.IsValidIndex(Section.Part) ? Section.Part : -1;
        Drawn.bClosed = Section.bClosed;
        Mesh.Sections.Add(Drawn);
        Mesh.TriangleCount += static_cast<int32>(Section.IndexCount / 3);
    }
    return Materials;
}

uint32 LStaticMeshesLibrary::GetAssetTexture(
    FAssetId Id, EMaterialImage Read, const FFindAssetTexture& FindAssetTexture, TArray<TSharedPtr<ATextureAsset>>& OutTextures)
{
    // Image assets are shared with every mesh that names them, and kept while one of them lives
    const TSharedPtr<ATextureAsset> Texture =
        Id.IsValid() && FindAssetTexture.IsSet() ? FindAssetTexture(Id, Read) : TSharedPtr<ATextureAsset>();
    if (!Texture.IsValid())
    {
        return 0;
    }
    OutTextures.AddUnique(Texture);
    return Texture->Image->TextureIndex;
}

FGpuMaterial LStaticMeshesLibrary::MakeMaterial(const FMeshMaterial& Material, TArrayView<const uint32> ImageTextures,
    const FFindAssetTexture& FindAssetTexture, TArray<TSharedPtr<ATextureAsset>>& OutTextures)
{
    const auto TextureOf = [&](int32 Image, FAssetId Asset, EMaterialImage Read)
    {
        return Asset.IsValid() ? GetAssetTexture(Asset, Read, FindAssetTexture, OutTextures)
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
    Gpu.BaseColorTexture = TextureOf(
        Material.BaseColorImage, Material.ColorMap, Material.AlphaCutoff > 0.0f ? EMaterialImage::CutOut : EMaterialImage::Color);
    Gpu.NormalTexture = TextureOf(Material.NormalImage, Material.NormalMap, EMaterialImage::Numbers);
    Gpu.MetalRoughTexture = TextureOf(Material.MetalRoughImage, Material.OrmMap, EMaterialImage::Numbers);
    Gpu.OcclusionTexture = TextureOf(Material.OcclusionImage, Material.OrmMap, EMaterialImage::Numbers);
    Gpu.EmissiveTexture = TextureOf(Material.EmissiveImage, FAssetId(), EMaterialImage::Color);
    Gpu.Tiling = Material.Tiling;
    Gpu.CellColumns = static_cast<uint32>(LMathLibrary::Max(Material.CellColumns, 1));
    Gpu.CellRows = static_cast<uint32>(LMathLibrary::Max(Material.CellRows, 1));
    Gpu.LayerWeightsTexture = GetAssetTexture(Material.LayerWeights, EMaterialImage::Numbers, FindAssetTexture, OutTextures);
    Gpu.LineColor = Material.LineColor.GetPacked();
    Gpu.Square = Material.Square;
    Gpu.PaintColumns = static_cast<uint32>(LMathLibrary::Max(Material.PaintColumns, 1));
    Gpu.PaintRows = static_cast<uint32>(LMathLibrary::Max(Material.PaintRows, 1));
    Gpu.HeightBlend = LMathLibrary::Clamp(Material.LayerHeightBlend, 0.0f, 1.0f);
    Gpu.Clearness = LMathLibrary::Max(Material.Water.Clearness, 1.0f);
    Gpu.WaveHeight = LMathLibrary::Max(Material.Water.WaveHeight, 0.0f);
    Gpu.WaveLength = LMathLibrary::Max(Material.Water.WaveLength, 1.0f);
    Gpu.Flow = Material.Water.Flow;
    Gpu.Foam = LMathLibrary::Max(Material.Water.Foam, 0.0f);

    Gpu.BackAlike = Material.Sides == EMaterialSides::Alike ? 1u : 0u;
    return Gpu;
}

FGpuSway LStaticMeshesLibrary::MakeSway(const FWindSway& Sway)
{
    // From degrees for each meter to radians for each centimeter
    FGpuSway Gpu;
    Gpu.Bend = LMathLibrary::DegreesToRadians(LMathLibrary::Max(Sway.Bend, 0.0f)) * 0.01f;
    Gpu.Swings = LMathLibrary::Round(Sway.Swings * FRenderWind::TimeAround) / FRenderWind::TimeAround;
    Gpu.Flutter = LMathLibrary::Max(Sway.Flutter, 0.0f);
    Gpu.HeldAt = static_cast<uint32>(Sway.HeldAt);
    return Gpu;
}

uint32 LStaticMeshesLibrary::AddMaterial(const FMeshMaterial& Material, TArrayView<const uint32> ImageTextures,
    const FFindAssetTexture& FindAssetTexture, AStaticMeshAsset& Mesh, TArray<FGpuMaterial>& Materials)
{
    const int32 LayerCount = LMathLibrary::Min(Material.Layers.Num(), FMeshMaterial::MaxLayers);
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
        Gpu.BaseColorTexture = GetAssetTexture(Layer.BaseColor, EMaterialImage::Color, FindAssetTexture, Mesh.AssetTextures);
        Gpu.NormalTexture = GetAssetTexture(Layer.Normal, EMaterialImage::Numbers, FindAssetTexture, Mesh.AssetTextures);
        Gpu.MetalRoughTexture = GetAssetTexture(Layer.Orm, EMaterialImage::Numbers, FindAssetTexture, Mesh.AssetTextures);
        Gpu.Tiling = LMathLibrary::Max(Layer.Tiling, 0.001f);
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
                    ? GetAssetTexture(Images[Place], EMaterialImage::Numbers, FindAssetTexture, Mesh.AssetTextures)
                    : 0u;
            };
            Gpu.LayerWeightsTexture = FindImage(Material.MoreLayerWeights, Index / 4 - 1);
            Gpu.PaintTexture = FindImage(Material.LayerPaint, Index / 4);
        }
        Materials.Add(Gpu);
    }
    return Slot;
}
