#include "Assets/Libraries/LCookedFileLibrary.h"
#include "Assets/Meshes/Libraries/LGltfFileLibrary.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetSettings.h"
#include "AssetsTestHelpers.h"
#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Core/Misc/Types/FCommandLine.h"
#include "Core/Settings/Registries/MSettingRegistry.h"

// Data the cooked file tests share
class LCookedFileTestLibrary final
{
public: // Functions
    LCookedFileTestLibrary() = delete;

    /** A small mesh with something in every member, as reading a model could leave it */
    [[nodiscard]] static FMeshData MakeMesh()
    {
        FMeshData Data;
        Data.Vertices = {{FVector(1.0f, 2.0f, 3.0f), FVector(0.0f, 0.0f, 1.0f), FVector2(0.25f, 0.75f)},
            {FVector(-1.0f, 0.5f, 0.0f), FVector(0.0f, 1.0f, 0.0f), FVector2(1.0f, 0.0f)}, {}};
        Data.Indices = {0, 1, 2};
        Data.Tangents = {{FVector(1.0f, 0.0f, 0.0f), -1.0f}, {}, {}};
        Data.Sections = {{0, 3, 0, -1}, {0, 3, 1, 0}};
        Data.Sections[0].bClosed = true;
        FMeshCluster Cluster;
        Cluster.TriangleCount = 1;
        Cluster.Section = 0;
        Cluster.Center = FVector(0.0f, 1.0f, 1.5f);
        Cluster.Radius = 2.0f;
        Cluster.ConeAxis = FVector(0.0f, 0.0f, 1.0f);
        Cluster.ConeCutoff = 0.25f;
        Cluster.Key = 0x1234567890ABCDEFull;
        Cluster.Parent = 0;
        FMeshCluster Simpler = Cluster;
        Simpler.Level = 1;
        Simpler.Group = 0;
        Simpler.Parent = -1;
        Simpler.Error = 0.5f;
        Data.Clusters = {Cluster, Simpler};
        FMeshClusterGroup Group;
        Group.Radius = 3.0f;
        Group.Error = 0.5f;
        Group.ClusterCount = 1;
        Group.Section = 0;
        Data.ClusterGroups = {Group};
        FMeshMaterial Material;
        Material.BaseColor = FLinearColor(0.5f, 0.25f, 1.0f, 1.0f);
        Material.Metallic = 1.0f;
        Material.Roughness = 0.2f;
        Material.Emissive = FLinearColor(2.0f, 0.0f, 0.0f, 0.0f);
        Material.BaseColorImage = 0;
        Material.NormalImage = 2;
        Material.Layers = {{}};
        Material.ColorMap = FAssetId::New();
        Material.OrmMap = FAssetId::New();
        Material.Tiling = 4.0f;
        Data.Materials = {Material, {}};
        Data.Nodes = {{"Body", -1, FTransform(), false}, {"PART_Dish", 0, FTransform(), false},
            {"Socket", 1, FTransform(), true}};
        Data.Nodes[1].Transform.Location = FVector(0.0f, 0.0f, 100.0f);
        Data.Parts = {{1, -1, FVector(-1.0f, 0.0f, 0.0f), FVector(1.0f, 2.0f, 3.0f)}};
        FMeshLight Light;
        Light.Position = FVector(0.0f, 0.0f, 50.0f);
        Light.Intensity = 400.0f;
        Light.OuterConeAngle = 30.0f;
        Data.Lights = {Light};
        Data.Collision = {
            {EMeshCollisionShape::Capsule, 0, 0, {FVector(1.0f, 1.0f, 1.0f), FVector(-1.0f, -1.0f, -1.0f)}}};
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
        Images[0].Width = 2;
        Images[0].Height = 2;
        Images[0].MipCount = 2;
        Images[0].bSrgb = false;
        Images[0].Pixels.SetNum(20);
        Images[2].Width = 8;
        Images[2].Height = 4;
        Images[2].MipCount = 1;
        Images[2].bSrgb = true;
        Images[2].Format = EImageFormat::Bc7;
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
    const FMeshData Data = LCookedFileTestLibrary::MakeMesh();
    const TArray<uint8> Bytes = LCookedFileLibrary::WriteMesh(Data, 42);
    const TResult<FMeshData> Read = LCookedFileLibrary::ReadMesh(Bytes, 42);
    REQUIRE(Read.IsOk());
    const FMeshData& Copy = Read.GetValue();
    CHECK(Copy.Vertices.Num() == 3);
    CHECK(Copy.Vertices[0].TextureCoordinate.Y == 0.75f);
    CHECK(Copy.Tangents[0].Sign == -1.0f);
    CHECK(Copy.Sections[1].Part == 0);
    CHECK(Copy.Sections[0].bClosed);
    CHECK_FALSE(Copy.Sections[1].bClosed);
    REQUIRE(Copy.Clusters.Num() == 2);
    CHECK(Copy.Clusters[0].Parent == 0);
    CHECK(Copy.Clusters[1].Group == 0);
    CHECK(Copy.Clusters[1].Level == 1);
    REQUIRE(Copy.ClusterGroups.Num() == 1);
    CHECK(Copy.ClusterGroups[0].Error == 0.5f);
    CHECK(Copy.ClusterGroups[0].Radius == 3.0f);
    CHECK(Copy.Clusters[0].ConeCutoff == 0.25f);
    CHECK(Copy.Clusters[0].Key == 0x1234567890ABCDEFull);
    CHECK(Copy.Materials[0].NormalImage == 2);
    CHECK(Copy.Materials[0].Layers.Num() == 1);
    CHECK(Copy.Materials[0].ColorMap == Data.Materials[0].ColorMap);
    CHECK(Copy.Materials[0].OrmMap == Data.Materials[0].OrmMap);
    CHECK(Copy.Materials[0].Tiling == 4.0f);
    CHECK(Copy.Lights[0].OuterConeAngle == 30.0f);
    CHECK(Copy.Parts[0].BoundsMax.Z == 3.0f);
    CHECK(Copy.Materials[0].Emissive.R == 2.0f);
    CHECK(Copy.Nodes[1].Name == "PART_Dish");
    CHECK(Copy.Nodes[1].Transform.Location.Z == 100.0f);
    CHECK(Copy.Nodes[2].bSocket);
    CHECK(Copy.Collision[0].Shape == EMeshCollisionShape::Capsule);
    CHECK(Copy.Collision[0].Points[1].Y == -1.0f);
    CHECK(Copy.BvhNodes[0].Count == 1);
    CHECK(Copy.Warnings[0] == "A warning, with ünicode.");

    // Every member is stored, so writing the copy gives the same bytes
    CHECK(LCookedFileLibrary::WriteMesh(Copy, 42) == Bytes);
}

TEST_CASE("Cooked images read back exactly, with the warnings reading them gave")
{
    const TArray<FImage> Images = LCookedFileTestLibrary::MakeImages();
    const TArray<uint8> Bytes = LCookedFileLibrary::WriteImages(Images, {"The image 1 cannot be read."}, 7);
    TArray<FString> Warnings = {"Earlier"};
    const TResult<TArray<FImage>> Read = LCookedFileLibrary::ReadImages(Bytes, 7, Warnings);
    REQUIRE(Read.IsOk());
    REQUIRE(Read.GetValue().Num() == 3);
    CHECK(Read.GetValue()[1].Pixels.IsEmpty());
    CHECK(Read.GetValue()[2].Format == EImageFormat::Bc7);
    CHECK(Read.GetValue()[2].bSrgb);
    CHECK(Read.GetValue()[2].Pixels == Images[2].Pixels);
    CHECK(Warnings == TArray<FString>{"Earlier", "The image 1 cannot be read."});
    CHECK(LCookedFileLibrary::WriteImages(Read.GetValue(), {"The image 1 cannot be read."}, 7) == Bytes);
}

TEST_CASE("A cooked file that is cut short, damaged, of another type or for another key is an error")
{
    const TArray<uint8> Mesh = LCookedFileLibrary::WriteMesh(LCookedFileTestLibrary::MakeMesh(), 42);
    TArray<FString> Warnings;

    // Every shorter file fails, and so does one with a byte too many
    for (int32 Length = 0; Length < Mesh.Num(); ++Length)
    {
        CHECK(LCookedFileLibrary::ReadMesh(TArrayView<const uint8>(Mesh.GetData(), Length), 42).IsError());
    }
    TArray<uint8> Longer = Mesh;
    Longer.Add(0);
    CHECK(LCookedFileLibrary::ReadMesh(Longer, 42).IsError());

    CHECK(LCookedFileLibrary::ReadMesh(Mesh, 43).IsError());
    CHECK(LCookedFileLibrary::ReadImages(Mesh, 42, Warnings).IsError());
    const TArray<uint8> Images = LCookedFileLibrary::WriteImages({}, {}, 42);
    CHECK(LCookedFileLibrary::ReadMesh(Images, 42).IsError());

    // One changed byte after the header fails the file's hash
    for (int32 Index = 24; Index < Mesh.Num(); ++Index)
    {
        TArray<uint8> Damaged = Mesh;
        Damaged[Index] ^= 0x10;
        CHECK(LCookedFileLibrary::ReadMesh(Damaged, 42).IsError());
    }

    // A file whose hash matches but whose indices name what the mesh does not have is refused too
    const auto IsRefused = [](const FMeshData& Data)
    {
        const TArray<uint8> Bytes = LCookedFileLibrary::WriteMesh(Data, 42);
        return LCookedFileLibrary::ReadMesh(Bytes, 42).IsError();
    };
    CHECK_FALSE(IsRefused(LCookedFileTestLibrary::MakeMesh()));
    FMeshData Broken = LCookedFileTestLibrary::MakeMesh();
    Broken.Indices[2] = 3;
    CHECK(IsRefused(Broken));
    Broken = LCookedFileTestLibrary::MakeMesh();
    Broken.Sections[1].IndexCount = 4;
    CHECK(IsRefused(Broken));
    Broken = LCookedFileTestLibrary::MakeMesh();
    Broken.Sections[1].Part = 1;
    CHECK(IsRefused(Broken));
    Broken = LCookedFileTestLibrary::MakeMesh();
    Broken.Clusters[0].Section = 2;
    CHECK(IsRefused(Broken));
    Broken = LCookedFileTestLibrary::MakeMesh();
    Broken.Clusters[0].TriangleCount = 2;
    CHECK(IsRefused(Broken));
    Broken = LCookedFileTestLibrary::MakeMesh();
    Broken.Clusters[0].FirstTriangle = 1;
    CHECK(IsRefused(Broken));
    Broken = LCookedFileTestLibrary::MakeMesh();
    Broken.Clusters.Add(Broken.Clusters[0]);
    CHECK(IsRefused(Broken));
    Broken = LCookedFileTestLibrary::MakeMesh();
    Broken.Clusters[0].Parent = 1;
    CHECK(IsRefused(Broken));
    Broken = LCookedFileTestLibrary::MakeMesh();
    Broken.Clusters[1].Group = -1;
    CHECK(IsRefused(Broken));
    Broken = LCookedFileTestLibrary::MakeMesh();
    Broken.Clusters[1].FirstTriangle = 1;
    CHECK(IsRefused(Broken));
    Broken = LCookedFileTestLibrary::MakeMesh();
    Broken.ClusterGroups[0].ClusterCount = 3;
    CHECK(IsRefused(Broken));
    Broken = LCookedFileTestLibrary::MakeMesh();
    Broken.ClusterGroups[0].Section = 1;
    CHECK(IsRefused(Broken));
    Broken = LCookedFileTestLibrary::MakeMesh();
    Broken.Parts[0].Node = 3;
    CHECK(IsRefused(Broken));
    Broken = LCookedFileTestLibrary::MakeMesh();
    Broken.Nodes[2].Parent = 3;
    CHECK(IsRefused(Broken));
    Broken = LCookedFileTestLibrary::MakeMesh();
    Broken.BvhNodes[0].Count = 2;
    CHECK(IsRefused(Broken));
    Broken = LCookedFileTestLibrary::MakeMesh();
    Broken.BvhTriangles[0] = 1;
    CHECK(IsRefused(Broken));
    TArray<FImage> Short = LCookedFileTestLibrary::MakeImages();
    Short[0].Pixels.SetNum(16);
    const TArray<uint8> ShortBytes = LCookedFileLibrary::WriteImages(Short, {}, 42);
    CHECK(LCookedFileLibrary::ReadImages(ShortBytes, 42, Warnings).IsError());
    CHECK(Warnings.IsEmpty());
}

TEST_CASE("The cook key changes with any byte of the source or its settings")
{
    const TArray<uint8> Source = {1, 2, 3, 4, 5, 6, 7, 8};
    const TArray<uint8> Meta = {'a', '=', '1'};
    const uint64 Key = LCookedFileLibrary::GetKey(Source, Meta);
    const TArray<uint8> SameSource = Source;
    const TArray<uint8> SameMeta = Meta;
    CHECK(LCookedFileLibrary::GetKey(SameSource, SameMeta) == Key);

    TArray<uint8> OtherSource = Source;
    OtherSource[7] = 9;
    CHECK(LCookedFileLibrary::GetKey(OtherSource, Meta) != Key);
    TArray<uint8> OtherMeta = Meta;
    OtherMeta[2] = '2';
    CHECK(LCookedFileLibrary::GetKey(Source, OtherMeta) != Key);
    CHECK(LCookedFileLibrary::GetKey(Source, {}) != Key);
}

TEST_CASE("A model cooks to the same bytes as before, so a change to reading models raises the import version")
{
    // A sphere with a normal map and tangents
    static constexpr uint8 Pebble[] = {
#embed "Data/Pebble.glb"
    };
    static constexpr uint64 Golden = 0xB774D16DCFE7C0D5ull;
    const MTemporaryDirectory Directory;
    const FString Path = LPathLibrary::Combine(Directory.GetPath(), "Pebble.glb");
    REQUIRE(LFileSystemLibrary::WriteBinaryFile(Path, Pebble).IsOk());
    const TResult<FMeshData> Data = LGltfFileLibrary::Load(Path);
    REQUIRE(Data.IsOk());
    const TArray<uint8> Cooked = LCookedFileLibrary::WriteMesh(Data.GetValue(), 0);
    const uint64 Hash = LHashLibrary::Bytes(0, Cooked);
    const FString Message = FString::Format("The cooked pebble's hash is 0x{:016X}", Hash);
    INFO(Message);
    CHECK(Hash == Golden);
}

TEST_CASE("Cooked files are named by their key in the cooked data folder, and only .glb models are cooked")
{
    CHECK(LCookedFileLibrary::GetPath("Cache", 0x6DA38A889844922Eull, "mesh")
        == LPathLibrary::Combine("Cache", "6d/6da38a889844922e.mesh"));
    CHECK(LCookedFileLibrary::GetPath("Cache", 0x0Aull, "images") == LPathLibrary::Combine("Cache", "00/000000000000000a.images"));
    CHECK(LCookedFileLibrary::CanCook("Content/Rover.GLB"));
    CHECK(LCookedFileLibrary::CanCook("Content/Rover.asset"));
    CHECK_FALSE(LCookedFileLibrary::CanCook("Content/Rock.gltf"));
    CHECK_FALSE(LCookedFileLibrary::GetDirectory("Project/Content").IsEmpty());
}

TEST_CASE("The loader reads a model's cooked data when it matches the model, and its source when it does not")
{
    // A content folder with the pebble, and cooked data of it marked by a warning of its own
    static constexpr uint8 Pebble[] = {
#embed "Data/Pebble.glb"
    };
    const MTemporaryDirectory Project;
    const FString Content = LPathLibrary::Combine(Project.GetPath(), "Content");
    const FString Model = LPathLibrary::Combine(Content, "Pebble.asset");
    const FAssetId Id = FAssetId::New();
    const FString Bytes(reinterpret_cast<const char*>(Pebble), static_cast<int32>(sizeof(Pebble)));
    Project.WriteAsset("Content/Pebble.asset", "Mesh", Id, Bytes);
    const TUniquePtr<MAssetRegistry> Registry = MAssetRegistry::Create(Content, FAssetsTestTypes::Get()).StealValue();
    const TResult<FMeshData> Source = LGltfFileLibrary::Load(Model);
    REQUIRE(Source.IsOk());
    FMeshData Marked = Source.GetValue();
    Marked.Warnings.Add("Read from the cooked data.");
    const uint64 Key = LCookedFileLibrary::ReadKey(Model).GetValue();
    const FString Directory = LCookedFileLibrary::GetDirectory(Content);
    const FString MeshFile = LCookedFileLibrary::GetPath(Directory, Key, "mesh");
    const TArray<uint8> Cooked = LCookedFileLibrary::WriteMesh(Marked, Key);
    REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(MeshFile)).IsOk());
    REQUIRE(LFileSystemLibrary::WriteBinaryFile(MeshFile, Cooked).IsOk());

    // A read of the data alone needs no .images file
    {
        MAssetLoader Loader(*Registry, nullptr);
        const TResult<TSharedPtr<const FMeshData>> Data = Loader.LoadMeshData(Id);
        REQUIRE(Data.IsOk());
        CHECK((*Data)->Warnings.Contains("Read from the cooked data."));
        CHECK(Loader.GetCookedHits() == 1);
        CHECK(Loader.TakeUncooked().IsEmpty());
    }

    // With bReadCooked off, the loader reads the source whatever cooked data is there
    {
        FAssetSettings SourceOnly;
        SourceOnly.bReadCooked = false;
        MAssetLoader Loader(*Registry, nullptr, SourceOnly);
        const TResult<TSharedPtr<const FMeshData>> Data = Loader.LoadMeshData(Id);
        REQUIRE(Data.IsOk());
        CHECK_FALSE((*Data)->Warnings.Contains("Read from the cooked data."));
        CHECK(Loader.GetCookedHits() == 0);
        CHECK(Loader.TakeUncooked().IsEmpty());
    }

    // Images that were not cooked come from the source; the data still comes from the cooked file
    {
        MAssetLoader Loader(*Registry, nullptr);
        const TResult<TSharedPtr<const FMeshData>> Data = Loader.LoadMeshData(Id, true);
        REQUIRE(Data.IsOk());
        CHECK((*Data)->Warnings.Contains("Read from the cooked data."));
        CHECK(Loader.GetCookedMisses() == 1);
        CHECK(Loader.TakeImages(Id).IsSet());
    }

    // A damaged file, or a changed model, falls back to the source, and the loader tells once that it wants a cook
    const TArray<uint8> Damaged = {1, 2, 3};
    REQUIRE(LFileSystemLibrary::WriteBinaryFile(MeshFile, Damaged).IsOk());
    {
        MAssetLoader Loader(*Registry, nullptr);
        const TResult<TSharedPtr<const FMeshData>> Data = Loader.LoadMeshData(Id);
        REQUIRE(Data.IsOk());
        CHECK_FALSE((*Data)->Warnings.Contains("Read from the cooked data."));
        CHECK(Loader.GetCookedMisses() == 1);
        CHECK(Loader.TakeUncooked() == TArray<FAssetId>{Id});
        CHECK(Loader.TakeUncooked().IsEmpty());
    }
    REQUIRE(LFileSystemLibrary::WriteBinaryFile(MeshFile, Cooked).IsOk());
    Project.WriteFile("Content/Pebble.asset", FString::Format("[Asset]\nId = \"{}\"\nType = \"Mesh\"\n# changed\n#~ data\n{}", Id, Bytes));
    {
        MAssetLoader Loader(*Registry, nullptr);
        const TResult<TSharedPtr<const FMeshData>> Data = Loader.LoadMeshData(Id);
        REQUIRE(Data.IsOk());
        CHECK_FALSE((*Data)->Warnings.Contains("Read from the cooked data."));
        CHECK(Loader.GetCookedMisses() == 1);
    }
}

TEST_CASE("assets.ReadCooked comes from the command line and keeps its value after start")
{
    MSettingRegistry Settings;
    const char* Arguments[] = {"Game", "-assets.ReadCooked=false"};
    const FCommandLine CommandLine = FCommandLine::Parse(2, Arguments);
    Settings.LoadCommandLine(CommandLine);
    const FAssetSettings& Values = Settings.Register<FAssetSettings>();
    CHECK_FALSE(Values.bReadCooked);
    CHECK(Settings.SetValue("assets.ReadCooked", "true", ESettingLayer::Console).IsError());
    CHECK_FALSE(Values.bReadCooked);
}
