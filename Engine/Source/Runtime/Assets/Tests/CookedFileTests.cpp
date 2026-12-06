#include "AssetsTestHelpers.h"
#include "Assets/Library/FCookedFile.h"
#include "Meshes/Library/FGltfFile.h"
#include "Templates/TypeHash.h"

// Data the cooked file tests share
class FCookedFileTest final
{
public: // Functions
    FCookedFileTest() = delete;

    /** A small mesh with something in every member, as reading a model could leave it */
    [[nodiscard]] static FMeshData MakeMesh()
    {
        FMeshData Data;
        Data.Vertices = {{FVector(1.0f, 2.0f, 3.0f), FVector(0.0f, 0.0f, 1.0f), FVector2(0.25f, 0.75f)}, {FVector(-1.0f, 0.5f, 0.0f), FVector(0.0f, 1.0f, 0.0f), FVector2(1.0f, 0.0f)}, {}};
        Data.Indices = {0, 1, 2};
        Data.Tangents = {{FVector(1.0f, 0.0f, 0.0f), -1.0f}, {}, {}};
        Data.Sections = {{0, 3, 0, 0, -1}, {0, 3, 1, 1, 0}};
        Data.Materials = {{FLinearColor(0.5f, 0.25f, 1.0f, 1.0f), 1.0f, 0.2f, FLinearColor(2.0f, 0.0f, 0.0f, 0.0f), 0, true}, {}};
        Data.Nodes = {{"Body", -1, FTransform{}, false}, {"PART_Dish", 0, FTransform{}, false}, {"Socket", 1, FTransform{}, true}};
        Data.Nodes[1].Transform.Location = FVector(0.0f, 0.0f, 100.0f);
        Data.Parts = {1};
        Data.Collision = {{EMeshCollisionShape::Capsule, 0, {FVector(1.0f, 1.0f, 1.0f), FVector(-1.0f, -1.0f, -1.0f)}}};
        Data.BoundsMin = FVector(-1.0f, 0.0f, 0.0f);
        Data.BoundsMax = FVector(1.0f, 2.0f, 3.0f);
        Data.BvhNodes = {{FVector(-1.0f, 0.0f, 0.0f), 0, FVector(1.0f, 2.0f, 3.0f), 1}};
        Data.BvhTriangles = {0};
        Data.Warnings = {"A warning, with ünicode."};
        return Data;
    }

    /** Two images: an RGBA one with its smaller sizes and an sRGB BC7 one */
    [[nodiscard]] static TArray<FImage> MakeImages()
    {
        TArray<FImage> Images;
        Images.SetNum(3);
        Images[0] = FImage{.Width = 2, .Height = 2, .MipCount = 2, .bSrgb = false, .Pixels = {}};
        Images[0].Pixels.SetNum(20);
        Images[2] = FImage{.Width = 8, .Height = 4, .MipCount = 1, .bSrgb = true, .Format = EImageFormat::Bc7, .Pixels = {}};
        Images[2].Pixels.SetNum(32);
        for (int32 Index = 0; Index < 32; ++Index)
        {
            Images[2].Pixels[Index] = static_cast<uint8>(Index * 7);
        }
        return Images;
    }
};

TEST_CASE("A cooked mesh reads back exactly as it was written")
{
    const FMeshData Data = FCookedFileTest::MakeMesh();
    const TArray<uint8> Bytes = FCookedFile::WriteMesh(Data, 42);
    const TResult<FMeshData> Read = FCookedFile::ReadMesh(Bytes, 42);
    REQUIRE(Read.IsOk());
    const FMeshData& Copy = Read.GetValue();
    CHECK(Copy.Vertices.Num() == 3);
    CHECK(Copy.Vertices[0].TextureCoordinate.Y == 0.75f);
    CHECK(Copy.Tangents[0].Sign == -1.0f);
    CHECK(Copy.Sections[1].Part == 0);
    CHECK(Copy.Materials[0].bNormalImage);
    CHECK(Copy.Materials[0].Emissive.R == 2.0f);
    CHECK(Copy.Nodes[1].Name == "PART_Dish");
    CHECK(Copy.Nodes[1].Transform.Location.Z == 100.0f);
    CHECK(Copy.Nodes[2].bSocket);
    CHECK(Copy.Collision[0].Shape == EMeshCollisionShape::Capsule);
    CHECK(Copy.Collision[0].Points[1].Y == -1.0f);
    CHECK(Copy.BvhNodes[0].Count == 1);
    CHECK(Copy.Warnings[0] == "A warning, with ünicode.");

    // Every member is stored, so writing the copy gives the same bytes
    CHECK(FCookedFile::WriteMesh(Copy, 42) == Bytes);
}

TEST_CASE("Cooked images read back exactly, with the warnings reading them gave")
{
    const TArray<FImage> Images = FCookedFileTest::MakeImages();
    const TArray<uint8> Bytes = FCookedFile::WriteImages(Images, {"The image 1 cannot be read."}, 7);
    TArray<FString> Warnings = {"Earlier"};
    const TResult<TArray<FImage>> Read = FCookedFile::ReadImages(Bytes, 7, Warnings);
    REQUIRE(Read.IsOk());
    REQUIRE(Read.GetValue().Num() == 3);
    CHECK(Read.GetValue()[1].Pixels.IsEmpty());
    CHECK(Read.GetValue()[2].Format == EImageFormat::Bc7);
    CHECK(Read.GetValue()[2].bSrgb);
    CHECK(Read.GetValue()[2].Pixels == Images[2].Pixels);
    CHECK(Warnings == TArray<FString>{"Earlier", "The image 1 cannot be read."});
    CHECK(FCookedFile::WriteImages(Read.GetValue(), {"The image 1 cannot be read."}, 7) == Bytes);
}

TEST_CASE("A cooked file that is cut short, damaged, of another kind or for another key is an error")
{
    const TArray<uint8> Mesh = FCookedFile::WriteMesh(FCookedFileTest::MakeMesh(), 42);
    TArray<FString> Warnings;

    // Every shorter file fails, and so does one with a byte too many
    for (int32 Length = 0; Length < Mesh.Num(); ++Length)
    {
        CHECK(FCookedFile::ReadMesh(TArrayView<const uint8>(Mesh.GetData(), Length), 42).IsError());
    }
    TArray<uint8> Longer = Mesh;
    Longer.Add(0);
    CHECK(FCookedFile::ReadMesh(Longer, 42).IsError());

    CHECK(FCookedFile::ReadMesh(Mesh, 43).IsError());
    CHECK(FCookedFile::ReadImages(Mesh, 42, Warnings).IsError());
    const TArray<uint8> Images = FCookedFile::WriteImages({}, {}, 42);
    CHECK(FCookedFile::ReadMesh(Images, 42).IsError());

    // Garbage after a good start: lengths beyond the file fail instead of making huge lists
    MRandomStream Random(5);
    for (int32 Attempt = 0; Attempt < 200; ++Attempt)
    {
        TArray<uint8> Damaged = Mesh;
        for (int32 Index = 16; Index < Damaged.Num(); ++Index)
        {
            Damaged[Index] = static_cast<uint8>(Random.IntInRange(0, 255));
        }
        (void)FCookedFile::ReadMesh(Damaged, 42);
        (void)FCookedFile::ReadImages(Damaged, 42, Warnings);
    }
    CHECK(Warnings.IsEmpty());
}

TEST_CASE("The cook key changes with any byte of the source or its .meta")
{
    const TArray<uint8> Source = {1, 2, 3, 4, 5, 6, 7, 8};
    const TArray<uint8> Meta = {'a', '=', '1'};
    const uint64 Key = FCookedFile::GetKey(Source, Meta);
    const TArray<uint8> SameSource = Source;
    const TArray<uint8> SameMeta = Meta;
    CHECK(FCookedFile::GetKey(SameSource, SameMeta) == Key);

    TArray<uint8> OtherSource = Source;
    OtherSource[7] = 9;
    CHECK(FCookedFile::GetKey(OtherSource, Meta) != Key);
    TArray<uint8> OtherMeta = Meta;
    OtherMeta[2] = '2';
    CHECK(FCookedFile::GetKey(Source, OtherMeta) != Key);
    CHECK(FCookedFile::GetKey(Source, {}) != Key);
    CHECK(FCookedFile::GetLayoutHash() != 0);
}

TEST_CASE("A model cooks to the same bytes as before, so a change to reading models raises the import version")
{
    // A smooth sphere with a normal map and its own tangents. When reading models changes on
    // purpose, raise FCookedFile::ImportVersion and set Golden to the new hash
    static constexpr uint8 Pebble[] = {
#embed "Data/Pebble.glb"
    };
    static constexpr uint64 Golden = 0x6DA38A889844922Eull;
    const MTemporaryDirectory Directory;
    const FString Path = FPath::Combine(Directory.GetPath(), "Pebble.glb");
    REQUIRE(FFileSystem::WriteBinaryFile(Path, Pebble).IsOk());
    const TResult<FMeshData> Data = FGltfFile::Load(Path);
    REQUIRE(Data.IsOk());
    const uint64 Key = FCookedFile::GetKey(Pebble, {});
    const TArray<uint8> Cooked = FCookedFile::WriteMesh(Data.GetValue(), Key);
    const uint64 Hash = HashBytes(Cooked);
    const FString Message = FString::Format("The cooked pebble's hash is 0x{:016X}", Hash);
    INFO(Message);
    CHECK(Hash == Golden);
}
