#include "MAuthoringTestProject.h"
#include "Transactions/Library/FFileEdits.h"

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
