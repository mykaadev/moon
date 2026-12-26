#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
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
