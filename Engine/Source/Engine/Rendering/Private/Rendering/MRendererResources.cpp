#include "Rendering/MRenderer.h"

#include "Images/Data/FImage.h"
#include "Images/Library/FImages.h"
#include "Meshes/Data/FMeshData.h"
#include "Meshes/Library/FMeshes.h"
#include "Rendering/MStaticMesh.h"
#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"

static constexpr FLogCategory LogRendering{"Rendering"};

TResult<TUniquePtr<MTexture>> MRenderer::CreateTexture(const FImage& Image, FStringView Name)
{
    if (Image.Width <= 0 || Image.Height <= 0 || Image.MipCount < 1
        || Image.MipCount > FImages::GetMipCount(Image.Width, Image.Height)
        || Image.Pixels.Num() != FImages::GetByteCount(Image.Width, Image.Height, Image.MipCount, Image.Format))
    {
        return MakeError("The {} bytes of '{}' do not make a {}x{} {} image with {} sizes.", Image.Pixels.Num(), Name,
            Image.Width, Image.Height, FImages::GetFormatName(Image.Format), Image.MipCount);
    }
    const uint32 Largest = Device->GetMaxImageSize();
    if (static_cast<uint32>(Image.Width) > Largest || static_cast<uint32>(Image.Height) > Largest)
    {
        return MakeError("The image '{}' is {}x{} pixels; this GPU takes at most {}x{}. Make it smaller.", Name,
            Image.Width, Image.Height, Largest, Largest);
    }
    const VkFormat Format = MVulkanDevice::GetTextureFormat(Image.Format, Image.bSrgb);
    TResult<TUniquePtr<FVulkanImage>> Created =
        Device->CreateImage(static_cast<uint32>(Image.Width), static_cast<uint32>(Image.Height), Format,
            VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, Name, static_cast<uint32>(Image.MipCount));
    if (Created.IsError())
    {
        return Created.GetError();
    }
    TUniquePtr<FVulkanImage> GpuImage = Created.StealValue();
    if (const TResult<void> Uploaded = Device->UploadImage(*GpuImage, Image, Name); Uploaded.IsError())
    {
        Device->ReleaseLater(MoveTemp(GpuImage));
        return MakeError("Cannot upload '{}': {}", Name, Uploaded.GetError().Message);
    }
    Device->AddTexture(*GpuImage);
    return TUniquePtr<MTexture>(
        new MTexture(*Device, MoveTemp(GpuImage), {static_cast<float>(Image.Width), static_cast<float>(Image.Height)}));
}

TArray<FResidentTexture> MRenderer::GetResidentTextures() const
{
    TArray<FResidentTexture> Textures;
    for (const auto& [Serial, Texture] : Device->GetResidentTextures())
    {
        Textures.Add(Texture);
    }
    Textures.Sort([](const FResidentTexture& A, const FResidentTexture& B)
        { return A.Bytes != B.Bytes ? A.Bytes > B.Bytes : A.Name < B.Name; });
    return Textures;
}

TResult<TUniquePtr<MTexture>> MRenderer::CreateRenderTarget(FVector2 Size)
{
    const uint32 Width = static_cast<uint32>(FMath::Max(static_cast<int32>(Size.X), 1));
    const uint32 Height = static_cast<uint32>(FMath::Max(static_cast<int32>(Size.Y), 1));
    TResult<TUniquePtr<FVulkanImage>> Created = Device->CreateImage(Width, Height, MVulkanFrames::ColorFormat,
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, "Render target");
    if (Created.IsError())
    {
        return Created.GetError();
    }
    TUniquePtr<FVulkanImage> GpuImage = Created.StealValue();

    // Readable from the start, so the UI can show it before anything is drawn into it
    FVulkanImage& Image = *GpuImage;
    if (const TResult<void> Prepared = Device->SubmitNow(
            [&Image](VkCommandBuffer Commands)
            {
                const FGpuAccess Read[] = {{.Image = &Image, .Use = EGpuUse::ShaderRead}};
                FVulkanBarriers::Use(Commands, 0, Read);
            });
        Prepared.IsError())
    {
        Device->ReleaseLater(MoveTemp(GpuImage));
        return Prepared.GetError();
    }
    Device->AddTexture(Image);
    return TUniquePtr<MTexture>(
        new MTexture(*Device, MoveTemp(GpuImage), {static_cast<float>(Width), static_cast<float>(Height)}));
}

TResult<TUniquePtr<MStaticMesh>> MRenderer::CreateMesh(const FMeshData& Data, TArrayView<const FImage> Images,
    const TFunction<TSharedPtr<MTexture>(FAssetId, bool)>& FindAssetTexture, FStringView Name)
{
    // Every level of detail goes to GPU memory; culling picks one per view
    const int32 VertexCount = Data.Vertices.Num();
    const bool bInRange = !Data.Indices.ContainsByPredicate(
        [VertexCount](uint32 Index)
        { return Index >= static_cast<uint32>(VertexCount); });
    if (VertexCount == 0 || Data.Indices.IsEmpty() || !bInRange)
    {
        return MakeError("The mesh '{}' has no triangles.", Name);
    }
    TUniquePtr<MStaticMesh> Mesh(new MStaticMesh(*Device));
    const TArray<uint32> ImageTextures = CreateImageTextures(Images, Name, *Mesh);
    const TArray<int32> Levels = GetDrawnLevels(Data, Name, *Mesh);
    const TArray<FGpuMaterial> Materials = AddSections(Data, Levels, ImageTextures, FindAssetTexture, *Mesh);

    const TArrayView<const FMeshTangent> Tangents = Data.Tangents.Num() == Data.Vertices.Num()
        ? TArrayView<const FMeshTangent>(Data.Tangents)
        : TArrayView<const FMeshTangent>();
    TResult<FMeshRange> Range = Device->AllocateMesh(Data.Vertices, Tangents, Data.Indices, Materials);
    if (Range.IsError())
    {
        return MakeError("Cannot place the mesh '{}' in GPU memory: {}", Name, Range.GetError().Message);
    }
    Mesh->Range = MakeUnique<FMeshRange>(Range.GetValue());
    for (MStaticMesh::FSection& Section : Mesh->Sections)
    {
        Section.Material += Mesh->Range->FirstMaterial;
    }
    Mesh->Lights = Data.Lights;
    Mesh->BoundsMin = Data.BoundsMin;
    Mesh->BoundsMax = Data.BoundsMax;
    for (const FMeshPart& Part : Data.Parts)
    {
        Mesh->Parts.Add(
            {.Key = Data.Nodes.IsValidIndex(Part.Node) ? FMeshes::GetPartKey(Data.Nodes[Part.Node].Name) : 0,
                .BoundsMin = Part.BoundsMin,
                .BoundsMax = Part.BoundsMax});
    }
    return Mesh;
}

TArray<uint32> MRenderer::CreateImageTextures(TArrayView<const FImage> Images, FStringView Name, MStaticMesh& Mesh)
{
    // Each image once, as a texture its materials share
    TArray<uint32> ImageTextures;
    for (const FImage& Image : Images)
    {
        ImageTextures.Add(0);
        if (Image.Pixels.IsEmpty())
        {
            continue;
        }
        TResult<TUniquePtr<MTexture>> Texture =
            CreateTexture(Image, FString::Format("{} image {}", Name, ImageTextures.Num() - 1));
        if (Texture.IsError())
        {
            FLog::Warning(LogRendering, "{}", Texture.GetError().Message);
            continue;
        }
        ImageTextures.Last() = Texture.GetValue()->Image->TextureIndex;
        Mesh.Textures.Add(Texture.StealValue());
    }
    return ImageTextures;
}

TArray<int32> MRenderer::GetDrawnLevels(const FMeshData& Data, FStringView Name, MStaticMesh& Mesh)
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

TArray<FGpuMaterial> MRenderer::AddSections(const FMeshData& Data, const TArray<int32>& Levels,
    TArrayView<const uint32> ImageTextures, const TFunction<TSharedPtr<MTexture>(FAssetId, bool)>& FindAssetTexture,
    MStaticMesh& Mesh)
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

uint32 MRenderer::AddMaterial(const FMeshMaterial& Material, TArrayView<const uint32> ImageTextures,
    const TFunction<TSharedPtr<MTexture>(FAssetId, bool)>& FindAssetTexture, MStaticMesh& Mesh,
    TArray<FGpuMaterial>& Materials)
{
    const auto TextureOf = [ImageTextures](int32 Image)
    {
        return ImageTextures.IsValidIndex(Image) ? ImageTextures[Image] : 0u;
    };

    // Image assets are shared with every mesh that names them, and kept while the mesh lives
    const auto TextureOfAsset = [&FindAssetTexture, &Mesh](FAssetId Id, bool bSrgb)
    {
        const TSharedPtr<MTexture> Texture =
            Id.IsValid() && FindAssetTexture.IsSet() ? FindAssetTexture(Id, bSrgb) : TSharedPtr<MTexture>();
        if (!Texture.IsValid())
        {
            return 0u;
        }
        Mesh.AssetTextures.AddUnique(Texture);
        return Texture->Image->TextureIndex;
    };

    const int32 LayerCount = FMath::Min(Material.Layers.Num(), FMeshMaterial::MaxLayers);
    Materials.Add(FGpuMaterial{
        .BaseColor = {Material.BaseColor.R, Material.BaseColor.G, Material.BaseColor.B, Material.BaseColor.A},
        .Emissive = {Material.Emissive.R, Material.Emissive.G, Material.Emissive.B},
        .AlphaCutoff = Material.AlphaCutoff,
        .Metallic = Material.Metallic,
        .Roughness = Material.Roughness,
        .NormalScale = Material.NormalScale,
        .OcclusionStrength = Material.OcclusionStrength,
        .BaseColorTexture =
            Material.ColorMap.IsValid() ? TextureOfAsset(Material.ColorMap, true) : TextureOf(Material.BaseColorImage),
        .NormalTexture = TextureOf(Material.NormalImage),
        .MetalRoughTexture = TextureOf(Material.MetalRoughImage),
        .OcclusionTexture = TextureOf(Material.OcclusionImage),
        .EmissiveTexture = TextureOf(Material.EmissiveImage),
        .CellColumns = static_cast<uint32>(FMath::Max(Material.CellColumns, 1)),
        .CellRows = static_cast<uint32>(FMath::Max(Material.CellRows, 1)),
        .LayerCount = static_cast<uint32>(LayerCount),
        .LayerWeightsTexture = TextureOfAsset(Material.LayerWeights, false),
    });
    const uint32 Slot = static_cast<uint32>(Materials.Num() - 1);
    for (int32 Index = 0; Index < LayerCount; ++Index)
    {
        // Without an ORM image a layer reads white, so it is fully rough and, by a metalness of 0, not metal
        const FMaterialLayer& Layer = Material.Layers[Index];
        Materials.Add(FGpuMaterial{
            .Metallic = Layer.Orm.IsValid() ? 1.0f : 0.0f,
            .Roughness = 1.0f,
            .BaseColorTexture = TextureOfAsset(Layer.BaseColor, true),
            .NormalTexture = TextureOfAsset(Layer.Normal, false),
            .MetalRoughTexture = TextureOfAsset(Layer.Orm, false),
            .Tiling = FMath::Max(Layer.Tiling, 0.001f),
        });
    }
    return Slot;
}
