#include "Images/Data/FImage.h"
#include "Meshes/MeshesTypes.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanMeshStore.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

#include <doctest/doctest.h>

// Starts a GPU and places meshes in its mesh store for the mesh page tests
class FMeshPageTestLibrary final
{
public: // Functions
    FMeshPageTestLibrary() = delete;

    /** A GPU device with no window to present to */
    static TUniquePtr<MVulkanDevice> MakeDevice()
    {
        TResult<TUniquePtr<MVulkanDevice>> Created = MVulkanDevice::Create(nullptr, false);
        REQUIRE_MESSAGE(Created.IsOk(), "The mesh page tests need a GPU with Vulkan 1.3.");
        return Created.StealValue();
    }

    /** An empty mesh store on Device */
    static TUniquePtr<MVulkanMeshStore> MakeStore(MVulkanDevice& Device)
    {
        TResult<TUniquePtr<MVulkanMeshStore>> Created = MVulkanMeshStore::Create(Device);
        REQUIRE(Created.IsOk());
        return Created.StealValue();
    }

    /**
     * Places a mesh of VertexCount vertices and IndexCount indices in Store's pages, with MaterialCount materials;
     * with bTangents its vertices have tangents
     */
    static FMeshRange Place(
        MVulkanMeshStore& Store, int32 VertexCount, int32 IndexCount, bool bTangents = false, int32 MaterialCount = 0)
    {
        TArray<FMeshVertex> Vertices;
        Vertices.SetNum(VertexCount);
        TArray<FMeshTangent> Tangents;
        Tangents.SetNum(bTangents ? VertexCount : 0);
        TArray<uint32> Indices;
        Indices.SetNum(IndexCount);
        TArray<FGpuMaterial> Materials;
        Materials.SetNum(MaterialCount);
        TResult<FMeshRange> Range = Store.AllocateMesh(Vertices, Tangents, Indices, Materials);
        REQUIRE(Range.IsOk());
        return Range.GetValue();
    }

    /** True when the runs [FirstA, FirstA + CountA) and [FirstB, FirstB + CountB) share no element */
    static bool AreApart(uint32 FirstA, uint32 CountA, uint32 FirstB, uint32 CountB)
    {
        return FirstA + CountA <= FirstB || FirstB + CountB <= FirstA;
    }

public: // Variables
    /** The indices a page holds, unless a mesh needs more */
    static constexpr int32 PageIndices = 4 * 1024 * 1024;
};

TEST_CASE("Meshes placed one after another, with tangents or without, share a page without overlapping")
{
    TUniquePtr<MVulkanDevice> Device = FMeshPageTestLibrary::MakeDevice();
    TUniquePtr<MVulkanMeshStore> Store = FMeshPageTestLibrary::MakeStore(*Device);
    const FMeshRange First = FMeshPageTestLibrary::Place(*Store, 3, 3);
    const FMeshRange Second = FMeshPageTestLibrary::Place(*Store, 4, 6, true);
    CHECK(First.Page == 0);
    CHECK(Second.Page == 0);
    CHECK(First.Serial != Second.Serial);
    CHECK(FMeshPageTestLibrary::AreApart(First.FirstVertex, 3, Second.FirstVertex, 4));
    CHECK(FMeshPageTestLibrary::AreApart(First.FirstIndex, 3, Second.FirstIndex, 6));
}

TEST_CASE("A mesh larger than a page gets a page of its own; smaller meshes still go to the first")
{
    TUniquePtr<MVulkanDevice> Device = FMeshPageTestLibrary::MakeDevice();
    TUniquePtr<MVulkanMeshStore> Store = FMeshPageTestLibrary::MakeStore(*Device);
    CHECK(FMeshPageTestLibrary::Place(*Store, 3, 3).Page == 0);
    const FMeshRange Large = FMeshPageTestLibrary::Place(*Store, 3, FMeshPageTestLibrary::PageIndices + 3);
    CHECK(Large.Page == 1);
    CHECK(Large.FirstIndex == 0);
    CHECK(FMeshPageTestLibrary::Place(*Store, 3, 3).Page == 0);
}

TEST_CASE("A mesh's space is placed again only after the frame that released it has finished")
{
    TUniquePtr<MVulkanDevice> Device = FMeshPageTestLibrary::MakeDevice();
    TUniquePtr<MVulkanMeshStore> Store = FMeshPageTestLibrary::MakeStore(*Device);
    Device->BeginFrame(1);
    const FMeshRange Full = FMeshPageTestLibrary::Place(*Store, 3, FMeshPageTestLibrary::PageIndices);
    REQUIRE(Full.Page == 0);
    Store->ReleaseLater(Full);

    // Frame 1 may still draw it: a mesh that needs the whole page goes elsewhere
    Device->CollectGarbage(0);
    CHECK(FMeshPageTestLibrary::Place(*Store, 3, FMeshPageTestLibrary::PageIndices).Page != 0);

    // Once frame 1 has finished, the first page has room again
    Device->CollectGarbage(1);
    const FMeshRange Again = FMeshPageTestLibrary::Place(*Store, 3, FMeshPageTestLibrary::PageIndices);
    CHECK(Again.Page == 0);
    CHECK(Again.Serial != Full.Serial);
}

TEST_CASE("Each mesh's materials take slots side by side that no other mesh shares, given back with the mesh")
{
    TUniquePtr<MVulkanDevice> Device = FMeshPageTestLibrary::MakeDevice();
    TUniquePtr<MVulkanMeshStore> Store = FMeshPageTestLibrary::MakeStore(*Device);
    Device->BeginFrame(1);
    const FMeshRange First = FMeshPageTestLibrary::Place(*Store, 3, 3, false, 2);
    const FMeshRange Second = FMeshPageTestLibrary::Place(*Store, 3, 3, false, 3);
    CHECK(First.Materials != VK_NULL_HANDLE);
    CHECK(FMeshPageTestLibrary::AreApart(First.FirstMaterial, 2, Second.FirstMaterial, 3));
    CHECK(First.FirstMaterial + 2 <= MVulkanMeshStore::MaxMaterials);
    CHECK(Store->GetMaterialBytes() == 5 * sizeof(FGpuMaterial));

    // A mesh without materials takes no slot
    CHECK(FMeshPageTestLibrary::Place(*Store, 3, 3).Materials == VK_NULL_HANDLE);

    // The slots come back once the frame that released them has finished
    Store->ReleaseLater(First);
    Store->ReleaseLater(Second);
    Device->CollectGarbage(0);
    CHECK(Store->GetMaterialBytes() == 5 * sizeof(FGpuMaterial));
    Device->CollectGarbage(1);
    CHECK(Store->GetMaterialBytes() == 0);
}

TEST_CASE("A mesh whose materials do not fit in the material buffer is not placed, and takes no space")
{
    TUniquePtr<MVulkanDevice> Device = FMeshPageTestLibrary::MakeDevice();
    TUniquePtr<MVulkanMeshStore> Store = FMeshPageTestLibrary::MakeStore(*Device);
    TArray<FMeshVertex> Vertices;
    Vertices.SetNum(3);
    TArray<uint32> Indices;
    Indices.SetNum(3);
    TArray<FGpuMaterial> Materials;
    Materials.SetNum(static_cast<int32>(MVulkanMeshStore::MaxMaterials) + 1);
    const TResult<FMeshRange> Range = Store->AllocateMesh(Vertices, {}, Indices, Materials);
    CHECK(Range.IsError());
    CHECK(Store->GetMaterialBytes() == 0);

    // A mesh that fits still goes in
    CHECK(FMeshPageTestLibrary::Place(*Store, 3, 3, false, 1).FirstMaterial < MVulkanMeshStore::MaxMaterials);
}

TEST_CASE("A texture counts as in GPU memory from its upload until it is released")
{
    TUniquePtr<MVulkanDevice> Device = FMeshPageTestLibrary::MakeDevice();
    TUniquePtr<MVulkanMeshStore> Store = FMeshPageTestLibrary::MakeStore(*Device);
    FImage Pixel;
    Pixel.Width = 1;
    Pixel.Height = 1;
    Pixel.Pixels = {255, 255, 255, 255};
    TResult<TUniquePtr<FVulkanImage>> Created = Device->CreateImage(1, 1, VK_FORMAT_R8G8B8A8_UNORM,
        VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, "Pixel");
    REQUIRE(Created.IsOk());
    TUniquePtr<FVulkanImage> Image = Created.StealValue();
    REQUIRE(Store->UploadTexture(*Image, Pixel, "Pixel").IsOk());
    const FResidentTexture* const Resident = Store->GetResidentTextures().Find(Image->Serial);
    REQUIRE(Resident != nullptr);
    CHECK(Resident->Name == "Pixel");
    CHECK(Resident->Bytes >= 4);
    Store->ReleaseTexture(MoveTemp(Image));
    CHECK(Store->GetResidentTextures().IsEmpty());
}
