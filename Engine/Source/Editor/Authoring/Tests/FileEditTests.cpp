#include "Authoring/Transactions/Libraries/LFileEditsLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "MAuthoringTestProject.h"

TEST_CASE("A change of a file is undone and done again, and one that changed nothing is not kept")
{
    MAuthoringTestProject Project;
    const FString File = LPathLibrary::Combine(Project.Content, "Danger.material");
    REQUIRE(LFileSystemLibrary::WriteTextFile(File, "new").IsOk());

    const int32 Done = Project.Transactions.GetDoneCount();
    LFileEditsLibrary::Record(Project.Transactions, "Change Danger", EChangeSource::Editor, {FFileEdit(File, "new", "new")});
    CHECK(Project.Transactions.GetDoneCount() == Done);

    LFileEditsLibrary::Record(Project.Transactions, "Change Danger", EChangeSource::Editor, {FFileEdit(File, "old", "new")});
    REQUIRE(Project.Transactions.GetDoneCount() == Done + 1);
    CHECK(Project.Transactions.GetInfo(Done).Title == "Change Danger");
    REQUIRE(Project.Transactions.Undo().IsOk());
    CHECK(*LFileSystemLibrary::ReadTextFile(File) == "old");
    REQUIRE(Project.Transactions.Redo().IsOk());
    CHECK(*LFileSystemLibrary::ReadTextFile(File) == "new");
}

TEST_CASE("Undo leaves a file alone that another program changed since")
{
    MAuthoringTestProject Project;
    const FString File = LPathLibrary::Combine(Project.Content, "Danger.material");
    LFileEditsLibrary::Record(Project.Transactions, "Change Danger", EChangeSource::Editor, {FFileEdit(File, "old", "new")});
    REQUIRE(LFileSystemLibrary::WriteTextFile(File, "by hand").IsOk());
    const int32 Done = Project.Transactions.GetDoneCount();
    CHECK(Project.Transactions.Undo().IsError());
    CHECK(*LFileSystemLibrary::ReadTextFile(File) == "by hand");
    CHECK(Project.Transactions.GetDoneCount() == Done);
}

TEST_CASE("Many files written at the same time all change, or none when one of them cannot be written")
{
    const MAuthoringTestProject Project;
    MJobSystem Jobs(3);
    TArray<FFileEdit> Edits;
    for (int32 Index = 0; Index < 40; ++Index)
    {
        const FString File = LPathLibrary::Combine(Project.Content, FString::Format("File{}.material", Index));
        REQUIRE(LFileSystemLibrary::WriteTextFile(File, FString::Format("old {}", Index)).IsOk());
        Edits.Add(FFileEdit(File, FString::Format("old {}", Index), FString::Format("new {}", Index)));
    }
    const auto CheckAll = [&Edits](bool bAfter)
    {
        for (const FFileEdit& Edit : Edits)
        {
            CHECK(*LFileSystemLibrary::ReadTextFile(Edit.Path) == (bAfter ? Edit.After : Edit.Before));
        }
    };
    REQUIRE(LFileEditsLibrary::Write(Edits, false, &Jobs).IsOk());
    CheckAll(true);
    REQUIRE(LFileEditsLibrary::Write(Edits, true, &Jobs).IsOk());
    CheckAll(false);

    // The data of an asset file that is not there has no place to go
    TArray<FFileEdit> Failing = Edits;
    Failing.Insert(FFileEdit(LPathLibrary::Combine(Project.Content, "Missing.asset"), "old", "new"), 20);
    CHECK(LFileEditsLibrary::Write(Failing, false, &Jobs).IsError());
    CheckAll(false);
    CHECK(LFileEditsLibrary::Write(Failing, false).IsError());
    CheckAll(false);
}
