#include "Authoring/AssetImport/Libraries/LAssetImporterLibrary.h"
#include "Authoring/Commands/Libraries/LAssetChangeFileLibrary.h"
#include "MAuthoringTestProject.h"

/** Writes a data asset at Path in Content; its id */
static FAssetId WriteData(MAuthoringTestProject& Project, FStringView Path)
{
    const FAssetId Id = MAuthoringTestProject::WriteAsset(LPathLibrary::Combine(Project.Content, Path), "Data", "Value = 1\n");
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
    REQUIRE(LAssetImporterLibrary::ImportNewFiles(Project.Content, Project.AssetTypes).IsOk());
    REQUIRE(Project.Registry->Rescan().IsOk());
}

/** Moves Path of Content to Target of Content, as a change under way does */
static void MoveInContent(const MAuthoringTestProject& Project, FStringView Path, FStringView Target)
{
    const FString To = LPathLibrary::Combine(Project.Content, Target);
    REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(To)).IsOk());
    REQUIRE(LFileSystemLibrary::Move(LPathLibrary::Combine(Project.Content, Path), To).IsOk());
}

/** A move in Content, with whole paths */
static FAssetMove MakeMove(const MAuthoringTestProject& Project, FStringView Before, FStringView After, EAssetMoveType Type)
{
    return FAssetMove(LPathLibrary::Combine(Project.Content, Before), LPathLibrary::Combine(Project.Content, After), Type);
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
        REQUIRE(LAssetChangeFileLibrary::Write(Project.Content, Moves).IsOk());
        static constexpr FStringView Files[] = {"First.asset", "Second.asset"};
        for (int32 Index = 0; Index < Cut; ++Index)
        {
            MoveInContent(Project, Files[Index], LPathLibrary::Combine("To", Files[Index]));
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

/** The record of the asset file change that is under way */
static FString GetRecord(const MAuthoringTestProject& Project)
{
    return LPathLibrary::Combine(Project.Directory, "Saved/AssetChange.toml");
}

TEST_CASE("Moves that are written down one by one are all taken back, also when a crash cuts off the last one")
{
    MAuthoringTestProject Project;
    const FAssetId First = WriteData(Project, "First.asset");
    const FAssetId Second = WriteData(Project, "Second.asset");
    const TArray<FAssetMove> Moves = {MakeMove(Project, "First.asset", "To/First.asset", EAssetMoveType::File)};
    REQUIRE(LAssetChangeFileLibrary::Write(Project.Content, Moves).IsOk());
    const int32 FirstLength = LFileSystemLibrary::ReadTextFile(GetRecord(Project)).GetValue().Len();
    REQUIRE(LAssetChangeFileLibrary::Append(
        Project.Content, MakeMove(Project, "Second.asset", "To/Second.asset", EAssetMoveType::File)).IsOk());
    const FString Record = LFileSystemLibrary::ReadTextFile(GetRecord(Project)).GetValue();
    MoveInContent(Project, "First.asset", "To/First.asset");
    MoveInContent(Project, "Second.asset", "To/Second.asset");
    Restart(Project);
    CHECK(GetPlace(Project, First) == "First.asset");
    CHECK(GetPlace(Project, Second) == "Second.asset");

    // A move is made only after the whole of its record is written
    for (int32 Length = FirstLength; Length < Record.Len(); ++Length)
    {
        CAPTURE(Length);
        REQUIRE(LFileSystemLibrary::WriteTextFile(GetRecord(Project), Record.Left(Length)).IsOk());
        MoveInContent(Project, "First.asset", "To/First.asset");
        REQUIRE(LAssetChangeFileLibrary::TakeBack(Project.Content).IsOk());
        CHECK(LFileSystemLibrary::IsFile(LPathLibrary::Combine(Project.Content, "First.asset")));
        CHECK_FALSE(LFileSystemLibrary::Exists(GetRecord(Project)));
    }
}

TEST_CASE("The record that an editor of before left is taken back, and one that is not whole is told")
{
    MAuthoringTestProject Project;
    const FAssetId First = WriteData(Project, "First.asset");
    const FAssetId Second = WriteData(Project, "Second.asset");
    const FString Before = "[Change]\nBefore = [\"Content/First.asset\", \"Content/Second.asset\"]\n";
    REQUIRE(LFileSystemLibrary::WriteTextFile(GetRecord(Project),
        FString::Format("{}After = [\"Content/To/First.asset\", \"Content/To/Second.asset\"]\nTypes = [\"File\", \"File\"]\n", Before)).IsOk());
    MoveInContent(Project, "First.asset", "To/First.asset");
    MoveInContent(Project, "Second.asset", "To/Second.asset");
    Restart(Project);
    CHECK(GetPlace(Project, First) == "First.asset");
    CHECK(GetPlace(Project, Second) == "Second.asset");
    REQUIRE(LFileSystemLibrary::WriteTextFile(GetRecord(Project), Before).IsOk());
    CHECK(LAssetChangeFileLibrary::TakeBack(Project.Content).IsError());
}

TEST_CASE("A prefab whose new name a crash cuts off keeps its name and its id")
{
    for (int32 Cut = 0; Cut <= 1; ++Cut)
    {
        CAPTURE(Cut);
        MAuthoringTestProject Project;
        const TArray<FAssetMove> Moves = {MakeMove(Project, "Prefabs/Rock.asset", "Prefabs/Stone.asset", EAssetMoveType::File)};
        REQUIRE(LAssetChangeFileLibrary::Write(Project.Content, Moves).IsOk());
        if (Cut == 1)
        {
            MoveInContent(Project, "Prefabs/Rock.asset", "Prefabs/Stone.asset");
        }
        Restart(Project);
        CHECK(GetPlace(Project, Project.RockId) == "Prefabs/Rock.asset");
        CHECK_FALSE(LFileSystemLibrary::Exists(LPathLibrary::Combine(Project.Content, "Prefabs/Stone.asset")));
    }
}

TEST_CASE("A replaced file that a crash cuts off is the old one again, and the half copy is kept apart")
{
    MAuthoringTestProject Project;
    const FAssetId Id = WriteData(Project, "Speeds.asset");
    const FAssetMove Old = MakeMove(Project, "Speeds.asset", "../Saved/Deleted/Speeds.asset", EAssetMoveType::File);
    FAssetMove New;
    New.After = LPathLibrary::Combine(Project.Content, "Speeds.asset");
    const TArray<FAssetMove> Moves = {Old, New};
    REQUIRE(LAssetChangeFileLibrary::Write(Project.Content, Moves).IsOk());
    MoveInContent(Project, "Speeds.asset", "../Saved/Deleted/Speeds.asset");
    REQUIRE(LFileSystemLibrary::WriteTextFile(New.After, "Val").IsOk());
    Restart(Project);
    CHECK(GetPlace(Project, Id) == "Speeds.asset");
    CHECK(LAssetFileLibrary::LoadText(New.After).GetValue() == "Value = 1\n");
    CHECK(LFileSystemLibrary::ReadTextFile(LPathLibrary::Combine(Project.Directory, "Saved/Deleted/Speeds_2.asset")).GetValue() == "Val");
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

TEST_CASE("Two assets whose names differ by a number are deleted together, also when an older one was deleted before")
{
    // The second name counts on from the first, or takes the place that the first counts to
    static constexpr FStringView Orders[] = {"Speeds,Speeds_2,SPEEDS_3", "SPEEDS_3,Speeds_2,Speeds"};
    for (const FStringView Order : Orders)
    {
        CAPTURE(Order);
        MAuthoringTestProject Project;
        const FAssetId Old = WriteData(Project, "Speeds.asset");
        REQUIRE(Project.Run("asset.delete Speeds").IsOk());
        const FAssetId First = WriteData(Project, "Speeds.asset");
        const FAssetId Second = WriteData(Project, "Speeds_2.asset");
        const FAssetId Third = WriteData(Project, "SPEEDS_3.asset");
        for (int32 Round = 0; Round < 2; ++Round)
        {
            REQUIRE(Project.Run(Round == 0 ? FString::Format("asset.delete {}", Order) : FString("asset.redo")).IsOk());
            CHECK(GetPlace(Project, First).IsEmpty());
            CHECK(GetPlace(Project, Second).IsEmpty());
            CHECK(GetPlace(Project, Third).IsEmpty());
            REQUIRE(Project.Run("asset.undo").IsOk());
            CHECK(GetPlace(Project, First) == "Speeds.asset");
            CHECK(GetPlace(Project, Second) == "Speeds_2.asset");
            CHECK(GetPlace(Project, Third) == "SPEEDS_3.asset");
        }

        // The older one is still where its own delete put it
        CHECK(LAssetFileLibrary::LoadMetaOf(LPathLibrary::Combine(Project.Directory, "Saved/Deleted/Speeds.asset")).Id == Old);
    }
}

TEST_CASE("An import of two files whose names differ by a number can be undone, also when an older one was deleted before")
{
    MAuthoringTestProject Project;
    const FAssetId Old = WriteData(Project, "Speeds.asset");
    REQUIRE(Project.Run("asset.delete Speeds").IsOk());
    const FString First = LPathLibrary::Combine(Project.Directory, "Outside/Speeds.toml");
    const FString Second = LPathLibrary::Combine(Project.Directory, "Outside/Speeds_2.toml");
    REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(First)).IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(First, "Fast = 1\n").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(Second, "Fast = 2\n").IsOk());
    REQUIRE(Project.Run(FString::Format("asset.import --file={}|{}", First, Second)).IsOk());
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK_FALSE(LFileSystemLibrary::Exists(LPathLibrary::Combine(Project.Content, "Speeds.asset")));
    CHECK_FALSE(LFileSystemLibrary::Exists(LPathLibrary::Combine(Project.Content, "Speeds_2.asset")));
    REQUIRE(Project.Run("asset.redo").IsOk());
    CHECK(LAssetFileLibrary::LoadText(LPathLibrary::Combine(Project.Content, "Speeds.asset")).GetValue() == "Fast = 1\n");
    CHECK(LAssetFileLibrary::LoadText(LPathLibrary::Combine(Project.Content, "Speeds_2.asset")).GetValue() == "Fast = 2\n");

    // The older step is free again
    REQUIRE(Project.Run("asset.undo").IsOk());
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(GetPlace(Project, Old) == "Speeds.asset");
}

TEST_CASE("Two assets of one name cannot move into one folder")
{
    MAuthoringTestProject Project;
    const FAssetId First = WriteData(Project, "Left/Speeds.asset");
    const FAssetId Second = WriteData(Project, "Right/Speeds.asset");
    const TResult<FCommandResult> Moved =
        Project.Run(FString::Format("asset.move {},{} --folder=Both", First.ToString(), Second.ToString()));
    REQUIRE(Moved.IsError());
    CHECK(Moved.GetError().Message.Contains("exists already"));
    REQUIRE(Project.Registry->Rescan().IsOk());
    CHECK(GetPlace(Project, First) == "Left/Speeds.asset");
    CHECK(GetPlace(Project, Second) == "Right/Speeds.asset");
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

#if defined(_WIN32)
TEST_CASE("A folder named in other capitals is the same folder, with its assets and what uses them")
{
    MAuthoringTestProject Project;
    (void)Project.Place("Rock");
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    const FString Entities = MAuthoringTestProject::GetEntities(Project.GetPrefabFile("Rock"));
    const TResult<FCommandResult> Refused = Project.Run("folder.delete PREFABS");
    REQUIRE(Refused.IsError());
    CHECK(Refused.GetError().Message.Contains("--force"));
    CHECK(GetPlace(Project, Project.RockId) == "Prefabs/Rock.asset");

    // The open scene is in a folder that moves, and a folder goes into itself
    CHECK(Project.Run("folder.move scenes --to=Levels").IsError());
    CHECK(LFileSystemLibrary::IsFile(LPathLibrary::Combine(Project.Content, "Scenes/Arena.asset")));
    const TResult<FCommandResult> Inside = Project.Run("folder.move Prefabs --to=prefabs/New/Old");
    REQUIRE(Inside.IsError());
    CHECK(Inside.GetError().Message.Contains("into itself"));
    CHECK_FALSE(LFileSystemLibrary::Exists(LPathLibrary::Combine(Project.Content, "Prefabs/New")));

    // The entities of the prefab go and come back with its folder
    const TResult<FCommandResult> Deleted = Project.Run("folder.delete --folder=prefabs --force");
    REQUIRE(Deleted.IsOk());
    CHECK(Deleted->Message.Contains("Content/Prefabs with 1 asset"));
    CHECK_FALSE(LFileSystemLibrary::Exists(Entities));
    REQUIRE(Project.Run("asset.undo").IsOk());
    CHECK(GetPlace(Project, Project.RockId) == "Prefabs/Rock.asset");
    CHECK(LFileSystemLibrary::ListFiles(Entities, false).GetValue().Num() == 2);

    // Only its capitals may change
    REQUIRE(Project.Run("folder.move prefabs --to=PREFABS").IsOk());
    CHECK(GetPlace(Project, Project.RockId) == "PREFABS/Rock.asset");
    CHECK(Project.Run("folder.delete Nothing").IsError());
}
#endif

TEST_CASE("An open scene stays where it is after another program changed the capitals of its file")
{
    MAuthoringTestProject Project;
    REQUIRE(Project.Run("scene.saveAs Arena").IsOk());
    const FAssetId Id = Project.Document->GetAssetId();
    REQUIRE(LFileSystemLibrary::Move(LPathLibrary::Combine(Project.Content, "Scenes/Arena.asset"),
        LPathLibrary::Combine(Project.Content, "Scenes/ARENA.asset")).IsOk());
    Project.ReadContentAgain();
    REQUIRE(GetPlace(Project, Id) == "Scenes/ARENA.asset");
    for (const char* Line : {"asset.delete ARENA", "asset.move ARENA --folder=Levels", "folder.delete Scenes", "folder.move Scenes --to=Levels"})
    {
        CAPTURE(Line);
        const TResult<FCommandResult> Refused = Project.Run(Line);
        REQUIRE(Refused.IsError());
        CHECK(Refused.GetError().Message.Contains("is the open scene"));
    }
    CHECK(GetPlace(Project, Id) == "Scenes/ARENA.asset");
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
    CHECK(LFileSystemLibrary::ListFiles(Entities, false).GetValue().Num() == 2);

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
