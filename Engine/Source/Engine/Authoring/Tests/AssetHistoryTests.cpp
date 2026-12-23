#include "AssetImport/Library/FAssetImporter.h"
#include "Commands/Library/FAssetChangeFile.h"
#include "MAuthoringTestProject.h"

/** Writes a data asset at Path in Content; its id */
static FAssetId WriteData(MAuthoringTestProject& Project, FStringView Path)
{
    const FAssetId Id = MAuthoringTestProject::WriteAsset(FPath::Combine(Project.Content, Path), "Data", "Value = 1\n");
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
    const FAssetId Id = WriteData(Project, "Data/Speeds.asset");
    REQUIRE(Project.Run("asset.delete Speeds").IsOk());
    CHECK(GetPlace(Project, Id).IsEmpty());
    const TResult<FCommandResult> Undone = Project.Run("asset.undo");
    REQUIRE(Undone.IsOk());
    CHECK(Undone->Message == "Undid Delete Speeds.");
    CHECK(GetPlace(Project, Id) == "Data/Speeds.asset");
    REQUIRE(Project.Run("asset.redo").IsOk());
    CHECK(GetPlace(Project, Id).IsEmpty());
}

TEST_CASE("Several assets move and come back as one step")
{
    MAuthoringTestProject Project;
    const FAssetId First = WriteData(Project, "First.asset");
    const FAssetId Second = WriteData(Project, "Second.asset");
    REQUIRE(Project.Run("asset.move First,Second,Rock --folder=Moved").IsOk());
    CHECK(GetPlace(Project, First) == "Moved/First.asset");
    CHECK(GetPlace(Project, Second) == "Moved/Second.asset");
    CHECK(GetPlace(Project, Project.RockId) == "Moved/Rock.asset");
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(GetPlace(Project, First) == "First.asset");
    CHECK(GetPlace(Project, Second) == "Second.asset");
    CHECK(GetPlace(Project, Project.RockId) == "Prefabs/Rock.asset");
    CHECK(Project.Run("asset.undo").IsError());
}

TEST_CASE("A move that cannot finish leaves every file where it was")
{
    MAuthoringTestProject Project;
    const FAssetId First = WriteData(Project, "First.asset");
    const FAssetId Second = WriteData(Project, "Second.asset");
    (void)WriteData(Project, "Full/Second.asset");
    CHECK(Project.Run(FString::Format("asset.move {},{} --folder=Full", First.ToString(), Second.ToString())).IsError());
    REQUIRE(Project.Registry->Rescan().IsOk());
    CHECK(GetPlace(Project, First) == "First.asset");
    CHECK(GetPlace(Project, Second) == "Second.asset");
    CHECK(Project.History.Done.IsEmpty());
}

/** What a start of a tool does after a crash */
static void Restart(MAuthoringTestProject& Project)
{
    REQUIRE(FAssetImporter::ImportNewFiles(Project.Content, Project.AssetTypes).IsOk());
    REQUIRE(Project.Registry->Rescan().IsOk());
}

/** Moves Path of Content to Target of Content, as a change under way does */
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
    for (int32 Cut = 0; Cut <= 2; ++Cut)
    {
        CAPTURE(Cut);
        MAuthoringTestProject Project;
        const FAssetId First = WriteData(Project, "First.asset");
        const FAssetId Second = WriteData(Project, "Second.asset");
        const TArray<FAssetMove> Moves = {MakeMove(Project, "First.asset", "To/First.asset", EAssetMoveType::File),
            MakeMove(Project, "Second.asset", "To/Second.asset", EAssetMoveType::File)};
        REQUIRE(FAssetChangeFile::Write(Project.Content, Moves).IsOk());
        static constexpr FStringView Files[] = {"First.asset", "Second.asset"};
        for (int32 Index = 0; Index < Cut; ++Index)
        {
            MoveInContent(Project, Files[Index], FPath::Combine("To", Files[Index]));
        }
        Restart(Project);
        CHECK(GetPlace(Project, First) == "First.asset");
        CHECK(GetPlace(Project, Second) == "Second.asset");

        // The record is gone, so the same move can be made
        REQUIRE(Project.Run("asset.move First,Second --folder=To").IsOk());
        Restart(Project);
        CHECK(GetPlace(Project, First) == "To/First.asset");
        CHECK(GetPlace(Project, Second) == "To/Second.asset");
    }
}

TEST_CASE("A prefab whose new name a crash cuts off keeps its name and its id")
{
    for (int32 Cut = 0; Cut <= 1; ++Cut)
    {
        CAPTURE(Cut);
        MAuthoringTestProject Project;
        const TArray<FAssetMove> Moves = {MakeMove(Project, "Prefabs/Rock.asset", "Prefabs/Stone.asset", EAssetMoveType::File)};
        REQUIRE(FAssetChangeFile::Write(Project.Content, Moves).IsOk());
        if (Cut == 1)
        {
            MoveInContent(Project, "Prefabs/Rock.asset", "Prefabs/Stone.asset");
        }
        Restart(Project);
        CHECK(GetPlace(Project, Project.RockId) == "Prefabs/Rock.asset");
        CHECK_FALSE(FFileSystem::Exists(FPath::Combine(Project.Content, "Prefabs/Stone.asset")));
    }
}

TEST_CASE("A replaced file that a crash cuts off is the old one again, and the half copy is kept apart")
{
    MAuthoringTestProject Project;
    const FAssetId Id = WriteData(Project, "Speeds.asset");
    const FAssetMove Old = MakeMove(Project, "Speeds.asset", "../Saved/Deleted/Speeds.asset", EAssetMoveType::File);
    FAssetMove New;
    New.After = FPath::Combine(Project.Content, "Speeds.asset");
    const TArray<FAssetMove> Moves = {Old, New};
    REQUIRE(FAssetChangeFile::Write(Project.Content, Moves).IsOk());
    MoveInContent(Project, "Speeds.asset", "../Saved/Deleted/Speeds.asset");
    REQUIRE(FFileSystem::WriteTextFile(New.After, "Val").IsOk());
    Restart(Project);
    CHECK(GetPlace(Project, Id) == "Speeds.asset");
    CHECK(FAssetFile::LoadText(New.After).GetValue() == "Value = 1\n");
    CHECK(FFileSystem::ReadTextFile(FPath::Combine(Project.Directory, "Saved/Deleted/Speeds_2.asset")).GetValue() == "Val");
}

TEST_CASE("Files that were deleted under the same name come back one by one")
{
    MAuthoringTestProject Project;
    TArray<FAssetId> Ids;
    for (int32 Round = 0; Round < 3; ++Round)
    {
        Ids.Add(WriteData(Project, "Speeds.asset"));
        REQUIRE(Project.Run("asset.delete Speeds").IsOk());
    }
    for (int32 Round = 2; Round >= 0; --Round)
    {
        // The name is free only when the one before it is away again
        REQUIRE(Project.Run("asset.undo").IsOk());
        CHECK(GetPlace(Project, Ids[Round]) == "Speeds.asset");
        REQUIRE(Project.Registry->Rescan().IsOk());
        MoveInContent(Project, "Speeds.asset", FString::Format("Back{}.asset", Round));
    }
}

TEST_CASE("A delete whose name is taken stays in the history until the name is free")
{
    MAuthoringTestProject Project;
    const FAssetId Deleted = WriteData(Project, "Speeds.asset");
    REQUIRE(Project.Run("asset.delete Speeds").IsOk());
    const FAssetId Taken = WriteData(Project, "Speeds.asset");
    CHECK(Project.Run("asset.undo").IsError());
    CHECK(Project.Run("asset.undo").IsError());
    Restart(Project);
    CHECK(GetPlace(Project, Taken) == "Speeds.asset");
    CHECK(GetPlace(Project, Deleted).IsEmpty());

    MoveInContent(Project, "Speeds.asset", "Other.asset");
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(GetPlace(Project, Deleted) == "Speeds.asset");
    CHECK(GetPlace(Project, Taken) == "Other.asset");
}

TEST_CASE("A name may change only its capitals, for a file and for a prefab")
{
    MAuthoringTestProject Project;
    const FAssetId Id = WriteData(Project, "Speeds.asset");
    REQUIRE(Project.Run("asset.rename Speeds --name=SPEEDS").IsOk());
    CHECK(GetPlace(Project, Id) == "SPEEDS.asset");
    REQUIRE(Project.Run("asset.rename Rock --name=ROCK").IsOk());
    CHECK(GetPlace(Project, Project.RockId) == "Prefabs/ROCK.asset");
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(GetPlace(Project, Project.RockId) == "Prefabs/Rock.asset");
}

TEST_CASE("A copy can go to another folder, and undo takes it away")
{
    MAuthoringTestProject Project;
    const TResult<FCommandResult> Copied = Project.Run("asset.duplicate Rock --folder=Copies");
    REQUIRE(Copied.IsOk());
    CHECK(GetPlace(Project, FAssetId(Copied->Asset)) == "Copies/Rock.asset");
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(GetPlace(Project, FAssetId(Copied->Asset)).IsEmpty());
    REQUIRE(Project.Run("asset.redo").IsOk());
    CHECK(GetPlace(Project, FAssetId(Copied->Asset)) == "Copies/Rock.asset");
}

TEST_CASE("A folder moves, and is deleted and brought back, with everything in it")
{
    MAuthoringTestProject Project;
    const FAssetId Id = WriteData(Project, "Data/Deep/Speeds.asset");
    REQUIRE(Project.Run("folder.create Empty").IsOk());
    CHECK(Project.Run("folder.create Empty").IsError());
    REQUIRE(Project.Run("folder.move Data --to=Empty/Data").IsOk());
    CHECK(GetPlace(Project, Id) == "Empty/Data/Deep/Speeds.asset");
    CHECK(Project.Run("folder.move Empty --to=Empty/Data/Empty").IsError());
    REQUIRE(Project.Run("folder.delete Empty").IsOk());
    CHECK(GetPlace(Project, Id).IsEmpty());
    REQUIRE(Project.Run("asset.undo").IsOk());
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(GetPlace(Project, Id) == "Data/Deep/Speeds.asset");
    CHECK(Project.Run("folder.move Prefabs/Rock --to=Stone").IsError());
    CHECK(Project.Run("folder.delete Content").IsError());
}

TEST_CASE("The folder with the entities of a prefab moves and goes only with the prefab, and other folders in it are free")
{
    MAuthoringTestProject Project;
    const FString Own = Project.RockId.ToString();
    const FString Entities = MAuthoringTestProject::GetEntities(Project.GetPrefabFile("Rock"));
    const FAssetId Id = WriteData(Project, FString::Format("{}/Data/Speeds.asset", Own));
    const TResult<FCommandResult> Deleted = Project.Run(FString::Format("folder.delete {}", Own));
    REQUIRE(Deleted.IsError());
    CHECK(Deleted.GetError().Message.Contains("Content/Prefabs/Rock"));
    CHECK(Project.Run(FString::Format("folder.delete {}/__Entities__", Own)).IsError());
    CHECK(Project.Run(FString::Format("folder.move {} --to=Stone", Own.ToUpper())).IsError());
    CHECK(FFileSystem::ListFiles(Entities, false).GetValue().Num() == 2);

    REQUIRE(Project.Run(FString::Format("folder.move {}/Data --to=Data", Own)).IsOk());
    CHECK(GetPlace(Project, Id) == "Data/Speeds.asset");
}

TEST_CASE("A prefab that is open stays where it is, also inside a folder that moves")
{
    MAuthoringTestProject Project;
    REQUIRE(Project.Run("prefab.edit Rock").IsOk());
    CHECK(Project.Run("asset.move Rock --folder=Moved").IsError());
    CHECK(Project.Run("folder.move Prefabs --to=Moved").IsError());
    CHECK(GetPlace(Project, Project.RockId) == "Prefabs/Rock.asset");
}
