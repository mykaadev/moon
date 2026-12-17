#include "MAuthoringTestProject.h"

/** Writes a data asset at Path in Content; its id */
static FAssetId WriteData(MAuthoringTestProject& Project, FStringView Path)
{
    const FString File = FPath::Combine(Project.Content, Path);
    REQUIRE(FFileSystem::WriteTextFile(File, "Value = 1\n").IsOk());
    const FAssetId Id = MAuthoringTestProject::WriteMeta(File, "Data");
    REQUIRE(Project.Registry->Rescan().IsOk());
    return Id;
}

/** Where the asset Id is in Content, or empty when there is none */
static FString GetPlace(const MAuthoringTestProject& Project, FAssetId Id)
{
    const FAssetEntry* const Entry = Project.Registry->FindAsset(Id);
    return Entry != nullptr ? Project.Registry->GetContentPath(*Entry) : FString();
}

TEST_CASE("A deleted asset comes back with its id, and redo deletes it again")
{
    MAuthoringTestProject Project;
    const FAssetId Id = WriteData(Project, "Data/Speeds.toml");
    REQUIRE(Project.Run("asset.delete Speeds").IsOk());
    CHECK(GetPlace(Project, Id).IsEmpty());
    const TResult<FCommandResult> Undone = Project.Run("asset.undo");
    REQUIRE(Undone.IsOk());
    CHECK(Undone->Message == "Undid Delete Speeds.");
    CHECK(GetPlace(Project, Id) == "Data/Speeds.toml");
    REQUIRE(Project.Run("asset.redo").IsOk());
    CHECK(GetPlace(Project, Id).IsEmpty());
}

TEST_CASE("Several assets move and come back as one step")
{
    MAuthoringTestProject Project;
    const FAssetId First = WriteData(Project, "First.toml");
    const FAssetId Second = WriteData(Project, "Second.toml");
    REQUIRE(Project.Run("asset.move First,Second,Rock --folder=Moved").IsOk());
    CHECK(GetPlace(Project, First) == "Moved/First.toml");
    CHECK(GetPlace(Project, Second) == "Moved/Second.toml");
    CHECK(GetPlace(Project, Project.RockId) == "Moved/Rock/Rock.prefab");
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(GetPlace(Project, First) == "First.toml");
    CHECK(GetPlace(Project, Second) == "Second.toml");
    CHECK(GetPlace(Project, Project.RockId) == "Prefabs/Rock/Rock.prefab");
    CHECK(Project.Run("asset.undo").IsError());
}

TEST_CASE("A move that cannot finish leaves every file where it was")
{
    MAuthoringTestProject Project;
    const FAssetId First = WriteData(Project, "First.toml");
    const FAssetId Second = WriteData(Project, "Second.toml");
    (void)WriteData(Project, "Full/Second.toml");
    CHECK(Project.Run(FString::Format("asset.move {},{} --folder=Full", First.ToString(), Second.ToString())).IsError());
    REQUIRE(Project.Registry->Rescan().IsOk());
    CHECK(GetPlace(Project, First) == "First.toml");
    CHECK(GetPlace(Project, Second) == "Second.toml");
    CHECK(Project.History.Done.IsEmpty());

    // A .meta that another program took away stops the move of its file too
    REQUIRE(FFileSystem::DeleteFile(FPath::Combine(Project.Content, "First.toml.meta")).IsOk());
    CHECK(Project.Run("asset.rename First --name=Other").IsError());
    CHECK(FFileSystem::Exists(FPath::Combine(Project.Content, "First.toml")));
}

TEST_CASE("A name may change only its capitals, for a file and for a prefab")
{
    MAuthoringTestProject Project;
    const FAssetId Id = WriteData(Project, "Speeds.toml");
    REQUIRE(Project.Run("asset.rename Speeds --name=SPEEDS").IsOk());
    CHECK(GetPlace(Project, Id) == "SPEEDS.toml");
    REQUIRE(Project.Run("asset.rename Rock --name=ROCK").IsOk());
    CHECK(GetPlace(Project, Project.RockId) == "Prefabs/ROCK/ROCK.prefab");
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(GetPlace(Project, Project.RockId) == "Prefabs/Rock/Rock.prefab");
}

TEST_CASE("A copy can go to another folder, and undo takes it away")
{
    MAuthoringTestProject Project;
    const TResult<FCommandResult> Copied = Project.Run("asset.duplicate Rock --folder=Copies");
    REQUIRE(Copied.IsOk());
    CHECK(GetPlace(Project, FAssetId(Copied->Asset)) == "Copies/Rock/Rock.prefab");
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(GetPlace(Project, FAssetId(Copied->Asset)).IsEmpty());
    REQUIRE(Project.Run("asset.redo").IsOk());
    CHECK(GetPlace(Project, FAssetId(Copied->Asset)) == "Copies/Rock/Rock.prefab");
}

TEST_CASE("A folder moves, and is deleted and brought back, with everything in it")
{
    MAuthoringTestProject Project;
    const FAssetId Id = WriteData(Project, "Data/Deep/Speeds.toml");
    REQUIRE(Project.Run("folder.create Empty").IsOk());
    CHECK(Project.Run("folder.create Empty").IsError());
    REQUIRE(Project.Run("folder.move Data --to=Empty/Data").IsOk());
    CHECK(GetPlace(Project, Id) == "Empty/Data/Deep/Speeds.toml");
    CHECK(Project.Run("folder.move Empty --to=Empty/Data/Empty").IsError());
    REQUIRE(Project.Run("folder.delete Empty").IsOk());
    CHECK(GetPlace(Project, Id).IsEmpty());
    REQUIRE(Project.Run("asset.undo").IsOk());
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(GetPlace(Project, Id) == "Data/Deep/Speeds.toml");
    CHECK(Project.Run("folder.move Prefabs/Rock --to=Stone").IsError());
    CHECK(Project.Run("folder.delete Content").IsError());
}

TEST_CASE("A prefab that is open stays where it is, also inside a folder that moves")
{
    MAuthoringTestProject Project;
    REQUIRE(Project.Run("prefab.edit Rock").IsOk());
    CHECK(Project.Run("asset.move Rock --folder=Moved").IsError());
    CHECK(Project.Run("folder.move Prefabs --to=Moved").IsError());
    CHECK(GetPlace(Project, Project.RockId) == "Prefabs/Rock/Rock.prefab");
}
