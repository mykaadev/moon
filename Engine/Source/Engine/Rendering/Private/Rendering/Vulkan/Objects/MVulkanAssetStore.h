#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/RenderingTypes.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"

struct FGpuMaterial;
struct FGraphPipelines;

// Where one mesh's vertices and indices lie in the shared mesh pages
struct FMeshRange final
{
    /** The page of its vertices, or -1 for none */
    int32 Page = -1;

    /** The page of its indices: its own, or for a mesh that follows a pose that of the mesh at rest */
    int32 IndexPage = -1;

    /** A number no other placed mesh had, which names the mesh while its space may be reused */
    uint32 Serial = 0;

    /** Its first vertex and its first index in their pages */
    uint32 FirstVertex = 0;
    uint32 FirstIndex = 0;

    /** The pages' records of the space it takes; no indices for a mesh that follows a pose */
    VmaVirtualAllocation Vertices = VK_NULL_HANDLE;
    VmaVirtualAllocation Indices = VK_NULL_HANDLE;

    /** Its first material's slot in the material buffer */
    uint32 FirstMaterial = 0;

    /** The material buffer's record of its slots; null without materials */
    VmaVirtualAllocation Materials = VK_NULL_HANDLE;

    /** Where its clusters, their groups and their blocks are, as FGpuCluster, FGpuClusterGroup and FGpuClusterBlock;
     * zero when it always draws whole */
    VkDeviceAddress Clusters = 0;
    VkDeviceAddress ClusterGroups = 0;
    VkDeviceAddress ClusterBlocks = 0;

    /** Where the bones and weights of its corners are, as FMeshWeights; zero when it has no bones */
    VkDeviceAddress Weights = 0;

    /** For a mesh that follows a pose: where its corners' positions of the frame before are; else zero */
    VkDeviceAddress LastPositions = 0;
};

// What lit drawing reads of a vertex besides its position, in the mesh pages' second stream
struct FMeshAttributes final
{
    /** The direction the surface faces */
    FVector Normal;

    /** The direction in which the texture's U grows; zero for a mesh without tangents */
    FVector Tangent;

    /** 1 or -1: which way the texture's V runs from the normal and the tangent; zero without tangents */
    float TangentSign = 0.0f;

    /** The point of the texture */
    FVector2 TextureCoordinate;
};

// One page of mesh memory: every mesh in it draws from the same buffers, so one call draws many
struct FMeshPage final
{
    /** The vertices' positions, which every pass reads */
    TUniquePtr<FVulkanBuffer> Positions;

    /** The rest of each vertex, which only lit drawing reads */
    TUniquePtr<FVulkanBuffer> Attributes;

    /** For a page of meshes that follow poses, whose corners the GPU writes: the positions of the frame before; else null */
    TUniquePtr<FVulkanBuffer> LastPositions;

    /** Indices, each counted from its mesh's first vertex; null for meshes that follow poses, as they have those of others */
    TUniquePtr<FVulkanBuffer> Indices;

    /** Which vertices and which indices are taken */
    VmaVirtualBlock VertexSpace = VK_NULL_HANDLE;
    VmaVirtualBlock IndexSpace = VK_NULL_HANDLE;
};

// Where loaded meshes, materials and textures live on the GPU, in shared pages
class MVulkanAssetStore final
{
public: // Functions
    /** An empty store on InDevice, with its material buffer made */
    [[nodiscard]] static TResult<TUniquePtr<MVulkanAssetStore>> Create(MVulkanDevice& InDevice);

    /** Waits for the GPU, runs queued releases, then queues every page and the material buffer */
    ~MVulkanAssetStore();

    MVulkanAssetStore(const MVulkanAssetStore&) = delete;
    MVulkanAssetStore& operator=(const MVulkanAssetStore&) = delete;

    /** Places a mesh in GPU buffers with its Materials, and with the clusters and the weights of Whole, the same mesh,
     * when there are any; only on the device's thread */
    [[nodiscard]] TResult<FMeshRange> AllocateMesh(TArrayView<const struct FMeshVertex> Vertices,
        TArrayView<const struct FMeshTangent> Tangents, TArrayView<const uint32> Indices,
        TArrayView<const FGpuMaterial> Materials = {}, const struct FMeshData* Whole = nullptr);

    /** Places a copy of the mesh Rest whose CornerCount corners the GPU writes itself. It has Rest's triangles, clusters and
     * levels, so Rest has to stay as long; only on the device's thread */
    [[nodiscard]] TResult<FMeshRange> AllocatePosedMesh(const FMeshRange& Rest, int32 CornerCount);

    /** Places Material alone in the material buffer, with the Numbers of its graph after it; only on the thread that made the device */
    [[nodiscard]] TResult<FMeshRange> AllocateMaterial(const FGpuMaterial& Material, TArrayView<const float> Numbers = {});

    /** Keeps Pipelines, the shader of a material graph, and gives the number that materials name it by, from 1 on */
    [[nodiscard]] TResult<uint32> AddGraph(const FGraphPipelines& Pipelines);

    /** Destroys Pipelines, which no frame uses */
    void DestroyGraph(const FGraphPipelines& Pipelines) const;

    /** Destroys the shader Graph and frees its number once the frames that may use it have finished */
    void ReleaseGraphLater(uint32 Graph);

    /** The numbers of the shaders of material graphs that light solid surfaces, in no order. Glass is lit as it is drawn */
    [[nodiscard]] TArrayView<const uint32> GetSolidGraphs() const { return SolidGraphs; }

    /** The shader with the number Graph, which a material uses */
    [[nodiscard]] const FGraphPipelines& GetGraph(uint32 Graph) const;

    /** Gives Range's space and material slots back once the frames that may use them have finished */
    void ReleaseLater(const FMeshRange& Range);

    /** The mesh page Index */
    [[nodiscard]] const FMeshPage& GetMeshPage(int32 Index) const { return *MeshPages[Index]; }

    /** How many mesh pages there are */
    [[nodiscard]] int32 GetMeshPageCount() const { return MeshPages.Num(); }

    /** The buffer every placed mesh's materials lie in, which the mesh shader reads by slot */
    [[nodiscard]] const FVulkanBuffer& GetMaterialBuffer() const { return *MaterialBuffer; }

    /** The bytes of the material buffer that placed meshes take */
    [[nodiscard]] uint64 GetMaterialBytes() const;

    /** How many materials the material buffer holds */
    static constexpr uint32 MaxMaterials = 16384;

    /** Copies Source into Image for shaders and counts it as texture Name; waits for the GPU */
    TResult<void> UploadTexture(FVulkanImage& Image, const struct FImage& Source, FStringView Name);

    /** Counts Image, which holds Format, as texture Name */
    void CountTexture(const FVulkanImage& Image, EImageFormat Format, bool bSrgb, FStringView Name);

    /** Releases Image and takes it off the textures once the frames using it end */
    void ReleaseTexture(TUniquePtr<FVulkanImage> Image);

    /** The textures in GPU memory, by image serial */
    [[nodiscard]] const TMap<uint64, FResidentTexture>& GetResidentTextures() const { return ResidentTextures; }

private:
    /** An empty store on InDevice */
    explicit MVulkanAssetStore(MVulkanDevice& InDevice);

    /** Reserves Count slots in the material buffer for Range; fails when full */
    TResult<void> AllocateMaterials(FMeshRange& Range, int32 Count);

    /** Places Range's vertices and indices in the first mesh page with room, made when none has. Without indices it is a page
     * of meshes that follow poses */
    TResult<void> AllocateMeshSpace(FMeshRange& Range, int32 VertexCount, int32 IndexCount);

    /** Copies a mesh's data to where Range places it; waits for the GPU */
    TResult<void> UploadMesh(const FMeshRange& Range, TArrayView<const struct FMeshVertex> Vertices,
        TArrayView<const struct FMeshTangent> Tangents, TArrayView<const uint32> Indices,
        TArrayView<const FGpuMaterial> Materials);

    /** Places the clusters of Data, the mesh at Range, their groups and their blocks in a buffer; waits for the GPU */
    TResult<void> UploadClusters(FMeshRange& Range, const struct FMeshData& Data);

    /** Places the bones and weights of the corners of Data, the mesh at Range, in a buffer */
    TResult<void> UploadWeights(FMeshRange& Range, const struct FMeshData& Data);

    /** Gives Range's space and material slots back now */
    void FreeMesh(const FMeshRange& Range);

    /** A new mesh page with room for at least VertexCount vertices and IndexCount indices; for poses without indices */
    TResult<TUniquePtr<FMeshPage>> CreateMeshPage(uint64 VertexCount, uint64 IndexCount);

    /** Releases Page's buffers once the GPU is done with them, and its records of the space taken now */
    void DestroyMeshPage(FMeshPage& Page);

    /** Records of Size places, all free; null when there is no memory for them */
    [[nodiscard]] static VmaVirtualBlock MakeSpace(uint64 Size);

    /** Takes Count side-by-side places of Space; false when no such run is free */
    [[nodiscard]] static bool TakeSpace(
        VmaVirtualBlock Space, int32 Count, VmaVirtualAllocation& OutRecord, uint32& OutFirst);

private: // Variables
    /** The GPU the store's buffers live on */
    MVulkanDevice& Device;

    /** The mesh pages, made as meshes need them */
    TArray<TUniquePtr<FMeshPage>> MeshPages;

    /** The serial the next placed mesh gets */
    uint32 NextMeshSerial = 1;

    /** The clusters of the meshes that have some, by the mesh's serial */
    TMap<uint32, TUniquePtr<FVulkanBuffer>> ClusterBuffers;

    /** The bones and weights of the meshes that have some, by the mesh's serial */
    TMap<uint32, TUniquePtr<FVulkanBuffer>> WeightBuffers;

    /** Every placed mesh's materials, and which of its slots are taken */
    TUniquePtr<FVulkanBuffer> MaterialBuffer;
    VmaVirtualBlock MaterialSpace = VK_NULL_HANDLE;

    /** The shaders of material graphs, by their number less one; null for a free number */
    TArray<TUniquePtr<FGraphPipelines>> GraphPipelines;

    /** The numbers of those that materials may still get */
    TArray<uint32> SolidGraphs;

    /** The textures in GPU memory, by image serial */
    TMap<uint64, FResidentTexture> ResidentTextures;
};
