#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "FileSystem/MFileWatcher.h"
#include "Misc/Library/FSystem.h"
#include "TestHelpers.h"

#include <doctest/doctest.h>

// Helpers for the tests in this file
class FFileWatcherTest final
{
public: // Functions
    FFileWatcherTest() = delete;

    /** Polls until a change shows or a few seconds pass, as a watcher that compares stamps looks once a second */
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
