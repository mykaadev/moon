#include "Jobs/MJobSystem.h"
#include "MAuthoringTestProject.h"
#include "Transactions/Library/FFileEdits.h"

/** Gives the data asset Id the text After as the change Title */
static TResult<FString> ChangeData(MAuthoringTestProject& Project, FAssetId Id, FStringView After, FStringView Title = "")
{
    return FFileEdits::ChangeAsset(Project.Transactions, *Project.Registry, Title, Id, FAssetsAssetTypes::Data, [After](const FString&)
    {
        return FString(After);
    });
}

TEST_CASE("A change of a file is undone and done again, and one that changed nothing is not kept")
{
    MAuthoringTestProject Project;
    const FString File = FPath::Combine(Project.Content, "Danger.material");
    REQUIRE(FFileSystem::WriteTextFile(File, "new").IsOk());

    const int32 Done = Project.Transactions.GetDoneCount();
    FFileEdits::Record(Project.Transactions, "Change Danger", EChangeSource::Editor, {FFileEdit(File, "new", "new")});
    CHECK(Project.Transactions.GetDoneCount() == Done);

    FFileEdits::Record(Project.Transactions, "Change Danger", EChangeSource::Editor, {FFileEdit(File, "old", "new")});
    REQUIRE(Project.Transactions.GetDoneCount() == Done + 1);
    CHECK(Project.Transactions.GetInfo(Done).Title == "Change Danger");
    REQUIRE(Project.Transactions.Undo().IsOk());
    CHECK(*FFileSystem::ReadTextFile(File) == "old");
    REQUIRE(Project.Transactions.Redo().IsOk());
    CHECK(*FFileSystem::ReadTextFile(File) == "new");
}

TEST_CASE("Undo leaves a file alone that another program changed since")
{
    MAuthoringTestProject Project;
    const FString File = FPath::Combine(Project.Content, "Danger.material");
    FFileEdits::Record(Project.Transactions, "Change Danger", EChangeSource::Editor, {FFileEdit(File, "old", "new")});
    REQUIRE(FFileSystem::WriteTextFile(File, "by hand").IsOk());
    const int32 Done = Project.Transactions.GetDoneCount();
    CHECK(Project.Transactions.Undo().IsError());
    CHECK(*FFileSystem::ReadTextFile(File) == "by hand");
    CHECK(Project.Transactions.GetDoneCount() == Done);
}

TEST_CASE("The change of an asset is undone and done again after the asset got another name")
{
    MAuthoringTestProject Project;
    const FString Old = FPath::Combine(Project.Content, "Speeds.asset");
    const FString New = FPath::Combine(Project.Content, "Fast.asset");
    const FAssetId Id = MAuthoringTestProject::WriteAsset(Old, "Data", "Value = 1\n");
    REQUIRE(Project.Registry->Rescan().IsOk());
    REQUIRE(ChangeData(Project, Id, "Value = 2\n").IsOk());
    REQUIRE(Project.Run("asset.rename Speeds --name=Fast").IsOk());

    // Only the change, while the asset keeps its new name
    REQUIRE(Project.Transactions.Undo().IsOk());
    CHECK(*FAssetFile::LoadText(New) == "Value = 1\n");
    REQUIRE(Project.Transactions.Redo().IsOk());
    CHECK(*FAssetFile::LoadText(New) == "Value = 2\n");
    CHECK_FALSE(FFileSystem::IsFile(Old));

    // The name first, then the change
    REQUIRE(Project.Run("asset.undo").IsOk());
    REQUIRE(Project.Transactions.Undo().IsOk());
    CHECK(*FAssetFile::LoadText(Old) == "Value = 1\n");
    CHECK_FALSE(FFileSystem::IsFile(New));
}

TEST_CASE("A change of an asset's data keeps its head, and is named after the asset or by its title")
{
    MAuthoringTestProject Project;
    const FString File = FPath::Combine(Project.Content, "Speeds.asset");
    const FAssetId Id = MAuthoringTestProject::WriteAsset(File, "Data", "Value = 1\n");
    REQUIRE(Project.Registry->Rescan().IsOk());
    const FString Head = *FAssetFile::LoadHead(File);
    const TResult<FString> Saved = FFileEdits::ChangeAsset(
        Project.Transactions, *Project.Registry, "", Id, FAssetsAssetTypes::Data, [](const FString& Before)
    {
        return FString::Format("# Kept\n{}", Before);
    });
    REQUIRE(Saved.IsOk());
    CHECK(*Saved == "Saved Speeds.");
    CHECK(*FAssetFile::LoadText(File) == "# Kept\nValue = 1\n");
    CHECK(*FAssetFile::LoadHead(File) == Head);
    REQUIRE(ChangeData(Project, Id, "Value = 2\n", "Turn Speeds").IsOk());
    REQUIRE(Project.Transactions.GetDoneCount() == 2);
    CHECK(Project.Transactions.GetInfo(0).Title == "Change Speeds");
    CHECK(Project.Transactions.GetInfo(1).Title == "Turn Speeds");
}

TEST_CASE("A change of an asset's head keeps its data, and is undone after the asset got another name")
{
    MAuthoringTestProject Project;
    const FString Old = FPath::Combine(Project.Content, "Speeds.asset");
    const FString New = FPath::Combine(Project.Content, "Fast.asset");
    const FAssetId Id = MAuthoringTestProject::WriteAsset(Old, "Data", "Value = 1\n");
    REQUIRE(Project.Registry->Rescan().IsOk());
    const FString Whole = *FFileSystem::ReadTextFile(Old);
    FAssetMeta Expected = FAssetFile::LoadMetaOf(Old);
    Expected.Source = "Speeds #~ data.csv";
    REQUIRE(FFileEdits::ChangeAssetHead(Project.Transactions, *Project.Registry, "Source of Speeds", Id, [](FAssetMeta& Meta)
    {
        Meta.Source = "Speeds #~ data.csv";
    }).IsOk());
    CHECK(*FFileSystem::ReadTextFile(Old) == FAssetFile::MakeText(Expected, "Value = 1\n"));
    REQUIRE(Project.Run("asset.rename Speeds --name=Fast").IsOk());
    REQUIRE(Project.Transactions.Undo().IsOk());
    CHECK(*FFileSystem::ReadTextFile(New) == Whole);
}

TEST_CASE("A change that an asset cannot take says why, and leaves its file and the history alone")
{
    MAuthoringTestProject Project;
    const FString Own = FPath::Combine(Project.Content, "Speeds.asset");
    const FString Linked = FPath::Combine(Project.ModuleContent, "Values.asset");
    const FAssetId OwnId = MAuthoringTestProject::WriteAsset(Own, "Data", "Value = 1\n");
    const FAssetId LinkedId = MAuthoringTestProject::WriteAsset(Linked, "Data", "Value = 1\n");
    REQUIRE(Project.Registry->Rescan().IsOk());

    CHECK(ChangeData(Project, FAssetId::New(), "Value = 2\n").GetError().Message == "The asset is gone.");
    CHECK(ChangeData(Project, LinkedId, "Value = 2\n").GetError().Message.Contains("belongs to the module Kit"));
    CHECK(ChangeData(Project, Project.RockId, "Value = 2\n").GetError().Message.Contains("not a Data"));
    const TResult<FString> Refused = FFileEdits::ChangeAsset(
        Project.Transactions, *Project.Registry, "", OwnId, FAssetsAssetTypes::Data, [](const FString&) -> TResult<FString>
    {
        return MakeError("It has no name.");
    });
    CHECK(Refused.GetError().Message == "It has no name.");
    CHECK(*FAssetFile::LoadText(Own) == "Value = 1\n");
    CHECK(*FAssetFile::LoadText(Linked) == "Value = 1\n");
    CHECK(Project.Transactions.Num() == 0);
}

TEST_CASE("Many files written at the same time all change, or none when one of them cannot be written")
{
    const MAuthoringTestProject Project;
    MJobSystem Jobs(3);
    TArray<FFileEdit> Edits;
    for (int32 Index = 0; Index < 40; ++Index)
    {
        const FString File = FPath::Combine(Project.Content, FString::Format("File{}.material", Index));
        REQUIRE(FFileSystem::WriteTextFile(File, FString::Format("old {}", Index)).IsOk());
        Edits.Add(FFileEdit(File, FString::Format("old {}", Index), FString::Format("new {}", Index)));
    }
    const auto CheckAll = [&Edits](bool bAfter)
    {
        for (const FFileEdit& Edit : Edits)
        {
            CHECK(*FFileSystem::ReadTextFile(Edit.Path) == (bAfter ? Edit.After : Edit.Before));
        }
    };
    REQUIRE(FFileEdits::Write(Edits, false, &Jobs).IsOk());
    CheckAll(true);
    REQUIRE(FFileEdits::Write(Edits, true, &Jobs).IsOk());
    CheckAll(false);

    // The data of an asset file that is not there has no place to go
    TArray<FFileEdit> Failing = Edits;
    Failing.Insert(FFileEdit(FPath::Combine(Project.Content, "Missing.asset"), "old", "new"), 20);
    CHECK(FFileEdits::Write(Failing, false, &Jobs).IsError());
    CheckAll(false);
    CHECK(FFileEdits::Write(Failing, false).IsError());
    CheckAll(false);
}
