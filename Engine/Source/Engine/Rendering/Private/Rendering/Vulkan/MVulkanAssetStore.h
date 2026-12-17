#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"
#include "Rendering/Vulkan/MVulkanDevice.h"

struct FGpuMaterial;

// Where one mesh's vertices and indices lie in the shared mesh pages, or where a material on its own does
struct FMeshRange final
{
    /** The page, or -1 for none */
    int32 Page = -1;

    /** A number no other placed mesh had, which names the mesh while its space may be reused */
    uint32 Serial = 0;

    /** Its first vertex and its first index in the page */
    uint32 FirstVertex = 0;
    uint32 FirstIndex = 0;

    /** The page's records of the space it takes */
    VmaVirtualAllocation Vertices = VK_NULL_HANDLE;
    VmaVirtualAllocation Indices = VK_NULL_HANDLE;

    /** Its first material's slot in the material buffer */
    uint32 FirstMaterial = 0;

    /** The material buffer's record of its slots; null without materials */
    VmaVirtualAllocation Materials = VK_NULL_HANDLE;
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

    /** Indices, each counted from its mesh's first vertex */
    TUniquePtr<FVulkanBuffer> Indices;

    /** Which vertices and which indices are taken */
    VmaVirtualBlock VertexSpace = VK_NULL_HANDLE;
    VmaVirtualBlock IndexSpace = VK_NULL_HANDLE;
};

// Where loaded meshes, their materials and their textures live on the GPU: meshes side by side in shared pages, so
// one call draws many; materials in one buffer that shaders read by slot; and the list of textures in GPU memory.
// It dies after every mesh and texture placed in it and before its device
class MVulkanAssetStore final
{
public: // Functions
    /** An empty store on InDevice, with its material buffer made */
    [[nodiscard]] static TResult<TUniquePtr<MVulkanAssetStore>> Create(MVulkanDevice& InDevice);

    /** Waits for the GPU, runs the device's queued releases, then queues every page and the material buffer for
     *  release */
    ~MVulkanAssetStore();

    MVulkanAssetStore(const MVulkanAssetStore&) = delete;
    MVulkanAssetStore& operator=(const MVulkanAssetStore&) = delete;

    /** Places a mesh in a mesh page with room and its Materials in the material buffer; waits for the GPU. Tangents
     *  may be empty. Only on the thread that made the device */
    [[nodiscard]] TResult<FMeshRange> AllocateMesh(TArrayView<const struct FMeshVertex> Vertices,
        TArrayView<const struct FMeshTangent> Tangents, TArrayView<const uint32> Indices,
        TArrayView<const FGpuMaterial> Materials = {});

    /** Places Material on its own in the material buffer, in a range without a page; waits for the GPU. Only on the thread
     *  that made the device */
    [[nodiscard]] TResult<FMeshRange> AllocateMaterial(const FGpuMaterial& Material);

    /** Gives Range's space and material slots back once the frames that may use them have finished */
    void ReleaseLater(const FMeshRange& Range);

    /** The mesh page Index */
    [[nodiscard]] const FMeshPage& GetMeshPage(int32 Index) const { return *MeshPages[Index]; }

    /** The buffer every placed mesh's materials lie in, which the mesh shader reads by slot */
    [[nodiscard]] const FVulkanBuffer& GetMaterialBuffer() const { return *MaterialBuffer; }

    /** The bytes of the material buffer that placed meshes take */
    [[nodiscard]] uint64 GetMaterialBytes() const;

    /** How many materials the material buffer holds */
    static constexpr uint32 MaxMaterials = 16384;

    /** Copies Source into Image for shaders to read and counts it among the textures in GPU memory as Name. Waits for
     *  the GPU */
    TResult<void> UploadTexture(FVulkanImage& Image, const struct FImage& Source, FStringView Name);

    /** Releases Image and takes it off the textures in GPU memory once the frames that may use it have finished */
    void ReleaseTexture(TUniquePtr<FVulkanImage> Image);

    /** The textures in GPU memory, by image serial */
    [[nodiscard]] const TMap<uint64, FResidentTexture>& GetResidentTextures() const { return ResidentTextures; }

private:
    /** An empty store on InDevice */
    explicit MVulkanAssetStore(MVulkanDevice& InDevice);

    /** Reserves Count side-by-side slots in the material buffer for Range; fails when the buffer is full */
    TResult<void> AllocateMaterials(FMeshRange& Range, int32 Count);

    /** Places Range's vertices and indices in the first mesh page with room, made when none has */
    TResult<void> AllocateMeshSpace(FMeshRange& Range, int32 VertexCount, int32 IndexCount);

    /** Copies a mesh's Vertices, Tangents, Indices and Materials to where Range places them. Waits for the GPU */
    TResult<void> UploadMesh(const FMeshRange& Range, TArrayView<const struct FMeshVertex> Vertices,
        TArrayView<const struct FMeshTangent> Tangents, TArrayView<const uint32> Indices,
        TArrayView<const FGpuMaterial> Materials);

    /** Gives Range's space and material slots back now */
    void FreeMesh(const FMeshRange& Range);

    /** A new mesh page with room for at least VertexCount vertices and IndexCount indices */
    TResult<TUniquePtr<FMeshPage>> CreateMeshPage(uint64 VertexCount, uint64 IndexCount);

    /** Releases Page's buffers once the GPU is done with them, and its records of the space taken now */
    void DestroyMeshPage(FMeshPage& Page);

    /** Records of Size places, all free; null when there is no memory for them */
    [[nodiscard]] static VmaVirtualBlock MakeSpace(uint64 Size);

    /** Takes Count side-by-side places of Space: the record to give them back with in OutRecord, the first in OutFirst;
     *  false when Space has no such run */
    [[nodiscard]] static bool TakeSpace(
        VmaVirtualBlock Space, int32 Count, VmaVirtualAllocation& OutRecord, uint32& OutFirst);

private: // Variables
    /** The GPU the store's buffers live on */
    MVulkanDevice& Device;

    /** The mesh pages, made as meshes need them */
    TArray<TUniquePtr<FMeshPage>> MeshPages;

    /** The serial the next placed mesh gets */
    uint32 NextMeshSerial = 1;

    /** Every placed mesh's materials, and which of its slots are taken */
    TUniquePtr<FVulkanBuffer> MaterialBuffer;
    VmaVirtualBlock MaterialSpace = VK_NULL_HANDLE;

    /** The textures in GPU memory, by image serial */
    TMap<uint64, FResidentTexture> ResidentTextures;
};
