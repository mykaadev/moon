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

/** The head of the asset file at Path in Content */
static FString ReadHead(const MAuthoringTestProject& Project, FStringView Path)
{
    const TResult<FString> Text = LAssetFileLibrary::LoadHead(LPathLibrary::Combine(Project.Content, Path));
    return Text.IsOk() ? *Text : FString();
}

TEST_CASE("Several files are imported, and go, as one step")
{
    MAuthoringTestProject Project;
    const FString Hero = WriteOutside(Project, "Hero.png", "hero");
    const FString Speeds = WriteOutside(Project, "Speeds.toml", "Fast = 1\n");
    const TResult<FCommandResult> Imported =
        Project.Run(FString::Format("asset.import --file={}|{} --folder=Art", Hero, Speeds));
    REQUIRE(Imported.IsOk());
    CHECK(Imported->Message == "Imported 2 files.");
    CHECK(ReadInside(Project, "Art/Hero.asset") == "hero");
    CHECK(ReadInside(Project, "Art/Speeds.asset") == "Fast = 1\n");
    CHECK(LAssetFileLibrary::LoadMetaOf(LPathLibrary::Combine(Project.Content, "Art/Hero.asset")).Source == LPathLibrary::Normalize(Hero));
    CHECK_FALSE(LFileSystemLibrary::Exists(LPathLibrary::Combine(Project.Content, "Art/Hero.png")));
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(ReadInside(Project, "Art/Hero.asset").IsEmpty());
    CHECK(Project.Run("asset.undo").IsError());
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

TEST_CASE("A .gltf in Content that names a file in bytes that are no text stays there too")
{
    MAuthoringTestProject Project;
    const FString Model = LPathLibrary::Combine(Project.Content, "Street.gltf");
    REQUIRE(LFileSystemLibrary::WriteTextFile(Model, R"("images": [ "uri": "Stra%DFe.png" ])").IsOk());
    const TResult<int32> Imported = LAssetImporterLibrary::ImportNewFiles(Project.Content, Project.AssetTypes);
    REQUIRE(Imported.IsOk());
    CHECK(*Imported == 0);
    CHECK(LFileSystemLibrary::IsFile(Model));
}

#if defined(_WIN32)
TEST_CASE("A new file in Content that another program has open waits, and does not stop the files behind it")
{
    MAuthoringTestProject Project;
    const FString Shot = LPathLibrary::Combine(Project.Content, "New/Shot.png");
    REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(Shot)).IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(Shot, "shot").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Project.Content, "New/Wall.png"), "wall").IsOk());
    {
        // It can be read, but not deleted
        const std::ifstream Holder = std::ifstream(Shot.GetCStr(), std::ios::binary);
        REQUIRE(Holder.is_open());
        const TResult<int32> First = LAssetImporterLibrary::ImportNewFiles(Project.Content, Project.AssetTypes);
        REQUIRE(First.IsOk());
        CHECK(*First == 1);
        const TResult<int32> Second = LAssetImporterLibrary::ImportNewFiles(Project.Content, Project.AssetTypes);
        REQUIRE(Second.IsOk());
        CHECK(*Second == 0);
        CHECK(LFileSystemLibrary::ListFiles(LPathLibrary::GetDirectory(Shot)).GetValue().Num() == 2);
        CHECK(LFileSystemLibrary::IsFile(Shot));
        CHECK(ReadInside(Project, "New/Wall.asset") == "wall");
    }
    REQUIRE(LAssetImporterLibrary::ImportNewFiles(Project.Content, Project.AssetTypes).IsOk());
    CHECK(ReadInside(Project, "New/Shot.asset") == "shot");
    CHECK_FALSE(LFileSystemLibrary::Exists(Shot));
}

TEST_CASE("Beside a .gltf that cannot be read yet no new file becomes an asset, as the model may name it")
{
    MAuthoringTestProject Project;
    const FString Model = LPathLibrary::Combine(Project.Content, "New/Rock.gltf");
    const FString Image = LPathLibrary::Combine(Project.Content, "New/Color.png");
    REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(Model)).IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(Image, "color").IsOk());
    {
        // A program that writes the model and shares nothing
        std::FILE* const Holder = _fsopen(Model.GetCStr(), "wb", _SH_DENYRW);
        REQUIRE(Holder != nullptr);
        const TResult<int32> Imported = LAssetImporterLibrary::ImportNewFiles(Project.Content, Project.AssetTypes);
        std::fclose(Holder);
        REQUIRE(Imported.IsOk());
        CHECK(*Imported == 0);
        CHECK(LFileSystemLibrary::IsFile(Image));
    }
    REQUIRE(LFileSystemLibrary::WriteTextFile(Model, R"("images": [ "uri": "Color.png" ])").IsOk());
    REQUIRE(LAssetImporterLibrary::ImportNewFiles(Project.Content, Project.AssetTypes).IsOk());
    CHECK(LFileSystemLibrary::IsFile(Image));
}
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

TEST_CASE("One file that cannot be an asset stops the whole import, and the message names the types that can")
{
    MAuthoringTestProject Project;
    const FString Hero = WriteOutside(Project, "Hero.png", "hero");
    const FString Notes = WriteOutside(Project, "Notes.xyz", "notes");
    const TResult<FCommandResult> Imported = Project.Run(FString::Format("asset.import --file={}|{}", Hero, Notes));
    REQUIRE(Imported.IsError());
    CHECK(Imported.GetError().Message.Contains("Notes.xyz"));
    CHECK(Imported.GetError().Message.Contains("png"));
    CHECK(ReadInside(Project, "Hero.asset").IsEmpty());
}

TEST_CASE("New files take the settings given with them, each the ones of its type, and nothing else")
{
    MAuthoringTestProject Project;
    const FString Hero = WriteOutside(Project, "Hero.png", "hero");
    const FString Rock = WriteOutside(Project, "Rock.glb", "rock");
    const FString Line = FString::Format("asset.import --file={}|{} --folder=Art", Hero, Rock);
    REQUIRE(Project.Run(Line + " --settings=Scale=0.01").IsOk());
    CHECK(ReadHead(Project, "Art/Rock.asset").Contains("Scale = 0.01"));
    CHECK_FALSE(ReadHead(Project, "Art/Hero.asset").Contains("Import"));

    // The next ones are imported as these neighbors, unless their settings say something else
    REQUIRE(Project.Run(Line).IsOk());
    CHECK(ReadHead(Project, "Art/Rock_2.asset").Contains("Scale = 0.01"));
    REQUIRE(Project.Run(Line + " --settings=bSharpPixels=true").IsOk());
    CHECK(ReadHead(Project, "Art/Hero_3.asset").Contains("bSharpPixels = true"));
    CHECK_FALSE(ReadHead(Project, "Art/Rock_3.asset").Contains("Scale"));

    // Empty settings are the defaults, whatever the neighbors have
    const FString Plain = FString::Format("asset.import --file={} --folder=Small", Rock);
    REQUIRE(Project.Run(Plain + " --settings=Scale=0.01").IsOk());
    REQUIRE(Project.Run(Plain + " --settings=").IsOk());
    CHECK_FALSE(ReadHead(Project, "Small/Rock_2.asset").Contains("Scale"));

    // A setting that none of them has stops the import
    CHECK(Project.Run(Line + " --settings=Weight=2").IsError());
    CHECK(Project.Run(Line + " --settings=Scale=").IsError());
    CHECK(ReadInside(Project, "Art/Hero_4.asset").IsEmpty());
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

TEST_CASE("A file of another name takes the place of the asset that is named, which has to be of its type")
{
    MAuthoringTestProject Project;
    const FString Hero = WriteOutside(Project, "Hero.png", "old");
    REQUIRE(Project.Run(FString::Format("asset.import --file={}", Hero)).IsOk());
    const FString Version = WriteOutside(Project, "Hero final.png", "final");
    REQUIRE(Project.Run(FString::Format("asset.import --file={} --asset=Hero", Version)).IsOk());
    CHECK(ReadInside(Project, "Hero.asset") == "final");
    const FString Speeds = WriteOutside(Project, "Speeds.toml", "Fast = 1\n");
    CHECK(Project.Run(FString::Format("asset.import --file={} --asset=Hero", Speeds)).IsError());
    CHECK(ReadInside(Project, "Hero.asset") == "final");

    // The asset's own file is not a new version of it
    CHECK(Project.Run(FString::Format("asset.import --file={} --asset=Hero", LPathLibrary::Combine(Project.Content, "Hero.asset"))).IsError());
}

TEST_CASE("A new picture is imported as the others of its folder, unless those differ")
{
    MAuthoringTestProject Project;
    const FString One = WriteOutside(Project, "One.png", "one");
    const FString Two = WriteOutside(Project, "Two.png", "two");
    const FString Three = WriteOutside(Project, "Three.png", "three");
    const auto IsSharp = [&Project](FStringView Name)
    {
        return LAssetFileLibrary::LoadMetaOf(LPathLibrary::Combine(Project.Content, FString::Format("Art/{}.asset", Name))).TextureImport.bSharpPixels;
    };
    REQUIRE(Project.Run(FString::Format("asset.import --file={} --folder=Art", One)).IsOk());
    CHECK_FALSE(IsSharp("One"));
    const FString MetaPath = LPathLibrary::Combine(Project.Content, "Art/One.asset");
    TResult<FAssetMeta> Meta = LAssetFileLibrary::LoadMeta(MetaPath);
    REQUIRE(Meta.IsOk());
    Meta->TextureImport.bSharpPixels = true;
    REQUIRE(LAssetFileLibrary::SaveMeta(MetaPath, *Meta).IsOk());
    REQUIRE(Project.Run(FString::Format("asset.import --file={} --folder=Art", Two)).IsOk());
    CHECK(IsSharp("Two"));
    Meta->TextureImport.bSharpPixels = false;
    REQUIRE(LAssetFileLibrary::SaveMeta(MetaPath, *Meta).IsOk());
    REQUIRE(Project.Run(FString::Format("asset.import --file={} --folder=Art", Three)).IsOk());
    CHECK_FALSE(IsSharp("Three"));
}
