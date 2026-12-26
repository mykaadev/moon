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
