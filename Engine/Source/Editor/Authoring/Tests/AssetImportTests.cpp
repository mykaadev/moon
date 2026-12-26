#include "Authoring/AssetImport/Libraries/LAssetImporterLibrary.h"
#include "MAuthoringTestProject.h"

#include <fstream>
#if defined(_WIN32)
#include <share.h>
#endif

/** Writes a file named Name with Text outside Content; its path */
static FString WriteOutside(const MAuthoringTestProject& Project, FStringView Name, FStringView Text)
{
    const FString File = LPathLibrary::Combine(LPathLibrary::GetDirectory(Project.Content), FString::Format("Outside/{}", Name));
    REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(File)).IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(File, Text).IsOk());
    return File;
}

/** The data of the asset file at Path in Content */
static FString ReadInside(const MAuthoringTestProject& Project, FStringView Path)
{
    const TResult<FString> Text = LAssetFileLibrary::LoadText(LPathLibrary::Combine(Project.Content, Path));
    return Text.IsOk() ? *Text : FString();
}

TEST_CASE("A .gltf in Content that names other files stays there with them, and the files beside it become assets")
{
    MAuthoringTestProject Project;
    const FString Model = LPathLibrary::Combine(Project.Content, "Models/Rock.gltf");
    const FString Image = LPathLibrary::Combine(Project.Content, "Models/Images/Rock Color.png");
    const FString Other = LPathLibrary::Combine(Project.Content, "Models/Other.png");
    const FString Whole = LPathLibrary::Combine(Project.Content, "Models/Whole.gltf");
    REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(Image)).IsOk());
    const FString Shared = LPathLibrary::Combine(Project.Content, "Shared.png");
    REQUIRE(LFileSystemLibrary::WriteTextFile(Model, R"("buffers": [ "uri": "Rock.bin" ], "images": [ "uri" : "./images/Rock%20Color.png", "uri": "../Shared.png" ])").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(Image, "color").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(Shared, "shared").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(Other, "other").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(Whole, R"("buffers": [ "uri": "data:whole" ])").IsOk());
    const TResult<int32> Imported = LAssetImporterLibrary::ImportNewFiles(Project.Content, Project.AssetTypes);
    REQUIRE(Imported.IsOk());
    CHECK(*Imported == 2);
    CHECK(LFileSystemLibrary::IsFile(Model));
    CHECK(LFileSystemLibrary::IsFile(Image));
    CHECK(LFileSystemLibrary::IsFile(Shared));
    CHECK_FALSE(LFileSystemLibrary::Exists(LPathLibrary::Combine(Project.Content, "Models/Rock.asset")));
    CHECK_FALSE(LFileSystemLibrary::Exists(LPathLibrary::Combine(Project.Content, "Models/Images/Rock Color.asset")));
    CHECK(ReadInside(Project, "Models/Other.asset") == "other");
    CHECK(ReadInside(Project, "Models/Whole.asset").Contains("data:whole"));
}

#if defined(_WIN32)
#endif

TEST_CASE("Reimport reads the file again from where it was imported, keeping the asset's id")
{
    MAuthoringTestProject Project;
    const FString Speeds = WriteOutside(Project, "Speeds.toml", "Fast = 1\n");
    const TResult<FCommandResult> Imported = Project.Run(FString::Format("asset.import --file={} --folder=Art", Speeds));
    REQUIRE(Imported.IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(Speeds, "Fast = 2\n").IsOk());
    REQUIRE(Project.Run("asset.reimport Art/Speeds").IsOk());
    CHECK(ReadInside(Project, "Art/Speeds.asset") == "Fast = 2\n");
    CHECK(LAssetFileLibrary::LoadMetaOf(LPathLibrary::Combine(Project.Content, "Art/Speeds.asset")).Id == FAssetId(Imported->Asset));
    REQUIRE(LFileSystemLibrary::DeleteFile(Speeds).IsOk());
    CHECK(Project.Run("asset.reimport Art/Speeds").GetError().Message.Contains("which is gone"));
}

TEST_CASE("Importing a file again replaces the asset of its name, which keeps its id and settings, and undo brings the old one back")
{
    MAuthoringTestProject Project;
    FString Hero = WriteOutside(Project, "Hero.png", "old");
    const TResult<FCommandResult> First = Project.Run(FString::Format("asset.import --file={} --folder=Art", Hero));
    REQUIRE(First.IsOk());
    const FString MetaPath = LPathLibrary::Combine(Project.Content, "Art/Hero.asset");
    TResult<FAssetMeta> Meta = LAssetFileLibrary::LoadMeta(MetaPath);
    REQUIRE(Meta.IsOk());
    Meta->TextureImport.bSharpPixels = true;
    REQUIRE(LAssetFileLibrary::SaveMeta(MetaPath, *Meta).IsOk());

    Hero = WriteOutside(Project, "Hero.png", "new");
    const TResult<FCommandResult> Again =
        Project.Run(FString::Format("asset.import --file={} --folder=Art --replace", Hero));
    REQUIRE(Again.IsOk());
    CHECK(Again->Message == "Replaced Hero.");
    CHECK(Again->Asset == First->Asset);
    CHECK(ReadInside(Project, "Art/Hero.asset") == "new");
    CHECK(LAssetFileLibrary::LoadMetaOf(LPathLibrary::Combine(Project.Content, "Art/Hero.asset")).TextureImport.bSharpPixels);
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(ReadInside(Project, "Art/Hero.asset") == "old");
    REQUIRE(Project.Run("asset.redo").IsOk());
    CHECK(ReadInside(Project, "Art/Hero.asset") == "new");
    CHECK(Project.Registry->FindAsset(FAssetId(First->Asset)) != nullptr);

    // Without --replace it is a second asset
    REQUIRE(Project.Run(FString::Format("asset.import --file={} --folder=Art", Hero)).IsOk());
    CHECK(ReadInside(Project, "Art/Hero_2.asset") == "new");
}
