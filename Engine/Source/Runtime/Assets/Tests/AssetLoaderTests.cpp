#include "AssetsTestHelpers.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Jobs/MJobSystem.h"

// A content folder with one model, Rock.gltf, of one triangle, an image file that is not an image, and their .meta files
class FAssetLoaderTest final
{
public: // Functions
    /** Writes the model and indexes the folder */
    FAssetLoaderTest()
    {
        WriteRock(1.0f);
        Directory.WriteFile("Heights.png", "not an image");
        Directory.WriteFile("Rock.gltf.meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Mesh\"\n", Rock));
        Directory.WriteFile("Heights.png.meta", FString::Format("[Asset]\nId = \"{}\"\nType = \"Texture\"\n", Heights));
        Registry = MAssetRegistry::Create(Directory.GetPath()).StealValue();
    }

    /** Writes the model again, Size meters across */
    void WriteRock(float Size) const
    {
        MGltfTestModel Model;
        const int32 Positions = Model.AddFloats({Size, 0, 0, 0, Size, 0, 0, 0, Size}, 3);
        (void)Model.Save(Directory.GetPath(), "Rock", FString::Format(R"("scene": 0, "scenes": [{{"nodes": [0]}}], "nodes": [{{"mesh": 0}}],
            "meshes": [{{"primitives": [{{"attributes": {{"POSITION": {}}}, "mode": 4}}, {{"attributes": {{"POSITION": {}}}, "mode": 1}}]}}])", Positions, Positions));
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
    CHECK(Loader.GetGeneration(Test.Rock) == 0);
    CHECK_FALSE(Loader.FindMeshData(Test.Rock).IsValid());

    // Without jobs, a request reads at once; the warnings stay with the mesh
    Loader.RequestMeshData(Test.Rock);
    CHECK_FALSE(Loader.IsLoading());
    Loader.Update();
    const TSharedPtr<const FMeshData> First = Loader.FindMeshData(Test.Rock);
    REQUIRE(First.IsValid());
    CHECK(First->BoundsMax.X == doctest::Approx(100.0f));
    const uint32 FirstGeneration = Loader.GetGeneration(Test.Rock);
    CHECK(FirstGeneration != 0);
    REQUIRE(Loader.GetWarnings(Test.Rock).Num() == 1);
    CHECK(Loader.GetWarnings(Test.Rock)[0].Contains("points or lines"));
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
    CHECK(Loader.GetGeneration(Test.Rock) != FirstGeneration);

    // Held data stays
    Loader.ReleaseUnused();
    CHECK(Loader.FindMeshData(Test.Rock) == Second);
}

TEST_CASE("The loader frees a mesh that nothing else holds, and a new read has a new generation")
{
    const FAssetLoaderTest Test;
    MAssetLoader Loader(*Test.Registry, nullptr);
    REQUIRE(Loader.LoadMeshData(Test.Rock).IsOk());
    const uint32 Before = Loader.GetGeneration(Test.Rock);
    Loader.ReleaseUnused();
    CHECK_FALSE(Loader.FindMeshData(Test.Rock).IsValid());
    CHECK(Loader.GetGeneration(Test.Rock) == 0);

    // Read again, it comes with a generation it never had, so holders make again what they made
    REQUIRE(Loader.LoadMeshData(Test.Rock).IsOk());
    CHECK(Loader.GetGeneration(Test.Rock) != Before);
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
    CHECK(Loader.GetGeneration(Test.Rock) != 0);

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

    // Made in code: the generation goes up with each, and a mesh gets its box
    const FAssetId Made = FAssetId::New();
    Loader.AddHeightMap(Made, FGrayImage{.Width = 1, .Height = 1, .Pixels = {7}});
    CHECK(Loader.GetGeneration(Made) != 0);
    const TResult<TSharedPtr<const FGrayImage>> Heights = Loader.LoadHeightMap(Made);
    REQUIRE(Heights.IsOk());
    CHECK(Heights.GetValue()->Pixels[0] == 7);
    FMeshData Mesh;
    Mesh.Vertices = {{.Position = {0.0f, 0.0f, 0.0f}}, {.Position = {10.0f, 0.0f, 0.0f}}, {.Position = {0.0f, 10.0f, 0.0f}}};
    Mesh.Indices = {0, 1, 2};
    Mesh.Sections = {{.IndexCount = 3}};
    const FAssetId MadeMesh = FAssetId::New();
    Loader.AddMeshData(MadeMesh, Mesh);
    const uint32 Once = Loader.GetGeneration(MadeMesh);
    Loader.AddMeshData(MadeMesh, Mesh);
    CHECK(Loader.GetGeneration(MadeMesh) != Once);
    CHECK(Loader.FindMeshData(MadeMesh)->BoundsMax.X == doctest::Approx(10.0f));
}
