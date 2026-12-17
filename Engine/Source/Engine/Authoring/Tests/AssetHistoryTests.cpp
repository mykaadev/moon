#include "AssetImport/Library/FAssetImporter.h"
#include "Commands/Library/FAssetChangeFile.h"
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

/** What a start of a tool does after a crash: files without a .meta become new assets, and the folder is read */
static void Restart(MAuthoringTestProject& Project)
{
    REQUIRE(FAssetImporter::ImportNewFiles(Project.Content, Project.AssetTypes).IsOk());
    REQUIRE(Project.Registry->Rescan().IsOk());
}

/** Moves Path of Content to Target of Content, when it is there, as a change that is under way does */
static void MoveInContent(const MAuthoringTestProject& Project, FStringView Path, FStringView Target)
{
    const FString To = FPath::Combine(Project.Content, Target);
    REQUIRE(FFileSystem::CreateDirectories(FPath::GetDirectory(To)).IsOk());
    REQUIRE(FFileSystem::Move(FPath::Combine(Project.Content, Path), To).IsOk());
}

/** A move in Content, with whole paths */
static FAssetMove MakeMove(const MAuthoringTestProject& Project, FStringView Before, FStringView After, EAssetMoveType Type)
{
    return FAssetMove(FPath::Combine(Project.Content, Before), FPath::Combine(Project.Content, After), Type);
}

TEST_CASE("A move that a crash cuts off at any point is taken back at the next start")
{
    // Cut off before anything moved, after each file, and after all of them
    for (int32 Cut = 0; Cut <= 4; ++Cut)
    {
        CAPTURE(Cut);
        MAuthoringTestProject Project;
        const FAssetId First = WriteData(Project, "First.toml");
        const FAssetId Second = WriteData(Project, "Second.toml");
        const TArray<FAssetMove> Moves = {MakeMove(Project, "First.toml", "To/First.toml", EAssetMoveType::File),
            MakeMove(Project, "Second.toml", "To/Second.toml", EAssetMoveType::File)};
        REQUIRE(FAssetChangeFile::Write(Project.Content, Moves).IsOk());
        static constexpr FStringView Files[] = {"First.toml", "First.toml.meta", "Second.toml", "Second.toml.meta"};
        for (int32 Index = 0; Index < Cut; ++Index)
        {
            MoveInContent(Project, Files[Index], FPath::Combine("To", Files[Index]));
        }
        Restart(Project);
        CHECK(GetPlace(Project, First) == "First.toml");
        CHECK(GetPlace(Project, Second) == "Second.toml");

        // The record is gone, so the same move can be made
        REQUIRE(Project.Run("asset.move First,Second --folder=To").IsOk());
        Restart(Project);
        CHECK(GetPlace(Project, First) == "To/First.toml");
        CHECK(GetPlace(Project, Second) == "To/Second.toml");
    }
}

TEST_CASE("A prefab whose new name a crash cuts off keeps its name and its id")
{
    for (int32 Cut = 0; Cut <= 3; ++Cut)
    {
        CAPTURE(Cut);
        MAuthoringTestProject Project;
        const TArray<FAssetMove> Moves = {
            MakeMove(Project, "Prefabs/Rock/Rock.prefab", "Prefabs/Stone/Stone.prefab", EAssetMoveType::FolderAsset)};
        REQUIRE(FAssetChangeFile::Write(Project.Content, Moves).IsOk());
        static constexpr FStringView Steps[][2] = {{"Prefabs/Rock", "Prefabs/Stone"},
            {"Prefabs/Stone/Rock.prefab", "Prefabs/Stone/Stone.prefab"},
            {"Prefabs/Stone/Rock.prefab.meta", "Prefabs/Stone/Stone.prefab.meta"}};
        for (int32 Index = 0; Index < Cut; ++Index)
        {
            MoveInContent(Project, Steps[Index][0], Steps[Index][1]);
        }
        Restart(Project);
        CHECK(GetPlace(Project, Project.RockId) == "Prefabs/Rock/Rock.prefab");
        CHECK_FALSE(FFileSystem::Exists(FPath::Combine(Project.Content, "Prefabs/Stone")));
    }
}

TEST_CASE("A replaced file that a crash cuts off is the old one again, and the half copy is kept apart")
{
    MAuthoringTestProject Project;
    const FAssetId Id = WriteData(Project, "Speeds.toml");
    const FAssetMove Old = MakeMove(Project, "Speeds.toml", "../Saved/Deleted/Speeds.toml", EAssetMoveType::File);
    FAssetMove New;
    New.After = FPath::Combine(Project.Content, "Speeds.toml");
    const TArray<FAssetMove> Moves = {Old, New};
    REQUIRE(FAssetChangeFile::Write(Project.Content, Moves).IsOk());
    MoveInContent(Project, "Speeds.toml", "../Saved/Deleted/Speeds.toml");
    MoveInContent(Project, "Speeds.toml.meta", "../Saved/Deleted/Speeds.toml.meta");
    REQUIRE(FFileSystem::WriteTextFile(New.After, "Val").IsOk());
    Restart(Project);
    CHECK(GetPlace(Project, Id) == "Speeds.toml");
    CHECK(FFileSystem::ReadTextFile(New.After).GetValue() == "Value = 1\n");
    CHECK(FFileSystem::ReadTextFile(FPath::Combine(Project.Directory, "Saved/Deleted/Speeds_2.toml")).GetValue() == "Val");
}

TEST_CASE("Files that were deleted under the same name come back one by one")
{
    MAuthoringTestProject Project;
    TArray<FAssetId> Ids;
    for (int32 Round = 0; Round < 3; ++Round)
    {
        Ids.Add(WriteData(Project, "Speeds.toml"));
        REQUIRE(Project.Run("asset.delete Speeds").IsOk());
    }
    for (int32 Round = 2; Round >= 0; --Round)
    {
        // The name is free only when the one before it is away again
        REQUIRE(Project.Run("asset.undo").IsOk());
        CHECK(GetPlace(Project, Ids[Round]) == "Speeds.toml");
        REQUIRE(Project.Registry->Rescan().IsOk());
        MoveInContent(Project, "Speeds.toml", FString::Format("Back{}.toml", Round));
        MoveInContent(Project, "Speeds.toml.meta", FString::Format("Back{}.toml.meta", Round));
    }
}

TEST_CASE("A delete whose name is taken stays in the history until the name is free")
{
    MAuthoringTestProject Project;
    const FAssetId Deleted = WriteData(Project, "Speeds.toml");
    REQUIRE(Project.Run("asset.delete Speeds").IsOk());
    const FAssetId Taken = WriteData(Project, "Speeds.toml");
    CHECK(Project.Run("asset.undo").IsError());
    CHECK(Project.Run("asset.undo").IsError());
    Restart(Project);
    CHECK(GetPlace(Project, Taken) == "Speeds.toml");
    CHECK(GetPlace(Project, Deleted).IsEmpty());

    MoveInContent(Project, "Speeds.toml", "Other.toml");
    MoveInContent(Project, "Speeds.toml.meta", "Other.toml.meta");
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(GetPlace(Project, Deleted) == "Speeds.toml");
    CHECK(GetPlace(Project, Taken) == "Other.toml");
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
