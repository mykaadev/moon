#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/FileSystem/Libraries/LStdPathConversionLibrary.h"
#include "Core/FileSystem/Objects/MFileWatcher.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "TestHelpers.h"

#include <doctest/doctest.h>
#include <fstream>

// Helpers for the tests in this file
class LFileWatcherTestLibrary final
{
public: // Functions
    LFileWatcherTestLibrary() = delete;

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
            LSystemLibrary::Sleep(0.05);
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
            LSystemLibrary::Sleep(0.02);
        }
        Lines.Sort();
        return Lines;
    }

    /** Writes Text as the file Name in Root, with the folders it needs */
    static void Write(FStringView Root, FStringView Name, FStringView Text)
    {
        const FString File = LPathLibrary::Combine(Root, Name);
        REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(File)).IsOk());
        REQUIRE(LFileSystemLibrary::WriteTextFile(File, Text).IsOk());
    }

    /** Moves From in Root to To in Root */
    static void Move(FStringView Root, FStringView From, FStringView To)
    {
        REQUIRE(LFileSystemLibrary::Move(LPathLibrary::Combine(Root, From), LPathLibrary::Combine(Root, To)).IsOk());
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

        const FString File = LPathLibrary::Normalize(LPathLibrary::Combine(Root, "Rock.toml"));
        REQUIRE(LFileSystemLibrary::WriteTextFile(File, "Size = 1").IsOk());
        TArray<FFileChange> Changes = LFileWatcherTestLibrary::PollUntilChanged(Watcher);
        REQUIRE(Changes.Num() == 1);
        CHECK(Changes[0].Path == File);
        CHECK(Changes[0].Change == EFileChange::Added);

        // A stamp has the file's time and size, so a longer text changes it even within one tick
        REQUIRE(LFileSystemLibrary::WriteTextFile(File, "Size = 12345").IsOk());
        Changes = LFileWatcherTestLibrary::PollUntilChanged(Watcher);
        REQUIRE(Changes.Num() == 1);
        CHECK(Changes[0].Change == EFileChange::Modified);

        REQUIRE(LFileSystemLibrary::DeleteFile(File).IsOk());
        Changes = LFileWatcherTestLibrary::PollUntilChanged(Watcher);
        REQUIRE(Changes.Num() == 1);
        CHECK(Changes[0].Change == EFileChange::Removed);

        const FString Inner = LPathLibrary::Normalize(LPathLibrary::Combine(Root, "Prefabs/Ship/Ship.prefab"));
        REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(Inner)).IsOk());
        REQUIRE(LFileSystemLibrary::WriteTextFile(Inner, "[Prefab]").IsOk());
        Changes = LFileWatcherTestLibrary::PollUntilChanged(Watcher);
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
        const FString Root = LPathLibrary::Normalize(Temporary.GetPath());
        LFileWatcherTestLibrary::Write(Root, "Rock.asset", "1");
        LFileWatcherTestLibrary::Write(Root, "Trees/Oak.asset", "1");
        LFileWatcherTestLibrary::Write(Root, "Trees/Old/Elm.asset", "1");
        LFileWatcherTestLibrary::Write(Root, "TreesOnHills.asset", "1");
        const TUniquePtr<MFileWatcher> Watcher = MFileWatcher::Create(Root, bCompareStamps).StealValue();

        LFileWatcherTestLibrary::Move(Root, "Rock.asset", "Stone.asset");
        CHECK(LFileWatcherTestLibrary::CollectChanges(*Watcher, Root) == TArray<FString>{"+ Stone.asset", "- Rock.asset"});
        LFileWatcherTestLibrary::Move(Root, "Stone.asset", "stone.asset");
        CHECK(LFileWatcherTestLibrary::CollectChanges(*Watcher, Root) == TArray<FString>{"+ stone.asset", "- Stone.asset"});
        LFileWatcherTestLibrary::Move(Root, "Trees", "Wood");
        CHECK(LFileWatcherTestLibrary::CollectChanges(*Watcher, Root)
            == TArray<FString>{"+ Wood/Oak.asset", "+ Wood/Old/Elm.asset", "- Trees/Oak.asset", "- Trees/Old/Elm.asset"});

        // Out of the watched folder, and back into it
        const MTemporaryDirectory Elsewhere;
        const FString Away = LPathLibrary::Combine(Elsewhere.GetPath(), "Wood");
        REQUIRE(LFileSystemLibrary::Move(LPathLibrary::Combine(Root, "Wood"), Away).IsOk());
        CHECK(LFileWatcherTestLibrary::CollectChanges(*Watcher, Root) == TArray<FString>{"- Wood/Oak.asset", "- Wood/Old/Elm.asset"});
        REQUIRE(LFileSystemLibrary::Move(Away, LPathLibrary::Combine(Root, "Wood")).IsOk());
        CHECK(LFileWatcherTestLibrary::CollectChanges(*Watcher, Root) == TArray<FString>{"+ Wood/Oak.asset", "+ Wood/Old/Elm.asset"});
        REQUIRE(LFileSystemLibrary::DeleteDirectoryRecursively(LPathLibrary::Combine(Root, "Wood")).IsOk());
        CHECK(LFileWatcherTestLibrary::CollectChanges(*Watcher, Root) == TArray<FString>{"- Wood/Oak.asset", "- Wood/Old/Elm.asset"});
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
        const FString Root = LPathLibrary::Normalize(Temporary.GetPath());
        for (int32 Index = 0; Index < Count; ++Index)
        {
            LFileWatcherTestLibrary::Write(Elsewhere.GetPath(), FString::Format("New/{:04}.asset", Index), "1");
        }
        LFileWatcherTestLibrary::Write(Root, "Old/Gone.asset", "1");
        LFileWatcherTestLibrary::Write(Root, "Old/Rock.asset", "1");
        const TUniquePtr<MFileWatcher> Watcher = MFileWatcher::Create(Root, bCompareStamps).StealValue();

        // A whole folder comes, one file changes and one goes
        REQUIRE(LFileSystemLibrary::Move(LPathLibrary::Combine(Elsewhere.GetPath(), "New"), LPathLibrary::Combine(Root, "New")).IsOk());
        LFileWatcherTestLibrary::Write(Root, "Old/Rock.asset", "12345");
        REQUIRE(LFileSystemLibrary::DeleteFile(LPathLibrary::Combine(Root, "Old/Gone.asset")).IsOk());
        TArray<FString> Wanted;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Wanted.Add(FString::Format("+ New/{:04}.asset", Index));
        }
        Wanted.Add("* Old/Rock.asset");
        Wanted.Add("- Old/Gone.asset");
        Wanted.Sort();
        CHECK(LFileWatcherTestLibrary::CollectChanges(*Watcher, Root) == Wanted);

        // The next poll knows nothing of the changes of the last one
        LFileWatcherTestLibrary::Move(Root, "New", "Later");
        CHECK(LFileWatcherTestLibrary::CollectChanges(*Watcher, Root).Num() == Count * 2);
    }
}

TEST_CASE("A file that another file takes the place of is one change, and a file written in parts is one change when it is whole")
{
    const MTemporaryDirectory Temporary;
    const FString Root = LPathLibrary::Normalize(Temporary.GetPath());
    LFileWatcherTestLibrary::Write(Root, "Rock.asset", "1");
    const TUniquePtr<MFileWatcher> Watcher = MFileWatcher::Create(Root).StealValue();
    LFileWatcherTestLibrary::Write(Root, "Rock.asset.tmp", "12345");
    REQUIRE(LFileSystemLibrary::Replace(LPathLibrary::Combine(Root, "Rock.asset.tmp"), LPathLibrary::Combine(Root, "Rock.asset")).IsOk());
    CHECK(LFileWatcherTestLibrary::CollectChanges(*Watcher, Root) == TArray<FString>{"* Rock.asset"});

    TArray<FFileChange> Early;
    for (int32 Part = 1; Part <= 10; ++Part)
    {
        LFileWatcherTestLibrary::Write(Root, "Tree.asset", FString::Format("{}", Part * Part * Part));
        Early.Append(Watcher->Poll());
        LSystemLibrary::Sleep(0.01);
    }
    CHECK(Early.IsEmpty());
    CHECK(LFileWatcherTestLibrary::CollectChanges(*Watcher, Root) == TArray<FString>{"+ Tree.asset"});

    // Also inside a new folder, which is quiet before the file is
    REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::Combine(Root, "Trees")).IsOk());
    for (int32 Part = 0; Part < 15; ++Part)
    {
        std::ofstream(LStdPathConversionLibrary::ToStdPath(LPathLibrary::Combine(Root, "Trees/Oak.asset")), std::ios::app) << "part";
        Early.Append(Watcher->Poll());
        LSystemLibrary::Sleep(0.01);
    }
    CHECK(Early.IsEmpty());
    CHECK(LFileWatcherTestLibrary::CollectChanges(*Watcher, Root) == TArray<FString>{"+ Trees/Oak.asset"});

    // Who asks for all changes gets them at once
    LFileWatcherTestLibrary::Write(Root, "Tree.asset", "whole");
    Watcher->CompareSoon();
    const TArray<FFileChange> Now = Watcher->Poll();
    REQUIRE(Now.Num() == 1);
    CHECK(Now[0].Change == EFileChange::Modified);
}

TEST_CASE("A watcher finds every change when more happen at once than Windows tells")
{
    static constexpr int32 Count = 1500;
    const MTemporaryDirectory Temporary;
    const FString Root = LPathLibrary::Normalize(Temporary.GetPath());
    LFileWatcherTestLibrary::Write(Root, "Gone.asset", "1");
    LFileWatcherTestLibrary::Write(Root, "Rock.asset", "1");
    const TUniquePtr<MFileWatcher> Watcher = MFileWatcher::Create(Root).StealValue();
    REQUIRE(LFileSystemLibrary::DeleteFile(LPathLibrary::Combine(Root, "Gone.asset")).IsOk());
    LFileWatcherTestLibrary::Write(Root, "Rock.asset", "12345");
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const FString Name = FString::Format("A folder with a long name/Another folder with a long name/File {}.asset", Index);
        LFileWatcherTestLibrary::Write(Root, Name, "1");
    }
    const TArray<FString> Changes = LFileWatcherTestLibrary::CollectChanges(*Watcher, Root);
    CHECK(Changes.Num() == Count + 2);
    CHECK(Changes.Contains("- Gone.asset"));
    CHECK(Changes.Contains("* Rock.asset"));
    CHECK(Watcher->UsesSystemEvents());
    LFileWatcherTestLibrary::Write(Root, "Rock.asset", "1");
    CHECK(LFileWatcherTestLibrary::CollectChanges(*Watcher, Root) == TArray<FString>{"* Rock.asset"});
}
#endif
