#include "Rendering/MRenderer.h"

#include "Meshes/Library/FMeshClusters.h"

#include "Images/Data/FImage.h"
#include "Images/Data/FImageArea.h"
#include "Images/Library/FImages.h"
#include "Meshes/Data/FMeshData.h"
#include "Rendering/Library/FStaticMeshes.h"
#include "Rendering/MMaterial.h"
#include "Rendering/MStaticMesh.h"
#include "Rendering/MTexture.h"
#include "Rendering/Vulkan/MVulkanAssetStore.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

static constexpr FLogCategory LogRendering = FLogCategory("Rendering");

TResult<TUniquePtr<FVulkanImage>> MRenderer::MakeTextureImage(
    const FImage& Image, bool bSrgb, int32 MipLevels, bool bChanges, FStringView Name)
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
    const VkImageUsageFlags Usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT
        | (bChanges ? static_cast<VkImageUsageFlags>(VK_IMAGE_USAGE_TRANSFER_SRC_BIT) : 0u);
    TResult<TUniquePtr<FVulkanImage>> Created =
        Device->CreateImage(static_cast<uint32>(Image.Width), static_cast<uint32>(Image.Height),
            MVulkanDevice::GetTextureFormat(Image.Format, bSrgb), Usage, Name, static_cast<uint32>(MipLevels));
    if (Created.IsOk())
    {
        Created.GetValue()->bSharpPixels = Image.bSharpPixels;
    }
    return Created;
}

TResult<TUniquePtr<MTexture>> MRenderer::CreateTexture(const FImage& Image, FStringView Name)
{
    TResult<TUniquePtr<FVulkanImage>> Created = MakeTextureImage(Image, Image.bSrgb, Image.MipCount, false, Name);
    ENGINE_RETURN_IF_ERROR(Created);
    TUniquePtr<FVulkanImage> GpuImage = Created.StealValue();
    if (const TResult<void> Uploaded = Store->UploadTexture(*GpuImage, Image, Name); Uploaded.IsError())
    {
        Device->ReleaseLater(MoveTemp(GpuImage));
        return MakeError("Cannot upload '{}': {}", Name, Uploaded.GetError().Message);
    }
    Device->AddTexture(*GpuImage);
    return TUniquePtr<MTexture>(
        new MTexture(*Store, MoveTemp(GpuImage), FVector2(static_cast<float>(Image.Width), static_cast<float>(Image.Height))));
}

TResult<TUniquePtr<MTexture>> MRenderer::CreateChangingTexture(
    const FImage& Image, bool bSrgb, bool bSmallerSizes, FStringView Name)
{
    if (Image.Format != EImageFormat::Rgba8 || Image.MipCount != 1)
    {
        return MakeError("The texture '{}' can only change when it is made of RGBA8 pixels of one size.", Name);
    }
    const int32 MipLevels = bSmallerSizes ? FImages::GetMipCount(Image.Width, Image.Height) : 1;
    TResult<TUniquePtr<FVulkanImage>> Created = MakeTextureImage(Image, bSrgb, MipLevels, true, Name);
    ENGINE_RETURN_IF_ERROR(Created);
    TUniquePtr<FVulkanImage> GpuImage = Created.StealValue();
    const FImageArea Whole(0, 0, Image.Width, Image.Height);
    if (const TResult<void> Copied = Device->ChangeImage(*GpuImage, Image, TArrayView<const FImageArea>(&Whole, 1));
        Copied.IsError())
    {
        Device->ReleaseLater(MoveTemp(GpuImage));
        return MakeError("Cannot upload '{}': {}", Name, Copied.GetError().Message);
    }
    Store->CountTexture(*GpuImage, Image.Format, bSrgb, Name);
    Device->AddTexture(*GpuImage);
    return TUniquePtr<MTexture>(
        new MTexture(*Store, MoveTemp(GpuImage), FVector2(static_cast<float>(Image.Width), static_cast<float>(Image.Height))));
}

TResult<void> MRenderer::ChangeTexture(MTexture& Texture, const FImage& Image, TArrayView<const FImageArea> Areas)
{
    if (Texture.GetSize() != FVector2(static_cast<float>(Image.Width), static_cast<float>(Image.Height))
        || Image.Format != EImageFormat::Rgba8)
    {
        return MakeError("A texture of {}x{} pixels does not take the pixels of a {}x{} {} image.", Texture.GetSize().X,
            Texture.GetSize().Y, Image.Width, Image.Height, FImages::GetFormatName(Image.Format));
    }
    return Device->ChangeImage(*Texture.Image, Image, Areas);
}

TArray<FResidentTexture> MRenderer::GetResidentTextures() const
{
    TArray<FResidentTexture> Textures;
    for (const auto& [Serial, Texture] : Store->GetResidentTextures())
    {
        Textures.Add(Texture);
    }
    Textures.Sort([](const FResidentTexture& A, const FResidentTexture& B)
    {
        return A.Bytes != B.Bytes ? A.Bytes > B.Bytes : A.Name < B.Name;
    });
    return Textures;
}

TResult<TUniquePtr<MTexture>> MRenderer::CreateRenderTarget(FVector2 Size)
{
    const uint32 Width = static_cast<uint32>(FMath::Max(static_cast<int32>(Size.X), 1));
    const uint32 Height = static_cast<uint32>(FMath::Max(static_cast<int32>(Size.Y), 1));
    TResult<TUniquePtr<FVulkanImage>> Created = Device->CreateImage(Width, Height, MVulkanFrames::ColorFormat,
        VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, "Render target");
    ENGINE_RETURN_IF_ERROR(Created);
    TUniquePtr<FVulkanImage> GpuImage = Created.StealValue();

    // Readable from the start, so the UI can show it before anything is drawn into it
    FVulkanImage& Image = *GpuImage;
    if (const TResult<void> Prepared = Device->SubmitNow(
            [&Image](VkCommandBuffer Commands)
    {
        FVulkanBarriers::Use(Commands, 0, FGpuAccess(Image, EGpuUse::ShaderRead));
    });
        Prepared.IsError())
    {
        Device->ReleaseLater(MoveTemp(GpuImage));
        return Prepared.GetError();
    }
    Device->AddTexture(Image);
    return TUniquePtr<MTexture>(
        new MTexture(*Store, MoveTemp(GpuImage), FVector2(static_cast<float>(Width), static_cast<float>(Height))));
}

bool MRenderer::FitRenderTarget(TUniquePtr<MTexture>& Texture, FVector2 Size)
{
    if (Texture.IsValid() && Texture->GetSize().X == Size.X && Texture->GetSize().Y == Size.Y)
    {
        return true;
    }
    TResult<TUniquePtr<MTexture>> Created = CreateRenderTarget(Size);
    if (Created.IsError())
    {
        return false;
    }
    Texture = Created.StealValue();
    return true;
}

TResult<TUniquePtr<MStaticMesh>> MRenderer::CreateMesh(const FMeshData& Data, TArrayView<const FImage> Images,
    const FFindAssetTexture& FindAssetTexture, FStringView Name)
{
    const int32 VertexCount = Data.Vertices.Num();
    const bool bInRange = !Data.Indices.ContainsByPredicate(
        [VertexCount](uint32 Index)
    {
        return Index >= static_cast<uint32>(VertexCount);
    });
    if (VertexCount == 0 || Data.Indices.IsEmpty() || !bInRange)
    {
        return MakeError("The mesh '{}' has no triangles.", Name);
    }

    // Everything draws in clusters. What was read or built on a worker is cut there already
    FMeshData Cut;
    if (Data.Clusters.IsEmpty())
    {
        ENGINE_TRACE_SCOPE("Renderer.CutMesh");
        Cut = Data;
        FMeshClusters::Cut(Cut);
    }
    const FMeshData& Clustered = Data.Clusters.IsEmpty() ? Cut : Data;
    TUniquePtr<MStaticMesh> Mesh(new MStaticMesh(*Store));
    const TArray<uint32> ImageTextures = CreateImageTextures(Images, Name, *Mesh);
    ENGINE_RETURN_IF_ERROR(FStaticMeshes::Fill(*Mesh, Clustered, ImageTextures, FindAssetTexture, Name));
    return Mesh;
}

TResult<TUniquePtr<MMaterial>> MRenderer::CreateMaterial(
    const FMeshMaterial& Material, const FFindAssetTexture& FindAssetTexture)
{
    TArray<TSharedPtr<MTexture>> Textures;
    const TResult<FMeshRange> Range = Store->AllocateMaterial(FStaticMeshes::MakeMaterial(Material, {}, FindAssetTexture, Textures));
    ENGINE_RETURN_IF_ERROR(Range);
    return TUniquePtr<MMaterial>(new MMaterial(*Store, Range.GetValue(), MoveTemp(Textures), Material.Kind, Material.Wind));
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
