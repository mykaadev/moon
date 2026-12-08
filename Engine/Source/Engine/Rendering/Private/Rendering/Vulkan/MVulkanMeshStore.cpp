#include "Rendering/Vulkan/MVulkanMeshStore.h"

#include "Images/Data/FImage.h"
#include "Meshes/MeshesTypes.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

#include <cstring>

// The vertices and indices a mesh page holds at least: 12 MB of positions, 36 MB of the rest of the vertices and 16 MB
// of indices
static constexpr uint64 MeshPageVertices = 1024 * 1024;
static constexpr uint64 MeshPageIndices = 4 * 1024 * 1024;

TResult<TUniquePtr<MVulkanMeshStore>> MVulkanMeshStore::Create(MVulkanDevice& InDevice)
{
    TUniquePtr<MVulkanMeshStore> Store(new MVulkanMeshStore(InDevice));

    // One fixed buffer of materials, its slots handed out in runs as meshes are placed
    TResult<TUniquePtr<FVulkanBuffer>> Materials =
        InDevice.CreateBuffer(static_cast<VkDeviceSize>(MaxMaterials) * sizeof(FGpuMaterial),
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Materials");
    if (Materials.IsError())
    {
        return Materials.GetError();
    }
    Store->MaterialBuffer = Materials.StealValue();
    const VmaVirtualBlockCreateInfo MaterialSlots{.size = MaxMaterials};
    if (vmaCreateVirtualBlock(&MaterialSlots, &Store->MaterialSpace) != VK_SUCCESS)
    {
        return MakeError("Cannot create the material buffer's records.");
    }
    return Store;
}

MVulkanMeshStore::MVulkanMeshStore(MVulkanDevice& InDevice) : Device(InDevice)
{
}

MVulkanMeshStore::~MVulkanMeshStore()
{
    // Space released lately goes back first, while the pages it lies in still exist
    vkDeviceWaitIdle(Device.GetDevice());
    Device.CollectGarbage(UINT64_MAX);
    for (TUniquePtr<FMeshPage>& Page : MeshPages)
    {
        DestroyMeshPage(*Page);
    }
    MeshPages.Clear();
    Device.ReleaseLater(MoveTemp(MaterialBuffer));
    if (MaterialSpace != VK_NULL_HANDLE)
    {
        vmaClearVirtualBlock(MaterialSpace);
        vmaDestroyVirtualBlock(MaterialSpace);
    }
}

TResult<FMeshRange> MVulkanMeshStore::AllocateMesh(TArrayView<const FMeshVertex> Vertices,
    TArrayView<const FMeshTangent> Tangents, TArrayView<const uint32> Indices, TArrayView<const FGpuMaterial> Materials)
{
    FMeshRange Range;
    TResult<void> Result = AllocateMaterials(Range, Materials.Num());
    if (Result.IsOk())
    {
        Result = AllocateMeshSpace(Range, Vertices.Num(), Indices.Num());
    }
    if (Result.IsOk())
    {
        Result = UploadMesh(Range, Vertices, Tangents, Indices, Materials);
    }
    if (Result.IsError())
    {
        FreeMesh(Range);
        return Result.GetError();
    }
    Range.Serial = NextMeshSerial++;
    return Range;
}

TResult<void> MVulkanMeshStore::AllocateMaterials(FMeshRange& Range, int32 Count)
{
    if (Count == 0)
    {
        return {};
    }
    const VmaVirtualAllocationCreateInfo Request{.size = static_cast<VkDeviceSize>(Count)};
    VkDeviceSize First = 0;
    if (vmaVirtualAllocate(MaterialSpace, &Request, &Range.Materials, &First) != VK_SUCCESS)
    {
        return MakeError(
            "The material buffer is full: {} more materials do not fit among {} slots, {} bytes of which are taken.",
            Count, MaxMaterials, GetMaterialBytes());
    }
    Range.FirstMaterial = static_cast<uint32>(First);
    return {};
}

TResult<void> MVulkanMeshStore::AllocateMeshSpace(FMeshRange& Range, int32 VertexCount, int32 IndexCount)
{
    const VmaVirtualAllocationCreateInfo VertexRequest{.size = static_cast<VkDeviceSize>(VertexCount)};
    const VmaVirtualAllocationCreateInfo IndexRequest{.size = static_cast<VkDeviceSize>(IndexCount)};
    const auto TryPage = [&](int32 Page)
    {
        FMeshPage& Candidate = *MeshPages[Page];
        VkDeviceSize FirstVertex = 0;
        VkDeviceSize FirstIndex = 0;
        if (vmaVirtualAllocate(Candidate.VertexSpace, &VertexRequest, &Range.Vertices, &FirstVertex) != VK_SUCCESS)
        {
            return false;
        }
        if (vmaVirtualAllocate(Candidate.IndexSpace, &IndexRequest, &Range.Indices, &FirstIndex) != VK_SUCCESS)
        {
            vmaVirtualFree(Candidate.VertexSpace, Range.Vertices);
            Range.Vertices = VK_NULL_HANDLE;
            return false;
        }
        Range.Page = Page;
        Range.FirstVertex = static_cast<uint32>(FirstVertex);
        Range.FirstIndex = static_cast<uint32>(FirstIndex);
        return true;
    };
    for (int32 Page = 0; Page < MeshPages.Num(); ++Page)
    {
        if (TryPage(Page))
        {
            return {};
        }
    }
    TResult<TUniquePtr<FMeshPage>> Created =
        CreateMeshPage(static_cast<uint64>(VertexCount), static_cast<uint64>(IndexCount));
    if (Created.IsError())
    {
        return Created.GetError();
    }
    MeshPages.Add(Created.StealValue());
    if (!TryPage(MeshPages.Num() - 1))
    {
        return MakeError("A new mesh page has no room for {} vertices.", VertexCount);
    }
    return {};
}

TResult<void> MVulkanMeshStore::UploadMesh(const FMeshRange& Range, TArrayView<const FMeshVertex> Vertices,
    TArrayView<const FMeshTangent> Tangents, TArrayView<const uint32> Indices, TArrayView<const FGpuMaterial> Materials)
{
    // One staging buffer holds the positions, then the rest of each vertex, then the indices, then the materials
    const VkDeviceSize PositionBytes = static_cast<VkDeviceSize>(Vertices.Num()) * sizeof(FVector);
    const VkDeviceSize AttributeBytes = static_cast<VkDeviceSize>(Vertices.Num()) * sizeof(FMeshAttributes);
    const VkDeviceSize IndexBytes = static_cast<VkDeviceSize>(Indices.Num()) * sizeof(uint32);
    const VkDeviceSize MaterialBytes = static_cast<VkDeviceSize>(Materials.Num()) * sizeof(FGpuMaterial);
    TResult<TUniquePtr<FVulkanBuffer>> Staging =
        Device.CreateStagingBuffer(PositionBytes + AttributeBytes + IndexBytes + MaterialBytes);
    if (Staging.IsError())
    {
        return Staging.GetError();
    }
    FVulkanBuffer& Copied = *Staging.GetValue();
    uint8* const Bytes = static_cast<uint8*>(Copied.Mapped);
    FVector* const Positions = reinterpret_cast<FVector*>(Bytes);
    FMeshAttributes* const Attributes = reinterpret_cast<FMeshAttributes*>(Bytes + PositionBytes);
    const bool bTangents = Tangents.Num() == Vertices.Num();
    for (int32 Index = 0; Index < Vertices.Num(); ++Index)
    {
        Positions[Index] = Vertices[Index].Position;
        Attributes[Index] = {.Normal = Vertices[Index].Normal, .TextureCoordinate = Vertices[Index].TextureCoordinate};
        if (bTangents)
        {
            Attributes[Index].Tangent = Tangents[Index].Direction;
            Attributes[Index].TangentSign = Tangents[Index].Sign;
        }
    }
    std::memcpy(Bytes + PositionBytes + AttributeBytes, Indices.GetData(), IndexBytes);
    if (MaterialBytes > 0)
    {
        std::memcpy(Bytes + PositionBytes + AttributeBytes + IndexBytes, Materials.GetData(), MaterialBytes);
    }
    Device.FlushBuffer(Copied);

    const FMeshPage& Page = *MeshPages[Range.Page];
    const TResult<void> Result = Device.SubmitNow(
        [&](VkCommandBuffer Commands)
    {
        const VkBufferCopy Regions[] = {
            {.srcOffset = 0, .dstOffset = Range.FirstVertex * sizeof(FVector), .size = PositionBytes},
            {.srcOffset = PositionBytes,
                .dstOffset = Range.FirstVertex * sizeof(FMeshAttributes),
                .size = AttributeBytes},
            {.srcOffset = PositionBytes + AttributeBytes,
                .dstOffset = Range.FirstIndex * sizeof(uint32),
                .size = IndexBytes},
            {.srcOffset = PositionBytes + AttributeBytes + IndexBytes,
                .dstOffset = Range.FirstMaterial * sizeof(FGpuMaterial),
                .size = MaterialBytes},
        };
        const VkBuffer Targets[] = {
            Page.Positions->Buffer, Page.Attributes->Buffer, Page.Indices->Buffer, MaterialBuffer->Buffer};
        for (int32 Region = 0; Region < 4; ++Region)
        {
            if (Regions[Region].size > 0)
            {
                vkCmdCopyBuffer(Commands, Copied.Buffer, Targets[Region], 1, &Regions[Region]);
            }
        }
    });
    Device.DestroyBuffer(Copied);
    return Result;
}

void MVulkanMeshStore::FreeMesh(const FMeshRange& Range)
{
    if (Range.Page >= 0)
    {
        vmaVirtualFree(MeshPages[Range.Page]->VertexSpace, Range.Vertices);
        vmaVirtualFree(MeshPages[Range.Page]->IndexSpace, Range.Indices);
    }
    if (Range.Materials != VK_NULL_HANDLE)
    {
        vmaVirtualFree(MaterialSpace, Range.Materials);
    }
}

void MVulkanMeshStore::ReleaseLater(const FMeshRange& Range)
{
    if (Range.Page >= 0 || Range.Materials != VK_NULL_HANDLE)
    {
        Device.ReleaseLater([this, Range]
        {
            FreeMesh(Range);
        });
    }
}

TResult<TUniquePtr<FMeshPage>> MVulkanMeshStore::CreateMeshPage(uint64 VertexCount, uint64 IndexCount)
{
    const uint64 Vertices = FMath::Max(MeshPageVertices, VertexCount);
    const uint64 Indices = FMath::Max(MeshPageIndices, IndexCount);
    TUniquePtr<FMeshPage> Page = MakeUnique<FMeshPage>();
    TResult<TUniquePtr<FVulkanBuffer>> Positions = Device.CreateBuffer(
        Vertices * sizeof(FVector), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, false, "Mesh page positions");
    TResult<TUniquePtr<FVulkanBuffer>> Attributes = Device.CreateBuffer(
        Vertices * sizeof(FMeshAttributes), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, false, "Mesh page attributes");
    TResult<TUniquePtr<FVulkanBuffer>> PageIndices =
        Device.CreateBuffer(Indices * sizeof(uint32), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, false, "Mesh page indices");
    Page->Positions = Positions.IsOk() ? Positions.StealValue() : nullptr;
    Page->Attributes = Attributes.IsOk() ? Attributes.StealValue() : nullptr;
    Page->Indices = PageIndices.IsOk() ? PageIndices.StealValue() : nullptr;
    const VmaVirtualBlockCreateInfo VertexSpace{.size = Vertices};
    const VmaVirtualBlockCreateInfo IndexSpace{.size = Indices};
    if (!Page->Positions.IsValid() || !Page->Attributes.IsValid() || !Page->Indices.IsValid()
        || vmaCreateVirtualBlock(&VertexSpace, &Page->VertexSpace) != VK_SUCCESS
        || vmaCreateVirtualBlock(&IndexSpace, &Page->IndexSpace) != VK_SUCCESS)
    {
        DestroyMeshPage(*Page);
        return MakeError("Cannot create a mesh page of {} vertices.", Vertices);
    }
    return Page;
}

void MVulkanMeshStore::DestroyMeshPage(FMeshPage& Page)
{
    Device.ReleaseLater(MoveTemp(Page.Positions));
    Device.ReleaseLater(MoveTemp(Page.Attributes));
    Device.ReleaseLater(MoveTemp(Page.Indices));
    for (VmaVirtualBlock* Space : {&Page.VertexSpace, &Page.IndexSpace})
    {
        if (*Space != VK_NULL_HANDLE)
        {
            vmaClearVirtualBlock(*Space);
            vmaDestroyVirtualBlock(*Space);
            *Space = VK_NULL_HANDLE;
        }
    }
}

uint64 MVulkanMeshStore::GetMaterialBytes() const
{
    VmaStatistics Statistics{};
    vmaGetVirtualBlockStatistics(MaterialSpace, &Statistics);
    return Statistics.allocationBytes * sizeof(FGpuMaterial);
}

TResult<void> MVulkanMeshStore::UploadTexture(FVulkanImage& Image, const FImage& Source, FStringView Name)
{
    if (const TResult<void> Uploaded = Device.UploadImage(Image, Source); Uploaded.IsError())
    {
        return Uploaded;
    }
    ResidentTextures.Add(Image.Serial, FResidentTexture{
                                           .Name = FString(Name),
                                           .Format = Source.Format,
                                           .bSrgb = Source.bSrgb,
                                           .Width = Source.Width,
                                           .Height = Source.Height,
                                           .MipCount = Source.MipCount,
                                           .Bytes = static_cast<int64>(Device.GetImageBytes(Image)),
                                       });
    return {};
}

void MVulkanMeshStore::ReleaseTexture(TUniquePtr<FVulkanImage> Image)
{
    if (Image.IsValid())
    {
        ResidentTextures.Remove(Image->Serial);
    }
    Device.ReleaseLater(MoveTemp(Image));
}
