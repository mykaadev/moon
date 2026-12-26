#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "AssetsTestHelpers.h"
#include "Core/Jobs/Objects/MJobSystem.h"

// A content folder with one triangle model and a fake image, each an asset file
class FAssetLoaderTest final
{
public: // Functions
    /** Writes the model and indexes the folder */
    FAssetLoaderTest()
    {
        WriteRock(1.0f);
        Directory.WriteAsset("Heights.asset", "Texture", Heights, "not an image");
        Registry = MAssetRegistry::Create(Directory.GetPath(), FAssetsTestTypes::Get()).StealValue();
    }

    /** Writes the model again, Size meters across */
    void WriteRock(float Size) const
    {
        MGltfTestModel Model;
        const int32 Positions = Model.AddFloats({Size, 0, 0, 0, Size, 0, 0, 0, Size}, 3);
        // Each size has its own data file, as Windows refuses a write to a file that a read has open
        const FString Gltf = Model.Save(Directory.GetPath(), FString::Format("Rock{}", static_cast<int32>(Size)),
            FString::Format(R"("scene": 0, "scenes": [{{"nodes": [0]}}], "nodes": [{{"mesh": 0}}],
            "meshes": [{{"primitives": [{{"attributes": {{"POSITION": {}}}, "mode": 4}},
            {{"attributes": {{"POSITION": {}}}, "mode": 1}}]}}])",
                Positions, Positions));

        // The model's text goes into its asset file, and its data stays in the .bin beside it
        Directory.WriteAsset("Rock.asset", "Mesh", Rock, *LFileSystemLibrary::ReadTextFile(Gltf));
        REQUIRE(LFileSystemLibrary::DeleteFile(Gltf).IsOk());
    }

public: // Variables
    /** The content folder */
    MTemporaryDirectory Directory;

    /** The model's id, and the id of the image that cannot be decoded */
    FAssetId Rock = FAssetId::New();
    FAssetId Heights = FAssetId::New();

    /** The index of the folder */
    TUniquePtr<MAssetRegistry> Registry;
};

TEST_CASE("The loader reads a mesh once, shares it, reads it again when asked, and frees it when nothing holds it")
{
    const FAssetLoaderTest Test;
    MAssetLoader Loader(*Test.Registry, nullptr);
    CHECK_FALSE(Loader.FindMeshData(Test.Rock).IsValid());

    // Without jobs, a request reads at once; the warnings stay with the mesh
    Loader.RequestMeshData(Test.Rock);
    CHECK_FALSE(Loader.IsLoading());
    Loader.Update();
    const TSharedPtr<const FMeshData> First = Loader.FindMeshData(Test.Rock);
    REQUIRE(First.IsValid());
    CHECK(First->BoundsMax.X == doctest::Approx(100.0f));
    REQUIRE(First->Warnings.Num() == 1);
    CHECK(First->Warnings[0].Contains("points or lines"));
    CHECK_FALSE(Loader.TakeImages(Test.Rock).IsSet());
    const TResult<TSharedPtr<const FMeshData>> Again = Loader.LoadMeshData(Test.Rock);
    REQUIRE(Again.IsOk());
    CHECK(Again.GetValue() == First);

    // A changed file is read again; the old data stays with whoever holds it
    Test.WriteRock(2.0f);
    Loader.Reload(Test.Rock);
    Loader.Update();
    const TSharedPtr<const FMeshData> Second = Loader.FindMeshData(Test.Rock);
    REQUIRE(Second.IsValid());
    CHECK(Second != First);
    CHECK(Second->BoundsMax.X == doctest::Approx(200.0f));
    CHECK(First->BoundsMax.X == doctest::Approx(100.0f));

    // Held data stays
    Loader.ReleaseUnused();
    CHECK(Loader.FindMeshData(Test.Rock) == Second);
}

TEST_CASE("The loader frees a mesh that nothing else holds, and reads it again when asked")
{
    const FAssetLoaderTest Test;
    MAssetLoader Loader(*Test.Registry, nullptr);
    REQUIRE(Loader.LoadMeshData(Test.Rock).IsOk());
    Loader.ReleaseUnused();
    CHECK_FALSE(Loader.FindMeshData(Test.Rock).IsValid());
    REQUIRE(Loader.LoadMeshData(Test.Rock).IsOk());
}

TEST_CASE("The loader reads meshes on workers, and a load waits for the read already running")
{
    const FAssetLoaderTest Test;
    MJobSystem Jobs(2);
    MAssetLoader Loader(*Test.Registry, &Jobs);
    Loader.RequestMeshData(Test.Rock);
    const TResult<TSharedPtr<const FMeshData>> Loaded = Loader.LoadMeshData(Test.Rock);
    REQUIRE(Loaded.IsOk());
    CHECK_FALSE(Loader.IsLoading());

    // A request on a worker is taken by Update once it is done
    Test.WriteRock(3.0f);
    Loader.Reload(Test.Rock);
    while (Loader.IsLoading(Test.Rock))
    {
        Loader.Update();
    }
    CHECK(Loader.FindMeshData(Test.Rock)->BoundsMax.X == doctest::Approx(300.0f));
}

TEST_CASE("The loader explains assets it cannot read, and takes data made in code")
{
    const FAssetLoaderTest Test;
    MAssetLoader Loader(*Test.Registry, nullptr);

    // An unknown id, a mesh asked for as a height map, and an image that cannot be decoded
    const TResult<TSharedPtr<const FMeshData>> Unknown = Loader.LoadMeshData(FAssetId::New());
    REQUIRE(Unknown.IsError());
    CHECK(Unknown.GetError().Message.Contains("No asset has the id"));
    const TResult<TSharedPtr<const FGrayImage>> NotImage = Loader.LoadHeightMap(Test.Rock);
    REQUIRE(NotImage.IsError());
    CHECK(NotImage.GetError().Message.Contains("not a"));
    CHECK(Loader.LoadHeightMap(Test.Heights).IsError());

    // Made in code: each is a new shared copy, never released or reloaded
    const FAssetId Made = FAssetId::New();
    FGrayImage MadeHeights;
    MadeHeights.Width = 1;
    MadeHeights.Height = 1;
    MadeHeights.Pixels = {7};
    Loader.AddHeightMap(Made, MadeHeights);
    const TResult<TSharedPtr<const FGrayImage>> Heights = Loader.LoadHeightMap(Made);
    REQUIRE(Heights.IsOk());
    CHECK(Heights.GetValue()->Pixels[0] == 7);
    FMeshData Mesh;
    Mesh.Vertices.SetNum(3);
    Mesh.Vertices[0].Position = FVector(0.0f, 0.0f, 0.0f);
    Mesh.Vertices[1].Position = FVector(10.0f, 0.0f, 0.0f);
    Mesh.Vertices[2].Position = FVector(0.0f, 10.0f, 0.0f);
    Mesh.Indices = {0, 1, 2};
    Mesh.Sections.SetNum(1);
    Mesh.Sections[0].IndexCount = 3;
    const FAssetId MadeMesh = FAssetId::New();
    Loader.AddMeshData(MadeMesh, Mesh);
    const TSharedPtr<const FMeshData> Once = Loader.FindMeshData(MadeMesh);
    Loader.AddMeshData(MadeMesh, Mesh);
    CHECK(Loader.FindMeshData(MadeMesh) != Once);
    CHECK(Loader.FindMeshData(MadeMesh)->BoundsMax.X == doctest::Approx(10.0f));
    Loader.ReleaseUnused();
    Loader.Reload(Made);
    Loader.Reload(MadeMesh, true);
    REQUIRE(Loader.LoadHeightMap(Made).IsOk());
    CHECK(Loader.LoadHeightMap(Made).GetValue()->Pixels[0] == 7);
    const TResult<TSharedPtr<const FMeshData>> Kept = Loader.LoadMeshData(MadeMesh);
    REQUIRE(Kept.IsOk());
    CHECK(Kept.GetValue()->BoundsMax.X == doctest::Approx(10.0f));
}

TEST_CASE(
    "The loader reads a mesh's images in the same read, hands them over once, and keeps the mesh until they are taken")
{
    const FAssetLoaderTest Test;
    MJobSystem Jobs(2);
    MAssetLoader Loader(*Test.Registry, &Jobs);
    Loader.RequestMeshData(Test.Rock, true);
    while (Loader.IsLoading(Test.Rock))
    {
        Loader.Update();
    }

    // Nothing holds the data, but the images wait, so a scene change keeps both
    Loader.ReleaseUnused();
    CHECK(Loader.FindMeshData(Test.Rock).IsValid());
    const TOptional<TArray<FImage>> Images = Loader.TakeImages(Test.Rock);
    REQUIRE(Images.IsSet());
    CHECK(Images->IsEmpty());
    CHECK_FALSE(Loader.TakeImages(Test.Rock).IsSet());

    // Data read alone gets its images by a read of them only, which keeps the data shared
    Loader.ReleaseUnused();
    const TResult<TSharedPtr<const FMeshData>> Data = Loader.LoadMeshData(Test.Rock);
    REQUIRE(Data.IsOk());
    REQUIRE(Loader.LoadMeshData(Test.Rock, true).IsOk());
    CHECK(Loader.FindMeshData(Test.Rock) == Data.GetValue());
    CHECK(Loader.TakeImages(Test.Rock).IsSet());
}

TEST_CASE("The loader reads a released mesh that still draws again when its file changes, and does not read a failed "
          "one again until a scene change")
{
    const FAssetLoaderTest Test;
    MAssetLoader Loader(*Test.Registry, nullptr);
    REQUIRE(Loader.LoadMeshData(Test.Rock).IsOk());
    Loader.ReleaseUnused();

    // A reload that asks for images reads the file even with no entry
    Test.WriteRock(4.0f);
    Loader.Reload(Test.Rock);
    CHECK_FALSE(Loader.FindMeshData(Test.Rock).IsValid());
    Loader.Reload(Test.Rock, true);
    REQUIRE(Loader.FindMeshData(Test.Rock).IsValid());
    CHECK(Loader.FindMeshData(Test.Rock)->BoundsMax.X == doctest::Approx(400.0f));
    CHECK(Loader.TakeImages(Test.Rock).IsSet());

    // A broken file fails once; the failure is kept, and a scene change forgets it
    Loader.ReleaseUnused();
    Test.Directory.WriteAsset("Rock.asset", "Mesh", Test.Rock, "not a model");
    REQUIRE(Loader.LoadMeshData(Test.Rock).IsError());
    Test.WriteRock(5.0f);
    CHECK(Loader.LoadMeshData(Test.Rock).IsError());
    Loader.ReleaseUnused();
    REQUIRE(Loader.LoadMeshData(Test.Rock).IsOk());
}

TEST_CASE("A reload while a read runs replaces it, and the newer file wins")
{
    const FAssetLoaderTest Test;
    MJobSystem Jobs(2);
    MAssetLoader Loader(*Test.Registry, &Jobs);
    Loader.RequestMeshData(Test.Rock);
    Test.WriteRock(6.0f);
    Loader.Reload(Test.Rock);
    const TResult<TSharedPtr<const FMeshData>> Loaded = Loader.LoadMeshData(Test.Rock);
    REQUIRE(Loaded.IsOk());
    CHECK(Loaded.GetValue()->BoundsMax.X == doctest::Approx(600.0f));
    CHECK_FALSE(Loader.IsLoading());
}

TEST_CASE("The loader keeps an image made in code, and hands over what changed in it once")
{
    const FAssetLoaderTest Test;
    MAssetLoader Loader(*Test.Registry, nullptr);
    const auto MakeImage = [](int32 Width, int32 Height, uint8 Value)
    {
        FImage Image;
        Image.Width = Width;
        Image.Height = Height;
        Image.Pixels.SetNum(Width * Height * 4);
        for (uint8& Channel : Image.Pixels)
        {
            Channel = Value;
        }
        return Image;
    };
    const FAssetId Id = FAssetId::New();
    CHECK(Loader.FindImage(Id) == nullptr);
    CHECK(Loader.ChangeImage(Id, MakeImage(1, 1, 1), 0, 0).IsError());
    FImage Short = MakeImage(4, 4, 1);
    Short.Pixels.SetNum(60);
    CHECK(Loader.AddImage(Id, Short).IsError());
    CHECK(Loader.AddImage(Id, FImage()).IsError());
    CHECK(Loader.FindImage(Id) == nullptr);

    // A new one is new until it is taken, whatever changes in it before
    REQUIRE(Loader.AddImage(Id, MakeImage(8, 4, 10)).IsOk());
    REQUIRE(Loader.ChangeImage(Id, MakeImage(2, 2, 20), 1, 1).IsOk());
    TArray<FImageChange> Changes = Loader.TakeImageChanges();
    REQUIRE(Changes.Num() == 1);
    CHECK(Changes[0].Id == Id);
    CHECK(Changes[0].bNew);
    CHECK(Changes[0].Areas.IsEmpty());
    CHECK(Loader.TakeImageChanges().IsEmpty());

    // A part that reaches past the corner changes what lies inside, and one outside changes nothing
    FImage Part = MakeImage(3, 3, 0);
    for (int32 Pixel = 0; Pixel < 9; ++Pixel)
    {
        Part.Pixels[Pixel * 4] = static_cast<uint8>(100 + Pixel);
    }
    REQUIRE(Loader.ChangeImage(Id, Part, -1, -2).IsOk());
    REQUIRE(Loader.ChangeImage(Id, Part, 8, 0).IsOk());
    REQUIRE(Loader.ChangeImage(Id, Part, 6, 3).IsOk());
    const FImage& Kept = *Loader.FindImage(Id);
    CHECK(Kept.Pixels[0] == 107);
    CHECK(Kept.Pixels[4] == 108);
    CHECK(Kept.Pixels[8] == 10);
    CHECK(Kept.Pixels[(3 * 8 + 6) * 4] == 100);
    CHECK(Kept.Pixels[(3 * 8 + 7) * 4] == 101);
    CHECK(Kept.Pixels[(1 * 8 + 1) * 4] == 20);
    Changes = Loader.TakeImageChanges();
    REQUIRE(Changes.Num() == 1);
    CHECK_FALSE(Changes[0].bNew);
    CHECK(Changes[0].Areas == TArray<FImageArea>{FImageArea(0, 0, 2, 1), FImageArea(6, 3, 2, 1)});

    // Areas that overlap, and very many, become one
    REQUIRE(Loader.ChangeImage(Id, MakeImage(4, 4, 1), 0, 0).IsOk());
    REQUIRE(Loader.ChangeImage(Id, MakeImage(4, 4, 1), 2, 0).IsOk());
    Changes = Loader.TakeImageChanges();
    REQUIRE(Changes.Num() == 1);
    CHECK(Changes[0].Areas == TArray<FImageArea>{FImageArea(0, 0, 6, 4)});

    // The same size keeps the image and another makes a new one; sharpness is part of it
    REQUIRE(Loader.AddImage(Id, MakeImage(8, 4, 3)).IsOk());
    Changes = Loader.TakeImageChanges();
    REQUIRE(Changes.Num() == 1);
    CHECK_FALSE(Changes[0].bNew);
    CHECK(Changes[0].Areas == TArray<FImageArea>{FImageArea(0, 0, 8, 4)});
    FImage Sharp = MakeImage(8, 4, 3);
    Sharp.bSharpPixels = true;
    REQUIRE(Loader.AddImage(Id, Sharp).IsOk());
    CHECK(Loader.TakeImageChanges()[0].bNew);
    REQUIRE(Loader.AddImage(Id, MakeImage(200, 1, 3)).IsOk());
    CHECK(Loader.TakeImageChanges()[0].bNew);
    for (int32 Index = 0; Index < 80; ++Index)
    {
        REQUIRE(Loader.ChangeImage(Id, MakeImage(1, 1, 4), Index * 2, 0).IsOk());
    }
    CHECK(Loader.TakeImageChanges()[0].Areas.Num() <= 64);

    // It outlives a scene change, and goes with its last holder
    Loader.ReleaseUnused();
    CHECK(Loader.FindImage(Id) != nullptr);
    Loader.Acquire(Id);
    Loader.Acquire(Id);
    Loader.Release(Id);
    CHECK(Loader.FindImage(Id) != nullptr);
    REQUIRE(Loader.ChangeImage(Id, MakeImage(1, 1, 5), 0, 0).IsOk());
    Loader.Release(Id);
    CHECK(Loader.FindImage(Id) == nullptr);
    CHECK(Loader.TakeRemoved() == TArray<FAssetId>{Id});
    CHECK(Loader.TakeImageChanges().IsEmpty());
}
