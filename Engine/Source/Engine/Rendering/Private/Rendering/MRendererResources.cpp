#include "Rendering/MRenderer.h"

#include "Images/Data/FImage.h"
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
    ENGINE_RETURN_IF_ERROR(Created);
    TUniquePtr<FVulkanImage> GpuImage = Created.StealValue();
    if (const TResult<void> Uploaded = Store->UploadTexture(*GpuImage, Image, Name); Uploaded.IsError())
    {
        Device->ReleaseLater(MoveTemp(GpuImage));
        return MakeError("Cannot upload '{}': {}", Name, Uploaded.GetError().Message);
    }
    GpuImage->bSharpPixels = Image.bSharpPixels;
    Device->AddTexture(*GpuImage);
    return TUniquePtr<MTexture>(
        new MTexture(*Store, MoveTemp(GpuImage), FVector2(static_cast<float>(Image.Width), static_cast<float>(Image.Height))));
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
    // Every level of detail goes to GPU memory; culling picks one per view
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
    TUniquePtr<MStaticMesh> Mesh(new MStaticMesh(*Store));
    const TArray<uint32> ImageTextures = CreateImageTextures(Images, Name, *Mesh);
    ENGINE_RETURN_IF_ERROR(FStaticMeshes::Fill(*Mesh, Data, ImageTextures, FindAssetTexture, Name));
    return Mesh;
}

TResult<TUniquePtr<MMaterial>> MRenderer::CreateMaterial(
    const FMeshMaterial& Material, const FFindAssetTexture& FindAssetTexture)
{
    TArray<TSharedPtr<MTexture>> Textures;
    const TResult<FMeshRange> Range = Store->AllocateMaterial(FStaticMeshes::MakeMaterial(Material, {}, FindAssetTexture, Textures));
    ENGINE_RETURN_IF_ERROR(Range);
    return TUniquePtr<MMaterial>(new MMaterial(*Store, Range.GetValue(), MoveTemp(Textures)));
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
