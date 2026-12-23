#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "FileSystem/Library/FStdPathConversion.h"
#include "FileSystem/MFileWatcher.h"
#include "Misc/Library/FSystem.h"
#include "TestHelpers.h"

#include <doctest/doctest.h>
#include <fstream>

// Helpers for the tests in this file
class FFileWatcherTest final
{
public: // Functions
    FFileWatcherTest() = delete;

    /** Polls until a change shows or a few seconds pass */
    [[nodiscard]] static TArray<FFileChange> PollUntilChanged(MFileWatcher& Watcher)
    {
        for (int32 Try = 0; Try < 60; ++Try)
        {
            TArray<FFileChange> Changes = Watcher.Poll();
            if (!Changes.IsEmpty())
            {
                return Changes;
            }
            FSystem::Sleep(0.05);
        }
        return {};
    }

    /** All changes until none came for longer than the watcher waits, as "+ Path", "* Path" or "- Path" under Root, sorted */
    [[nodiscard]] static TArray<FString> CollectChanges(MFileWatcher& Watcher, FStringView Root)
    {
        TArray<FString> Lines;
        const double Quiet = Watcher.UsesSystemEvents() ? 0.25 : 0.01;
        for (double Waited = 0.0; Waited < Quiet; Waited += 0.02)
        {
            if (!Watcher.UsesSystemEvents())
            {
                Watcher.CompareSoon();
            }
            for (const FFileChange& Change : Watcher.Poll())
            {
                const FStringView Mark = Change.Change == EFileChange::Added ? "+" : Change.Change == EFileChange::Removed ? "-" : "*";
                Lines.Add(FString::Format("{} {}", Mark, Change.Path.RightChop(Root.Len() + 1)));
                Waited = 0.0;
            }
            FSystem::Sleep(0.02);
        }
        Lines.Sort();
        return Lines;
    }

    /** Writes Text as the file Name in Root, with the folders it needs */
    static void Write(FStringView Root, FStringView Name, FStringView Text)
    {
        const FString File = FPath::Combine(Root, Name);
        REQUIRE(FFileSystem::CreateDirectories(FPath::GetDirectory(File)).IsOk());
        REQUIRE(FFileSystem::WriteTextFile(File, Text).IsOk());
    }

    /** Moves From in Root to To in Root */
    static void Move(FStringView Root, FStringView From, FStringView To)
    {
        REQUIRE(FFileSystem::Move(FPath::Combine(Root, From), FPath::Combine(Root, To)).IsOk());
    }
};

TEST_CASE("A file watcher reports files added, changed and removed, in folders made after it started")
{
    // By the system's events where there are some, and by comparing stamps
    for (const bool bCompareStamps : {false, true})
    {
        CAPTURE(bCompareStamps);
        const MTemporaryDirectory Temporary;
        const FString Root = Temporary.GetPath();
        TResult<TUniquePtr<MFileWatcher>> Created = MFileWatcher::Create(Root, bCompareStamps);
        REQUIRE(Created.IsOk());
        MFileWatcher& Watcher = *Created.GetValue();
        CHECK(Watcher.Poll().IsEmpty());

        const FString File = FPath::Normalize(FPath::Combine(Root, "Rock.toml"));
        REQUIRE(FFileSystem::WriteTextFile(File, "Size = 1").IsOk());
        TArray<FFileChange> Changes = FFileWatcherTest::PollUntilChanged(Watcher);
        REQUIRE(Changes.Num() == 1);
        CHECK(Changes[0].Path == File);
        CHECK(Changes[0].Change == EFileChange::Added);

        // A stamp has the file's time and size, so a longer text changes it even within one tick
        REQUIRE(FFileSystem::WriteTextFile(File, "Size = 12345").IsOk());
        Changes = FFileWatcherTest::PollUntilChanged(Watcher);
        REQUIRE(Changes.Num() == 1);
        CHECK(Changes[0].Change == EFileChange::Modified);

        REQUIRE(FFileSystem::DeleteFile(File).IsOk());
        Changes = FFileWatcherTest::PollUntilChanged(Watcher);
        REQUIRE(Changes.Num() == 1);
        CHECK(Changes[0].Change == EFileChange::Removed);

        const FString Inner = FPath::Normalize(FPath::Combine(Root, "Prefabs/Ship/Ship.prefab"));
        REQUIRE(FFileSystem::CreateDirectories(FPath::GetDirectory(Inner)).IsOk());
        REQUIRE(FFileSystem::WriteTextFile(Inner, "[Prefab]").IsOk());
        Changes = FFileWatcherTest::PollUntilChanged(Watcher);
        REQUIRE_FALSE(Changes.IsEmpty());
        CHECK(Changes.Last().Path == Inner);
        CHECK(Changes.Last().Change == EFileChange::Added);
    }
}

#if defined(_WIN32)
TEST_CASE("Windows reports changes by its events, so a poll lists no files")
{
    const MTemporaryDirectory Temporary;
    CHECK(MFileWatcher::Create(Temporary.GetPath()).GetValue()->UsesSystemEvents());
    CHECK_FALSE(MFileWatcher::Create(Temporary.GetPath(), true).GetValue()->UsesSystemEvents());
}

TEST_CASE("A renamed file or folder is the old one gone and the new one there, also when only the case of a letter changed")
{
    for (const bool bCompareStamps : {false, true})
    {
        CAPTURE(bCompareStamps);
        const MTemporaryDirectory Temporary;
        const FString Root = FPath::Normalize(Temporary.GetPath());
        FFileWatcherTest::Write(Root, "Rock.asset", "1");
        FFileWatcherTest::Write(Root, "Trees/Oak.asset", "1");
        FFileWatcherTest::Write(Root, "Trees/Old/Elm.asset", "1");
        FFileWatcherTest::Write(Root, "TreesOnHills.asset", "1");
        const TUniquePtr<MFileWatcher> Watcher = MFileWatcher::Create(Root, bCompareStamps).StealValue();

        FFileWatcherTest::Move(Root, "Rock.asset", "Stone.asset");
        CHECK(FFileWatcherTest::CollectChanges(*Watcher, Root) == TArray<FString>{"+ Stone.asset", "- Rock.asset"});
        FFileWatcherTest::Move(Root, "Stone.asset", "stone.asset");
        CHECK(FFileWatcherTest::CollectChanges(*Watcher, Root) == TArray<FString>{"+ stone.asset", "- Stone.asset"});
        FFileWatcherTest::Move(Root, "Trees", "Wood");
        CHECK(FFileWatcherTest::CollectChanges(*Watcher, Root)
            == TArray<FString>{"+ Wood/Oak.asset", "+ Wood/Old/Elm.asset", "- Trees/Oak.asset", "- Trees/Old/Elm.asset"});

        // Out of the watched folder, and back into it
        const MTemporaryDirectory Elsewhere;
        const FString Away = FPath::Combine(Elsewhere.GetPath(), "Wood");
        REQUIRE(FFileSystem::Move(FPath::Combine(Root, "Wood"), Away).IsOk());
        CHECK(FFileWatcherTest::CollectChanges(*Watcher, Root) == TArray<FString>{"- Wood/Oak.asset", "- Wood/Old/Elm.asset"});
        REQUIRE(FFileSystem::Move(Away, FPath::Combine(Root, "Wood")).IsOk());
        CHECK(FFileWatcherTest::CollectChanges(*Watcher, Root) == TArray<FString>{"+ Wood/Oak.asset", "+ Wood/Old/Elm.asset"});
        REQUIRE(FFileSystem::DeleteDirectoryRecursively(FPath::Combine(Root, "Wood")).IsOk());
        CHECK(FFileWatcherTest::CollectChanges(*Watcher, Root) == TArray<FString>{"- Wood/Oak.asset", "- Wood/Old/Elm.asset"});
    }
}

TEST_CASE("A poll with many changes names each file once, with what happened to it")
{
    static constexpr int32 Count = 300;
    for (const bool bCompareStamps : {false, true})
    {
        CAPTURE(bCompareStamps);
        const MTemporaryDirectory Temporary;
        const MTemporaryDirectory Elsewhere;
        const FString Root = FPath::Normalize(Temporary.GetPath());
        for (int32 Index = 0; Index < Count; ++Index)
        {
            FFileWatcherTest::Write(Elsewhere.GetPath(), FString::Format("New/{:04}.asset", Index), "1");
        }
        FFileWatcherTest::Write(Root, "Old/Gone.asset", "1");
        FFileWatcherTest::Write(Root, "Old/Rock.asset", "1");
        const TUniquePtr<MFileWatcher> Watcher = MFileWatcher::Create(Root, bCompareStamps).StealValue();

        // A whole folder comes, one file changes and one goes
        REQUIRE(FFileSystem::Move(FPath::Combine(Elsewhere.GetPath(), "New"), FPath::Combine(Root, "New")).IsOk());
        FFileWatcherTest::Write(Root, "Old/Rock.asset", "12345");
        REQUIRE(FFileSystem::DeleteFile(FPath::Combine(Root, "Old/Gone.asset")).IsOk());
        TArray<FString> Wanted;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Wanted.Add(FString::Format("+ New/{:04}.asset", Index));
        }
        Wanted.Add("* Old/Rock.asset");
        Wanted.Add("- Old/Gone.asset");
        Wanted.Sort();
        CHECK(FFileWatcherTest::CollectChanges(*Watcher, Root) == Wanted);

        // The next poll knows nothing of the changes of the last one
        FFileWatcherTest::Move(Root, "New", "Later");
        CHECK(FFileWatcherTest::CollectChanges(*Watcher, Root).Num() == Count * 2);
    }
}

TEST_CASE("A file that another file takes the place of is one change, and a file written in parts is one change when it is whole")
{
    const MTemporaryDirectory Temporary;
    const FString Root = FPath::Normalize(Temporary.GetPath());
    FFileWatcherTest::Write(Root, "Rock.asset", "1");
    const TUniquePtr<MFileWatcher> Watcher = MFileWatcher::Create(Root).StealValue();
    FFileWatcherTest::Write(Root, "Rock.asset.tmp", "12345");
    REQUIRE(FFileSystem::Replace(FPath::Combine(Root, "Rock.asset.tmp"), FPath::Combine(Root, "Rock.asset")).IsOk());
    CHECK(FFileWatcherTest::CollectChanges(*Watcher, Root) == TArray<FString>{"* Rock.asset"});

    TArray<FFileChange> Early;
    for (int32 Part = 1; Part <= 10; ++Part)
    {
        FFileWatcherTest::Write(Root, "Tree.asset", FString::Format("{}", Part * Part * Part));
        Early.Append(Watcher->Poll());
        FSystem::Sleep(0.01);
    }
    CHECK(Early.IsEmpty());
    CHECK(FFileWatcherTest::CollectChanges(*Watcher, Root) == TArray<FString>{"+ Tree.asset"});

    // Also inside a new folder, which is quiet before the file is
    REQUIRE(FFileSystem::CreateDirectories(FPath::Combine(Root, "Trees")).IsOk());
    for (int32 Part = 0; Part < 15; ++Part)
    {
        std::ofstream(FStdPathConversion::ToStdPath(FPath::Combine(Root, "Trees/Oak.asset")), std::ios::app) << "part";
        Early.Append(Watcher->Poll());
        FSystem::Sleep(0.01);
    }
    CHECK(Early.IsEmpty());
    CHECK(FFileWatcherTest::CollectChanges(*Watcher, Root) == TArray<FString>{"+ Trees/Oak.asset"});

    // Who asks for all changes gets them at once
    FFileWatcherTest::Write(Root, "Tree.asset", "whole");
    Watcher->CompareSoon();
    const TArray<FFileChange> Now = Watcher->Poll();
    REQUIRE(Now.Num() == 1);
    CHECK(Now[0].Change == EFileChange::Modified);
}

TEST_CASE("A watcher finds every change when more happen at once than Windows tells")
{
    static constexpr int32 Count = 1500;
    const MTemporaryDirectory Temporary;
    const FString Root = FPath::Normalize(Temporary.GetPath());
    FFileWatcherTest::Write(Root, "Gone.asset", "1");
    FFileWatcherTest::Write(Root, "Rock.asset", "1");
    const TUniquePtr<MFileWatcher> Watcher = MFileWatcher::Create(Root).StealValue();
    REQUIRE(FFileSystem::DeleteFile(FPath::Combine(Root, "Gone.asset")).IsOk());
    FFileWatcherTest::Write(Root, "Rock.asset", "12345");
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const FString Name = FString::Format("A folder with a long name/Another folder with a long name/File {}.asset", Index);
        FFileWatcherTest::Write(Root, Name, "1");
    }
    const TArray<FString> Changes = FFileWatcherTest::CollectChanges(*Watcher, Root);
    CHECK(Changes.Num() == Count + 2);
    CHECK(Changes.Contains("- Gone.asset"));
    CHECK(Changes.Contains("* Rock.asset"));
    CHECK(Watcher->UsesSystemEvents());
    FFileWatcherTest::Write(Root, "Rock.asset", "1");
    CHECK(FFileWatcherTest::CollectChanges(*Watcher, Root) == TArray<FString>{"* Rock.asset"});
}
#endif
