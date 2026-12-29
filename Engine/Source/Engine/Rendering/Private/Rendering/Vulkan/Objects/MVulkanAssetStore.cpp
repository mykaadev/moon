#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"

#include "Assets/Images/Types/FImage.h"
#include "Assets/Meshes/Libraries/LMeshDetailLibrary.h"
#include "Assets/Meshes/Types/FMeshCluster.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Assets/Meshes/Types/MeshesTypes.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include <cstring>

// The least a mesh page holds: 1 Mi vertices and 4 Mi indices
static constexpr uint64 MeshPageVertices = 1024 * 1024;
static constexpr uint64 MeshPageIndices = 4 * 1024 * 1024;

TResult<TUniquePtr<MVulkanAssetStore>> MVulkanAssetStore::Create(MVulkanDevice& InDevice)
{
    TUniquePtr<MVulkanAssetStore> Store(new MVulkanAssetStore(InDevice));

    // One fixed buffer of materials, its slots handed out in runs as meshes are placed
    TResult<TUniquePtr<FVulkanBuffer>> Materials =
        InDevice.CreateBuffer(static_cast<VkDeviceSize>(MaxMaterials) * sizeof(FGpuMaterial),
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Materials");
    ENGINE_RETURN_IF_ERROR(Materials);
    Store->MaterialBuffer = Materials.StealValue();
    Store->MaterialSpace = MakeSpace(MaxMaterials);
    if (Store->MaterialSpace == VK_NULL_HANDLE)
    {
        return MakeError("Cannot create the material buffer's records.");
    }
    return Store;
}

MVulkanAssetStore::MVulkanAssetStore(MVulkanDevice& InDevice) : Device(InDevice)
{
}

MVulkanAssetStore::~MVulkanAssetStore()
{
    // Space released lately goes back first, while the pages it lies in still exist
    vkDeviceWaitIdle(Device.GetDevice());
    Device.CollectGarbage(UINT64_MAX);
    for (TMap<uint32, TUniquePtr<FVulkanBuffer>>* const Buffers : {&ClusterBuffers, &WeightBuffers})
    {
        for (auto& [Serial, Held] : *Buffers)
        {
            Device.ReleaseLater(MoveTemp(Held));
        }
        Buffers->Clear();
    }
    Device.ReleaseLater(MoveTemp(MaterialBuffer));
    if (MaterialSpace != VK_NULL_HANDLE)
    {
        vmaClearVirtualBlock(MaterialSpace);
        vmaDestroyVirtualBlock(MaterialSpace);
    }
}

TResult<TSharedPtr<const FMeshRange>> MVulkanAssetStore::AllocateMesh(
    const FMeshData& Data, TArrayView<const FMeshClusterBlock> Blocks, uint64 Shape)
{
    if (const TWeakPtr<const FMeshRange>* const Placed = Shapes.Find(Shape))
    {
        return Placed->Pin();
    }
    FMeshRange Range;
    Range.Serial = NextSerial++;
    Range.Shape = Shape;
    TResult<void> Result = AllocateMeshSpace(Range, Data.Vertices.Num(), Data.Indices.Num());
    if (Result.IsOk())
    {
        Result = UploadMesh(Range, Data);
    }
    if (Result.IsOk() && !Data.Clusters.IsEmpty())
    {
        Result = UploadClusters(Range, Data, Blocks);
    }
    if (Result.IsOk() && !Data.Weights.IsEmpty() && !Data.Bones.IsEmpty())
    {
        Result = UploadWeights(Range, Data);
    }
    if (Result.IsError())
    {
        FreeLater(Range);
        return Result.GetError();
    }
    const TSharedPtr<const FMeshRange> Placed = MakeShared<const FMeshRange>(Range);
    if (Shape != 0)
    {
        Shapes.Add(Shape, TWeakPtr<const FMeshRange>(Placed));
    }
    return Placed;
}

TResult<TSharedPtr<const FMeshRange>> MVulkanAssetStore::AllocatePosedMesh(const FMeshRange& Rest, int32 CornerCount)
{
    FMeshRange Range;
    Range.Serial = NextSerial++;
    ENGINE_RETURN_IF_ERROR(AllocateMeshSpace(Range, CornerCount, 0));
    Range.IndexPage = Rest.IndexPage;
    Range.FirstIndex = Rest.FirstIndex;
    Range.Clusters = Rest.Clusters;
    Range.ClusterGroups = Rest.ClusterGroups;
    Range.ClusterBlocks = Rest.ClusterBlocks;
    Range.LastPositions = MeshPages[Range.Page]->LastPositions->Address + Range.FirstVertex * sizeof(FVector);
    return TSharedPtr<const FMeshRange>(MakeShared<const FMeshRange>(Range));
}

TResult<uint32> MVulkanAssetStore::AddGraph(const FGraphPipelines& Pipelines)
{
    int32 Free = GraphPipelines.IndexOfByPredicate([](const TUniquePtr<FGraphPipelines>& Each) { return !Each.IsValid(); });
    if (Free == IndexNone)
    {
        // The number 0 stands for no graph
        Free = GraphPipelines.Num();
        if (static_cast<uint32>(Free) + 1 >= FGraphPixels::MaxGraphs)
        {
            return MakeError("There are {} material graphs in use, and no more fit.", Free);
        }
        GraphPipelines.Emplace();
    }
    GraphPipelines[Free] = MakeUnique<FGraphPipelines>(Pipelines);
    if (Pipelines.Handles[static_cast<int32>(EGraphPipeline::Lit)] != VK_NULL_HANDLE)
    {
        SolidGraphs.Add(static_cast<uint32>(Free) + 1);
    }
    return static_cast<uint32>(Free) + 1;
}

void MVulkanAssetStore::DestroyGraph(const FGraphPipelines& Pipelines) const
{
    for (const VkPipeline Handle : Pipelines.Handles)
    {
        vkDestroyPipeline(Device.GetDevice(), Handle, nullptr);
    }
}

void MVulkanAssetStore::ReleaseGraphLater(uint32 Graph)
{
    SolidGraphs.Remove(Graph);
    Device.ReleaseLater([this, Graph]
    {
        TUniquePtr<FGraphPipelines>& Pipelines = GraphPipelines[static_cast<int32>(Graph) - 1];
        DestroyGraph(*Pipelines);
        Pipelines.Reset();
    });
}

const FGraphPipelines& MVulkanAssetStore::GetGraph(uint32 Graph) const
{
    return *GraphPipelines[static_cast<int32>(Graph) - 1];
}

TResult<FMaterialRange> MVulkanAssetStore::AllocateMaterials(TArrayView<const FGpuMaterial> Materials)
{
    FMaterialRange Range;
    if (Materials.IsEmpty())
    {
        return Range;
    }
    Range.Serial = NextSerial++;
    if (!TakeSpace(MaterialSpace, Materials.Num(), Range.Materials, Range.FirstMaterial))
    {
        return MakeError(
            "The material buffer is full: {} more materials do not fit among {} slots, {} bytes of which are taken.",
            Materials.Num(), MaxMaterials, GetMaterialBytes());
    }
    const TArrayView<const uint8> Bytes(reinterpret_cast<const uint8*>(Materials.GetData()),
        Materials.Num() * static_cast<int32>(sizeof(FGpuMaterial)));
    const FVulkanCopy Copy = FVulkanCopy(MaterialBuffer->Buffer, Range.FirstMaterial * sizeof(FGpuMaterial),
        static_cast<VkDeviceSize>(Bytes.Num()));
    if (const TResult<void> Uploaded = Device.UploadLater(Range.Serial, Bytes, TArrayView<const FVulkanCopy>(&Copy, 1));
        Uploaded.IsError())
    {
        ReleaseLater(Range);
        return Uploaded.GetError();
    }
    return Range;
}

TResult<void> MVulkanAssetStore::AllocateMeshSpace(FMeshRange& Range, int32 VertexCount, int32 IndexCount)
{
    const auto TryPage = [this, &Range, VertexCount, IndexCount](int32 Page)
    {
        const FMeshPage& Candidate = *MeshPages[Page];
        if (Candidate.Indices.IsValid() != (IndexCount > 0) || !TakeSpace(Candidate.VertexSpace, VertexCount, Range.Vertices, Range.FirstVertex))
        {
            return false;
        }
        if (IndexCount > 0 && !TakeSpace(Candidate.IndexSpace, IndexCount, Range.Indices, Range.FirstIndex))
        {
            vmaVirtualFree(Candidate.VertexSpace, Range.Vertices);
            Range.Vertices = VK_NULL_HANDLE;
            return false;
        }
        Range.Page = Page;
        Range.IndexPage = Page;
        return true;
    };
    int32 Place = MeshPages.Num();
    for (int32 Page = 0; Page < MeshPages.Num(); ++Page)
    {
        if (!MeshPages[Page].IsValid())
        {
            Place = Page;
        }
        else if (TryPage(Page))
        {
            return {};
        }
    }
    TResult<TUniquePtr<FMeshPage>> Created =
        CreateMeshPage(static_cast<uint64>(VertexCount), static_cast<uint64>(IndexCount));
    ENGINE_RETURN_IF_ERROR(Created);
    MeshPages.SetNum(LMathLibrary::Max(MeshPages.Num(), Place + 1));
    MeshPages[Place] = Created.StealValue();
    if (!TryPage(Place))
    {
        return MakeError("A new mesh page has no room for {} vertices.", VertexCount);
    }
    return {};
}

TResult<void> MVulkanAssetStore::UploadMesh(const FMeshRange& Range, const FMeshData& Data)
{
    // One upload holds positions, vertex attributes, then indices
    const VkDeviceSize PositionBytes = static_cast<VkDeviceSize>(Data.Vertices.Num()) * sizeof(FVector);
    const VkDeviceSize AttributeBytes = static_cast<VkDeviceSize>(Data.Vertices.Num()) * sizeof(FMeshAttributes);
    const VkDeviceSize IndexBytes = static_cast<VkDeviceSize>(Data.Indices.Num()) * sizeof(uint32);
    const FMeshPage& Page = *MeshPages[Range.Page];
    const FVulkanCopy Copies[] = {
        FVulkanCopy(Page.Positions->Buffer, Range.FirstVertex * sizeof(FVector), PositionBytes),
        FVulkanCopy(Page.Attributes->Buffer, Range.FirstVertex * sizeof(FMeshAttributes), AttributeBytes),
        FVulkanCopy(Page.Indices->Buffer, Range.FirstIndex * sizeof(uint32), IndexBytes),
    };
    return Device.UploadLater(Range.Serial, PositionBytes + AttributeBytes + IndexBytes, Copies, [&](uint8* Bytes)
    {
        FVector* const Positions = reinterpret_cast<FVector*>(Bytes);
        FMeshAttributes* const Attributes = reinterpret_cast<FMeshAttributes*>(Bytes + PositionBytes);
        const bool bTangents = Data.Tangents.Num() == Data.Vertices.Num();
        for (int32 Index = 0; Index < Data.Vertices.Num(); ++Index)
        {
            const FMeshVertex& Vertex = Data.Vertices[Index];
            FMeshAttributes Written;
            Written.Normal = Vertex.Normal;
            Written.TextureCoordinate = Vertex.TextureCoordinate;
            if (bTangents)
            {
                Written.Tangent = Data.Tangents[Index].Direction;
                Written.TangentSign = Data.Tangents[Index].Sign;
            }
            Positions[Index] = Vertex.Position;
            Attributes[Index] = Written;
        }
        std::memcpy(Bytes + PositionBytes + AttributeBytes, Data.Indices.GetData(), IndexBytes);
    });
}

TResult<void> MVulkanAssetStore::UploadClusters(
    FMeshRange& Range, const FMeshData& Data, TArrayView<const FMeshClusterBlock> Blocks)
{
    const TArray<FMeshCluster>& Clusters = Data.Clusters;
    const TArray<FMeshClusterGroup>& Groups = Data.ClusterGroups;

    // The shaders count clusters and groups within their section, those of a section lie in a row
    TMap<int32, int32> FirstClusters;
    TMap<int32, int32> FirstGroups;
    for (int32 Index = Clusters.Num() - 1; Index >= 0; --Index)
    {
        FirstClusters.FindOrAdd(Clusters[Index].Section) = Index;
    }
    for (int32 Index = Groups.Num() - 1; Index >= 0; --Index)
    {
        FirstGroups.FindOrAdd(Groups[Index].Section) = Index;
    }
    TArray<FGpuCluster> Records;
    TArray<FGpuClusterGroup> GroupRecords;
    Records.Reserve(Clusters.Num());
    GroupRecords.Reserve(Groups.Num());
    const TArray<float> LaterErrors = LMeshDetailLibrary::GetLaterErrors(Data);
    const TArray<int32> MostShown = LMeshDetailLibrary::GetMostShown(Data);
    for (int32 Index = 0; Index < Groups.Num(); ++Index)
    {
        const FMeshClusterGroup& Group = Groups[Index];
        FGpuClusterGroup Record;
        Record.Center = Group.Center;
        Record.Radius = Group.Radius;
        Record.Error = Group.Error;
        Record.FirstCluster = static_cast<uint32>(Group.FirstCluster - FirstClusters.FindChecked(Group.Section));
        Record.LaterError = LaterErrors[Index];
        Record.LevelAndShown = static_cast<uint32>(MostShown[Index]) << 8;
        GroupRecords.Add(Record);
    }
    for (const FMeshCluster& Cluster : Clusters)
    {
        FGpuCluster Record;
        Record.Center = Cluster.Center;
        Record.Radius = Cluster.Radius;
        Record.ConeAxis = Cluster.ConeAxis;
        Record.ConeCutoff = Cluster.ConeCutoff;
        Record.FirstIndex = Range.FirstIndex + static_cast<uint32>(Cluster.FirstTriangle) * 3;
        Record.IndexCount = static_cast<uint32>(Cluster.TriangleCount) * 3;
        const int32* const FirstGroup = FirstGroups.Find(Cluster.Section);
        if (Cluster.Group != -1 && FirstGroup != nullptr)
        {
            Record.Group = static_cast<uint32>(Cluster.Group - *FirstGroup);
            const uint32 Shown = GroupRecords[Cluster.Group].LevelAndShown & ~0xFFu;
            GroupRecords[Cluster.Group].LevelAndShown = Shown | static_cast<uint32>(LMathLibrary::Min(Cluster.Level, 255));
        }
        if (Cluster.Parent != -1 && FirstGroup != nullptr)
        {
            Record.Parent = static_cast<uint32>(Cluster.Parent - *FirstGroup);
        }
        Records.Add(Record);
    }
    TArray<FGpuClusterBlock> BlockRecords;
    BlockRecords.Reserve(Blocks.Num());
    for (const FMeshClusterBlock& Block : Blocks)
    {
        FGpuClusterBlock Record;
        Record.Center = Block.Center;
        Record.Radius = Block.Radius;
        Record.DetailCenter = Block.DetailCenter;
        Record.DetailRadius = Block.DetailRadius;
        Record.MostError = Block.MostError;
        Record.LeastError = Block.LeastError;
        BlockRecords.Add(Record);
    }
    const uint64 ClusterBytes = static_cast<uint64>(Records.Num()) * sizeof(FGpuCluster);
    const uint64 GroupBytes = static_cast<uint64>(GroupRecords.Num()) * sizeof(FGpuClusterGroup);
    const uint64 BlockBytes = static_cast<uint64>(BlockRecords.Num()) * sizeof(FGpuClusterBlock);
    TResult<TUniquePtr<FVulkanBuffer>> Buffer = Device.CreateBuffer(
        ClusterBytes + GroupBytes + BlockBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Mesh clusters");
    ENGINE_RETURN_IF_ERROR(Buffer);
    const FVulkanBuffer& Made = *ClusterBuffers.Add(Range.Serial, Buffer.StealValue());
    Range.Clusters = Made.Address;
    Range.ClusterGroups = Made.Address + ClusterBytes;
    Range.ClusterBlocks = Range.ClusterGroups + GroupBytes;
    const FVulkanCopy Copy = FVulkanCopy(Made.Buffer, 0, ClusterBytes + GroupBytes + BlockBytes);
    return Device.UploadLater(Range.Serial, Copy.Size, TArrayView<const FVulkanCopy>(&Copy, 1), [&](uint8* Bytes)
    {
        std::memcpy(Bytes, Records.GetData(), ClusterBytes);
        if (GroupBytes > 0)
        {
            std::memcpy(Bytes + ClusterBytes, GroupRecords.GetData(), GroupBytes);
        }
        std::memcpy(Bytes + ClusterBytes + GroupBytes, BlockRecords.GetData(), BlockBytes);
    });
}

TResult<void> MVulkanAssetStore::UploadWeights(FMeshRange& Range, const FMeshData& Data)
{
    const TArrayView<const uint8> Bytes(reinterpret_cast<const uint8*>(Data.Weights.GetData()),
        Data.Weights.Num() * static_cast<int32>(sizeof(FMeshWeights)));
    TResult<TUniquePtr<FVulkanBuffer>> Buffer = Device.CreateBuffer(
        static_cast<VkDeviceSize>(Bytes.Num()), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Mesh weights");
    ENGINE_RETURN_IF_ERROR(Buffer);
    TUniquePtr<FVulkanBuffer> Made = Buffer.StealValue();
    const FVulkanCopy Copy = FVulkanCopy(Made->Buffer, 0, static_cast<VkDeviceSize>(Bytes.Num()));
    ENGINE_RETURN_IF_ERROR(Device.UploadLater(Range.Serial, Bytes, TArrayView<const FVulkanCopy>(&Copy, 1)));
    Range.Weights = Made->Address;
    WeightBuffers.Add(Range.Serial, MoveTemp(Made));
    return {};
}

void MVulkanAssetStore::ReleaseLater(TSharedPtr<const FMeshRange> Range)
{
    if (Range.GetOwnerCount() > 1)
    {
        return;
    }
    Shapes.Remove(Range->Shape);
    FreeLater(*Range);
}

void MVulkanAssetStore::FreeLater(const FMeshRange& Range)
{
    Device.DropCopies(Range.Serial);
    for (TMap<uint32, TUniquePtr<FVulkanBuffer>>* const Buffers : {&ClusterBuffers, &WeightBuffers})
    {
        if (TUniquePtr<FVulkanBuffer>* const Held = Buffers->Find(Range.Serial))
        {
            Device.ReleaseLater(MoveTemp(*Held));
            Buffers->Remove(Range.Serial);
        }
    }
    if (Range.Page >= 0)
    {
        Device.ReleaseLater([this, Range]
        {
            // The last mesh takes its page along; the others keep their numbers, by which their meshes know them
            TUniquePtr<FMeshPage>& Page = MeshPages[Range.Page];
            vmaVirtualFree(Page->VertexSpace, Range.Vertices);
            if (Range.Indices != VK_NULL_HANDLE)
            {
                vmaVirtualFree(Page->IndexSpace, Range.Indices);
            }
            if (vmaIsVirtualBlockEmpty(Page->VertexSpace))
            {
                DestroyMeshPage(*Page);
                Page.Reset();
            }
        });
    }
}

void MVulkanAssetStore::ReleaseLater(const FMaterialRange& Range)
{
    Device.DropCopies(Range.Serial);
    if (Range.Materials != VK_NULL_HANDLE)
    {
        Device.ReleaseLater([this, Range]
        {
            vmaVirtualFree(MaterialSpace, Range.Materials);
        });
    }
}

TResult<TUniquePtr<FMeshPage>> MVulkanAssetStore::CreateMeshPage(uint64 VertexCount, uint64 IndexCount)
{
    const uint64 Vertices = LMathLibrary::Max(MeshPageVertices, VertexCount);
    const uint64 Indices = IndexCount > 0 ? LMathLibrary::Max(MeshPageIndices, IndexCount) : 0;
    TUniquePtr<FMeshPage> Page = MakeUnique<FMeshPage>();

    // The corners of meshes that follow a pose are written by a shader
    static constexpr VkBufferUsageFlags Corners = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    TResult<TUniquePtr<FVulkanBuffer>> Positions = Device.CreateBuffer(
        Vertices * sizeof(FVector), Corners, false, "Mesh page positions");
    TResult<TUniquePtr<FVulkanBuffer>> Attributes = Device.CreateBuffer(
        Vertices * sizeof(FMeshAttributes), Corners, false, "Mesh page attributes");
    TResult<TUniquePtr<FVulkanBuffer>> Rest = Indices > 0
        ? Device.CreateBuffer(Indices * sizeof(uint32), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, false, "Mesh page indices")
        : Device.CreateBuffer(Vertices * sizeof(FVector), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Mesh page last positions");
    Page->Positions = Positions.IsOk() ? Positions.StealValue() : nullptr;
    Page->Attributes = Attributes.IsOk() ? Attributes.StealValue() : nullptr;
    (Indices > 0 ? Page->Indices : Page->LastPositions) = Rest.IsOk() ? Rest.StealValue() : nullptr;
    Page->VertexSpace = MakeSpace(Vertices);
    Page->IndexSpace = Indices > 0 ? MakeSpace(Indices) : VK_NULL_HANDLE;
    if (!Page->Positions.IsValid() || !Page->Attributes.IsValid() || (!Page->Indices.IsValid() && !Page->LastPositions.IsValid())
        || Page->VertexSpace == VK_NULL_HANDLE || (Indices > 0 && Page->IndexSpace == VK_NULL_HANDLE))
    {
        DestroyMeshPage(*Page);
        return MakeError("Cannot create a mesh page of {} vertices.", Vertices);
    }
    return Page;
}

void MVulkanAssetStore::DestroyMeshPage(FMeshPage& Page)
{
    Device.ReleaseLater(MoveTemp(Page.Positions));
    Device.ReleaseLater(MoveTemp(Page.Attributes));
    Device.ReleaseLater(MoveTemp(Page.LastPositions));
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

VmaVirtualBlock MVulkanAssetStore::MakeSpace(uint64 Size)
{
    VmaVirtualBlockCreateInfo SpaceInfo;
    SpaceInfo.size = Size;
    VmaVirtualBlock Space = VK_NULL_HANDLE;
    const VkResult Result = vmaCreateVirtualBlock(&SpaceInfo, &Space);
    return Result == VK_SUCCESS ? Space : VK_NULL_HANDLE;
}

bool MVulkanAssetStore::TakeSpace(
    VmaVirtualBlock Space, int32 Count, VmaVirtualAllocation& OutRecord, uint32& OutFirst)
{
    VmaVirtualAllocationCreateInfo Request;
    Request.size = static_cast<VkDeviceSize>(Count);
    VkDeviceSize First = 0;
    if (vmaVirtualAllocate(Space, &Request, &OutRecord, &First) != VK_SUCCESS)
    {
        return false;
    }
    OutFirst = static_cast<uint32>(First);
    return true;
}

uint64 MVulkanAssetStore::GetMaterialBytes() const
{
    VmaStatistics Statistics;
    vmaGetVirtualBlockStatistics(MaterialSpace, &Statistics);
    return Statistics.allocationBytes * sizeof(FGpuMaterial);
}

TResult<void> MVulkanAssetStore::UploadTexture(FVulkanImage& Image, const FImage& Source, FStringView Name)
{
    ENGINE_RETURN_IF_ERROR(Device.UploadImage(Image, Source));
    CountTexture(Image, Source.Format, Source.bSrgb, Name);
    return {};
}

void MVulkanAssetStore::CountTexture(const FVulkanImage& Image, EImageFormat Format, bool bSrgb, FStringView Name)
{
    FResidentTexture Resident;
    Resident.Name = FString(Name);
    Resident.Format = Format;
    Resident.bSrgb = bSrgb;
    Resident.Width = static_cast<int32>(Image.Extent.width);
    Resident.Height = static_cast<int32>(Image.Extent.height);
    Resident.MipCount = static_cast<int32>(Image.MipLevels);
    Resident.Bytes = static_cast<int64>(Device.GetImageBytes(Image));
    ResidentTextures.Add(Image.Serial, MoveTemp(Resident));
}

void MVulkanAssetStore::ReleaseTexture(TUniquePtr<FVulkanImage> Image)
{
    if (!Image.IsValid())
    {
        return;
    }
    const uint64 Serial = Image->Serial;
    Device.ReleaseLater(MoveTemp(Image));
    Device.ReleaseLater([this, Serial]
    {
        ResidentTextures.Remove(Serial);
    });
}
