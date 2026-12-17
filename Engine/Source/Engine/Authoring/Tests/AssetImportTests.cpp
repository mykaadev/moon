#include "MAuthoringTestProject.h"

/** Writes a file named Name with Text outside Content; its path */
static FString WriteOutside(const MAuthoringTestProject& Project, FStringView Name, FStringView Text)
{
    const FString File = FPath::Combine(FPath::GetDirectory(Project.Content), FString::Format("Outside/{}", Name));
    REQUIRE(FFileSystem::CreateDirectories(FPath::GetDirectory(File)).IsOk());
    REQUIRE(FFileSystem::WriteTextFile(File, Text).IsOk());
    return File;
}

/** The text of the file at Path in Content */
static FString ReadInside(const MAuthoringTestProject& Project, FStringView Path)
{
    const TResult<FString> Text = FFileSystem::ReadTextFile(FPath::Combine(Project.Content, Path));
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
    CHECK(ReadInside(Project, "Art/Hero.png") == "hero");
    CHECK(ReadInside(Project, "Art/Speeds.toml") == "Fast = 1\n");
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(ReadInside(Project, "Art/Hero.png").IsEmpty());
    CHECK(Project.Run("asset.undo").IsError());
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
    CHECK(ReadInside(Project, "Hero.png").IsEmpty());
}

TEST_CASE("New files take the settings given with them, each the ones of its type, and nothing else")
{
    MAuthoringTestProject Project;
    const FString Hero = WriteOutside(Project, "Hero.png", "hero");
    const FString Rock = WriteOutside(Project, "Rock.glb", "rock");
    const FString Line = FString::Format("asset.import --file={}|{} --folder=Art", Hero, Rock);
    REQUIRE(Project.Run(Line + " --settings=Scale=0.01").IsOk());
    CHECK(ReadInside(Project, "Art/Rock.glb.meta").Contains("Scale = 0.01"));
    CHECK_FALSE(ReadInside(Project, "Art/Hero.png.meta").Contains("Import"));

    // The next ones are imported as these neighbors, unless their settings say something else
    REQUIRE(Project.Run(Line).IsOk());
    CHECK(ReadInside(Project, "Art/Rock_2.glb.meta").Contains("Scale = 0.01"));
    REQUIRE(Project.Run(Line + " --settings=bSharpPixels=true").IsOk());
    CHECK(ReadInside(Project, "Art/Hero_3.png.meta").Contains("bSharpPixels = true"));
    CHECK_FALSE(ReadInside(Project, "Art/Rock_3.glb.meta").Contains("Scale"));

    // Empty settings are the defaults, whatever the neighbors have
    const FString Plain = FString::Format("asset.import --file={} --folder=Small", Rock);
    REQUIRE(Project.Run(Plain + " --settings=Scale=0.01").IsOk());
    REQUIRE(Project.Run(Plain + " --settings=").IsOk());
    CHECK_FALSE(ReadInside(Project, "Small/Rock_2.glb.meta").Contains("Scale"));

    // A setting that none of them has stops the import
    CHECK(Project.Run(Line + " --settings=Weight=2").IsError());
    CHECK(Project.Run(Line + " --settings=Scale=").IsError());
    CHECK(ReadInside(Project, "Art/Hero_4.png").IsEmpty());
}

TEST_CASE("Importing a file again replaces the asset of its name, which keeps its id and settings, and undo brings the old one back")
{
    MAuthoringTestProject Project;
    FString Hero = WriteOutside(Project, "Hero.png", "old");
    const TResult<FCommandResult> First = Project.Run(FString::Format("asset.import --file={} --folder=Art", Hero));
    REQUIRE(First.IsOk());
    const FString MetaPath = FPath::Combine(Project.Content, "Art/Hero.png.meta");
    TResult<FAssetMeta> Meta = FAssetMetaFile::Load(MetaPath);
    REQUIRE(Meta.IsOk());
    Meta->TextureImport.bSharpPixels = true;
    REQUIRE(FAssetMetaFile::Save(*Meta, MetaPath).IsOk());

    Hero = WriteOutside(Project, "Hero.png", "new");
    const TResult<FCommandResult> Again =
        Project.Run(FString::Format("asset.import --file={} --folder=Art --replace", Hero));
    REQUIRE(Again.IsOk());
    CHECK(Again->Message == "Replaced Hero.");
    CHECK(Again->Asset == First->Asset);
    CHECK(ReadInside(Project, "Art/Hero.png") == "new");
    CHECK(FAssetMetaFile::LoadOf(FPath::Combine(Project.Content, "Art/Hero.png")).TextureImport.bSharpPixels);
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(ReadInside(Project, "Art/Hero.png") == "old");
    REQUIRE(Project.Run("asset.redo").IsOk());
    CHECK(ReadInside(Project, "Art/Hero.png") == "new");
    CHECK(Project.Registry->FindAsset(FAssetId(First->Asset)) != nullptr);

    // Without --replace it is a second asset
    REQUIRE(Project.Run(FString::Format("asset.import --file={} --folder=Art", Hero)).IsOk());
    CHECK(ReadInside(Project, "Art/Hero_2.png") == "new");
}

TEST_CASE("A file of another name takes the place of the asset that is named, which has to be of its type")
{
    MAuthoringTestProject Project;
    const FString Hero = WriteOutside(Project, "Hero.png", "old");
    REQUIRE(Project.Run(FString::Format("asset.import --file={}", Hero)).IsOk());
    const FString Version = WriteOutside(Project, "Hero final.png", "final");
    REQUIRE(Project.Run(FString::Format("asset.import --file={} --asset=Hero", Version)).IsOk());
    CHECK(ReadInside(Project, "Hero.png") == "final");
    const FString Speeds = WriteOutside(Project, "Speeds.toml", "Fast = 1\n");
    CHECK(Project.Run(FString::Format("asset.import --file={} --asset=Hero", Speeds)).IsError());
    CHECK(ReadInside(Project, "Hero.png") == "final");

    // The asset's own file is not a new version of it
    CHECK(Project.Run(FString::Format("asset.import --file={} --asset=Hero", FPath::Combine(Project.Content, "Hero.png"))).IsError());
}

TEST_CASE("A new picture is imported as the others of its folder, unless those differ")
{
    MAuthoringTestProject Project;
    const FString One = WriteOutside(Project, "One.png", "one");
    const FString Two = WriteOutside(Project, "Two.png", "two");
    const FString Three = WriteOutside(Project, "Three.png", "three");
    const auto IsSharp = [&Project](FStringView Name)
    {
        return FAssetMetaFile::LoadOf(FPath::Combine(Project.Content, FString::Format("Art/{}.png", Name))).TextureImport.bSharpPixels;
    };
    REQUIRE(Project.Run(FString::Format("asset.import --file={} --folder=Art", One)).IsOk());
    CHECK_FALSE(IsSharp("One"));
    const FString MetaPath = FPath::Combine(Project.Content, "Art/One.png.meta");
    TResult<FAssetMeta> Meta = FAssetMetaFile::Load(MetaPath);
    REQUIRE(Meta.IsOk());
    Meta->TextureImport.bSharpPixels = true;
    REQUIRE(FAssetMetaFile::Save(*Meta, MetaPath).IsOk());
    REQUIRE(Project.Run(FString::Format("asset.import --file={} --folder=Art", Two)).IsOk());
    CHECK(IsSharp("Two"));
    Meta->TextureImport.bSharpPixels = false;
    REQUIRE(FAssetMetaFile::Save(*Meta, MetaPath).IsOk());
    REQUIRE(Project.Run(FString::Format("asset.import --file={} --folder=Art", Three)).IsOk());
    CHECK_FALSE(IsSharp("Three"));
}
