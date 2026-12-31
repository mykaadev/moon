#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Strings/Libraries/LWideTextLibrary.h"
#include "TestHelpers.h"

#include <cstdlib>
#include <filesystem>

TEST_CASE("LFileSystemLibrary writes, reads and lists files")
{
    const MTemporaryDirectory Temporary;
    const FString Folder = LPathLibrary::Combine(Temporary.GetPath(), "Nested/Folder");

    REQUIRE(LFileSystemLibrary::CreateDirectories(Folder).IsOk());
    CHECK(LFileSystemLibrary::IsDirectory(Folder));
    CHECK(LFileSystemLibrary::IsDirectoryEmpty(Folder));

    const FString File = LPathLibrary::Combine(Folder, "Notes.txt");
    REQUIRE(LFileSystemLibrary::WriteTextFile(File, "first").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(File, "second ✓").IsOk());
    CHECK(LFileSystemLibrary::IsFile(File));
    CHECK_FALSE(LFileSystemLibrary::IsDirectoryEmpty(Folder));

    const TResult<FString> Contents = LFileSystemLibrary::ReadTextFile(File);
    REQUIRE(Contents.IsOk());
    CHECK(Contents.GetValue() == "second ✓");

    // "second " is 7 bytes; the check mark is the UTF-8 sequence E2 9C 93
    const TResult<TArray<uint8>> Bytes = LFileSystemLibrary::ReadBinaryFile(File);
    REQUIRE(Bytes.IsOk());
    REQUIRE(Bytes->Num() == 10);
    CHECK((*Bytes)[0] == 's');
    CHECK((*Bytes)[7] == 0xE2);
    CHECK((*Bytes)[8] == 0x9C);
    CHECK((*Bytes)[9] == 0x93);
    const TOptional<uint64> Size = LFileSystemLibrary::GetFileSize(File);
    REQUIRE(Size.IsSet());
    CHECK(Size.GetValue() == 10);
    CHECK_FALSE(LFileSystemLibrary::GetFileSize(LPathLibrary::Combine(Folder, "Missing.txt")).IsSet());

    const FString Copy = LPathLibrary::Combine(Temporary.GetPath(), "Copy.txt");
    REQUIRE(LFileSystemLibrary::CopyFile(File, Copy).IsOk());

    // Move keeps an existing file; Replace swaps it
    const FString Newer = LPathLibrary::Combine(Temporary.GetPath(), "Newer.txt");
    REQUIRE(LFileSystemLibrary::WriteTextFile(Newer, "newer").IsOk());
    CHECK(LFileSystemLibrary::Move(Newer, Copy).IsError());
    REQUIRE(LFileSystemLibrary::Replace(Newer, Copy).IsOk());
    CHECK(LFileSystemLibrary::ReadTextFile(Copy).GetValue() == "newer");
    CHECK_FALSE(LFileSystemLibrary::Exists(Newer));

    // A file just written changed a moment ago; a missing one has no age
    const TOptional<double> Age = LFileSystemLibrary::GetSecondsSinceChange(Copy);
    REQUIRE(Age.IsSet());
    CHECK(Age.GetValue() < 60.0);
    CHECK_FALSE(LFileSystemLibrary::GetSecondsSinceChange(Newer).IsSet());

    // Of two files written in one second, the first is older
    LSystemLibrary::Sleep(0.02);
    const uint64 Start = LSystemLibrary::GetMonotonicNanoseconds();
    REQUIRE(LFileSystemLibrary::WriteTextFile(Newer, "newest").IsOk());
    const double Later = LFileSystemLibrary::GetSecondsSinceChange(Newer).Get(1000.0);
    CHECK(LFileSystemLibrary::GetSecondsSinceChange(File).Get(0.0) > Later);

    // Its age is no more than the time since before it was written, however slow the disk is
    CHECK(Later < LSystemLibrary::GetSecondsSince(Start) + 0.1);

    // A change within the same second is seen, also when the size stays
    const TOptional<uint64> Before = LFileSystemLibrary::GetChangeStamp(Newer);
    LSystemLibrary::Sleep(0.02);
    REQUIRE(LFileSystemLibrary::WriteTextFile(Newer, "neweST").IsOk());
    CHECK(LFileSystemLibrary::GetChangeStamp(Newer).Get(0) != Before.Get(0));
    REQUIRE(LFileSystemLibrary::DeleteFile(Newer).IsOk());

    const TResult<TArray<FString>> TopLevel = LFileSystemLibrary::ListFiles(Temporary.GetPath());
    REQUIRE(TopLevel.IsOk());
    CHECK(TopLevel.GetValue() == TArray<FString>{Copy});

    const TResult<TArray<FString>> Everything = LFileSystemLibrary::ListFiles(Temporary.GetPath(), true);
    REQUIRE(Everything.IsOk());
    CHECK(Everything.GetValue().Num() == 2);

    const TResult<TArray<FString>> Directories = LFileSystemLibrary::ListDirectories(Temporary.GetPath());
    REQUIRE(Directories.IsOk());
    CHECK(Directories.GetValue() == TArray<FString>{LPathLibrary::Combine(Temporary.GetPath(), "Nested")});
}

/** Makes Link lead to the folder Target, as a junction on Windows, which needs no rights */
static void MakeLink(const FString& Target, const FString& Link)
{
#if defined(_WIN32)
    const FString Command = FString::Format("mklink /J \"{}\" \"{}\" > nul", Link.Replace("/", "\\"), Target.Replace("/", "\\"));
    REQUIRE(_wsystem(LWideTextLibrary::FromUtf8(Command).c_str()) == 0);
#else
    std::filesystem::create_directory_symlink(Target.GetCStr(), Link.GetCStr());
#endif
}

TEST_CASE("LFileSystemLibrary lists a folder whose links lead elsewhere, nowhere or back up")
{
    const MTemporaryDirectory Temporary;
    const FString Folder = LPathLibrary::Combine(Temporary.GetPath(), "Listed");
    const FString Shared = LPathLibrary::Combine(Temporary.GetPath(), "Shared");
    const FString Gone = LPathLibrary::Combine(Temporary.GetPath(), "Gone");
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Folder, "Own/A.txt"), "a").IsOk());
    REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Shared, "B.txt"), "b").IsOk());
    REQUIRE(LFileSystemLibrary::CreateDirectories(Gone).IsOk());
    MakeLink(Shared, LPathLibrary::Combine(Folder, "ToShared"));
    MakeLink(Gone, LPathLibrary::Combine(Folder, "ToNothing"));
    REQUIRE(LFileSystemLibrary::DeleteDirectoryRecursively(Gone).IsOk());

    // Windows follows links, and one that leads to nothing is no error
    const TResult<TArray<FString>> Files = LFileSystemLibrary::ListFiles(Folder, true);
    REQUIRE(Files.IsOk());
    CHECK(Files->Contains(LPathLibrary::Combine(Folder, "Own/A.txt")));
#if defined(_WIN32)
    CHECK(Files->Contains(LPathLibrary::Combine(Folder, "ToShared/B.txt")));
#endif
    CHECK(LFileSystemLibrary::ListDirectories(Folder)->Contains(LPathLibrary::Combine(Folder, "ToShared")));

    // A link back up ends too
    MakeLink(Folder, LPathLibrary::Combine(Folder, "Own/Up"));
    CHECK(LFileSystemLibrary::ListFiles(Folder, true).IsOk());

    // The links go with the folder, and what they lead to stays
    REQUIRE(LFileSystemLibrary::DeleteDirectoryRecursively(Folder).IsOk());
    CHECK_FALSE(LFileSystemLibrary::Exists(Folder));
    CHECK(LFileSystemLibrary::IsFile(LPathLibrary::Combine(Shared, "B.txt")));
}
