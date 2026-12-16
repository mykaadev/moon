#include "Rendering/Library/FStaticMeshes.h"

#include "Meshes/Data/FMeshData.h"
#include "Meshes/Library/FMeshes.h"
#include "Rendering/MStaticMesh.h"
#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanAssetStore.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

static constexpr FLogCategory LogRendering{"Rendering"};

TResult<void> FStaticMeshes::Fill(MStaticMesh& Mesh, const FMeshData& Data, TArrayView<const uint32> ImageTextures,
    const FFindAssetTexture& FindAssetTexture, FStringView Name)
{
    const TArray<int32> Levels = GetDrawnLevels(Data, Name, Mesh);
    const TArray<FGpuMaterial> Materials = AddSections(Data, Levels, ImageTextures, FindAssetTexture, Mesh);

    const TArrayView<const FMeshTangent> Tangents = Data.Tangents.Num() == Data.Vertices.Num()
        ? TArrayView<const FMeshTangent>(Data.Tangents)
        : TArrayView<const FMeshTangent>();
    TResult<FMeshRange> Range = Mesh.Store->AllocateMesh(Data.Vertices, Tangents, Data.Indices, Materials);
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
        Mesh.Parts.Add(
            {.Key = Data.Nodes.IsValidIndex(Part.Node) ? FMeshes::GetPartKey(Data.Nodes[Part.Node].Name) : 0,
                .BoundsMin = Part.BoundsMin,
                .BoundsMax = Part.BoundsMax});
    }
    return {};
}

TArray<int32> FStaticMeshes::GetDrawnLevels(const FMeshData& Data, FStringView Name, MStaticMesh& Mesh)
{
    // The levels that have triangles are numbered again in order, so a level whose runs are all bad leaves no gap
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
    // One material slot per section, side by side, filled once
    TArray<FGpuMaterial> Materials;
    for (const FMeshSection& Section : Data.Sections)
    {
        const int32 Lod = FMeshes::HasTriangles(Data, Section) ? Levels.Find(FMath::Max(Section.Lod, 0)) : IndexNone;
        if (Lod == IndexNone)
        {
            continue;
        }
        const FMeshMaterial Material =
            Data.Materials.IsValidIndex(Section.Material) ? Data.Materials[Section.Material] : FMeshMaterial();
        Mesh.Sections.Add(MStaticMesh::FSection{.FirstIndex = Section.FirstIndex,
            .IndexCount = Section.IndexCount,
            .Material = AddMaterial(Material, ImageTextures, FindAssetTexture, Mesh, Materials),
            .Lod = Lod,
            .bMasked = Material.AlphaCutoff > 0.0f,
            .bTwoSided = Material.bDoubleSided,
            .Part = Data.Parts.IsValidIndex(Section.Part) ? Section.Part : -1});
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
    const auto TextureOf = [ImageTextures](int32 Image)
    {
        return ImageTextures.IsValidIndex(Image) ? ImageTextures[Image] : 0u;
    };
    return {
        .BaseColor = Material.BaseColor,
        .Emissive = {Material.Emissive.R, Material.Emissive.G, Material.Emissive.B},
        .AlphaCutoff = Material.AlphaCutoff,
        .Metallic = Material.Metallic,
        .Roughness = Material.Roughness,
        .NormalScale = Material.NormalScale,
        .OcclusionStrength = Material.OcclusionStrength,
        .BaseColorTexture = Material.ColorMap.IsValid()
            ? GetAssetTexture(Material.ColorMap, true, FindAssetTexture, OutTextures)
            : TextureOf(Material.BaseColorImage),
        .NormalTexture = TextureOf(Material.NormalImage),
        .MetalRoughTexture = TextureOf(Material.MetalRoughImage),
        .OcclusionTexture = TextureOf(Material.OcclusionImage),
        .EmissiveTexture = TextureOf(Material.EmissiveImage),
        .CellColumns = static_cast<uint32>(FMath::Max(Material.CellColumns, 1)),
        .CellRows = static_cast<uint32>(FMath::Max(Material.CellRows, 1)),
        .LayerWeightsTexture = GetAssetTexture(Material.LayerWeights, false, FindAssetTexture, OutTextures),
        .LineColor = Material.LineColor.GetPacked(),
        .Square = Material.Square,
    };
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
        // Without an ORM image a layer reads white, so it is fully rough and, by a metalness of 0, not metal
        const FMaterialLayer& Layer = Material.Layers[Index];
        Materials.Add(FGpuMaterial{
            .Metallic = Layer.Orm.IsValid() ? 1.0f : 0.0f,
            .Roughness = 1.0f,
            .BaseColorTexture = GetAssetTexture(Layer.BaseColor, true, FindAssetTexture, Mesh.AssetTextures),
            .NormalTexture = GetAssetTexture(Layer.Normal, false, FindAssetTexture, Mesh.AssetTextures),
            .MetalRoughTexture = GetAssetTexture(Layer.Orm, false, FindAssetTexture, Mesh.AssetTextures),
            .Tiling = FMath::Max(Layer.Tiling, 0.001f),
        });
    }
    return Slot;
}
