#include "Core/FileSystem/Libraries/LFileErrorsLibrary.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Strings/Libraries/LWideTextLibrary.h"
#include "TestHelpers.h"

#include <cstdlib>
#include <filesystem>

TEST_CASE("LPathLibrary splits and joins path text")
{
    CHECK(LPathLibrary::Combine("Content", "Maps") == "Content/Maps");
    CHECK(LPathLibrary::Combine("Content/", "Maps") == "Content/Maps");
    CHECK(LPathLibrary::Combine("", "Maps") == "Maps");
    CHECK(LPathLibrary::Combine("Content", "/Absolute") == "/Absolute");

    CHECK(LPathLibrary::GetFileName("Content/Maps/Main.scene") == "Main.scene");
    CHECK(LPathLibrary::GetBaseFileName("Content/Maps/Main.scene") == "Main");
    CHECK(LPathLibrary::GetExtension("Content/Maps/Main.scene") == "scene");
    CHECK(LPathLibrary::GetExtension("Content/Maps/README").IsEmpty());
    CHECK(LPathLibrary::GetDirectory("Content/Maps/Main.scene") == "Content/Maps");
    CHECK(LPathLibrary::GetDirectory("Main.scene").IsEmpty());

    CHECK(LPathLibrary::Normalize("Content/./Maps/../Textures/") == "Content/Textures");
    CHECK(LPathLibrary::IsAbsolute("/home"));
    CHECK_FALSE(LPathLibrary::IsAbsolute("Content"));
    CHECK(LPathLibrary::IsAbsolute(LPathLibrary::MakeAbsolute("Content")));
}

TEST_CASE("Two paths are the same file, or one is in a folder, in any capitals and spelling")
{
    CHECK(LPathLibrary::IsSame("Content/Maps/Main.scene", "content/MAPS/main.Scene"));
    CHECK(LPathLibrary::IsSame("Content\\Maps", "Content/Maps/"));
    CHECK(LPathLibrary::IsSame("Content/Art/../Maps", "Content/./Maps"));
    CHECK_FALSE(LPathLibrary::IsSame("Content/Maps", "Content/Maps2"));
    CHECK_FALSE(LPathLibrary::IsSame("", "Content"));

    CHECK(LPathLibrary::IsInside("Content/Ships/Red/Hull.asset", "content/ships"));
    CHECK(LPathLibrary::IsInside("Content\\Ships\\Hull.asset", "Content/Ships/"));
    CHECK(LPathLibrary::IsInside("Content/SHIPS", "Content/Ships"));
    CHECK(LPathLibrary::IsInside("/Content/Ships", "/"));
    CHECK_FALSE(LPathLibrary::IsInside("Content/Ships2/Hull.asset", "Content/Ships"));
    CHECK_FALSE(LPathLibrary::IsInside("Content/Ships/../Hull.asset", "Content/Ships"));
    CHECK_FALSE(LPathLibrary::IsInside("Content", "Content/Ships"));
    CHECK_FALSE(LPathLibrary::IsInside("", "Content"));
    CHECK_FALSE(LPathLibrary::IsInside("/Content", ""));
}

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
    REQUIRE(LFileSystemLibrary::WriteTextFile(Newer, "newest").IsOk());
    const double Later = LFileSystemLibrary::GetSecondsSinceChange(Newer).Get(1000.0);
    CHECK(LFileSystemLibrary::GetSecondsSinceChange(File).Get(0.0) > Later);
    CHECK(Later < 0.5);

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

TEST_CASE("LFileSystemLibrary writes a file into a folder it creates")
{
    const MTemporaryDirectory Temporary;
    const FString File = LPathLibrary::Combine(Temporary.GetPath(), "Made/On/Write.txt");
    REQUIRE(LFileSystemLibrary::WriteTextFile(File, "made").IsOk());
    CHECK(LFileSystemLibrary::ReadTextFile(File).GetValue() == FString("made"));
}

TEST_CASE("LFileSystemLibrary adds text at the end of a file")
{
    const MTemporaryDirectory Temporary;
    const FString File = LPathLibrary::Combine(Temporary.GetPath(), "Added.txt");
    REQUIRE(LFileSystemLibrary::AppendTextFile(File, "one\n").IsOk());
    REQUIRE(LFileSystemLibrary::AppendTextFile(File, "two ✓\n").IsOk());
    CHECK(LFileSystemLibrary::ReadTextFile(File).GetValue() == "one\ntwo ✓\n");
    CHECK(LFileSystemLibrary::AppendTextFile(LPathLibrary::Combine(Temporary.GetPath(), "Missing/Added.txt"), "one").IsError());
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

TEST_CASE("LFileSystemLibrary reads many files on worker threads, each text or error in its place")
{
    const MTemporaryDirectory Temporary;
    TArray<FString> Paths;
    for (int32 Index = 0; Index < 100; ++Index)
    {
        Paths.Add(LPathLibrary::Combine(Temporary.GetPath(), FString::Format("{}.txt", Index)));
        if (Index != 57)
        {
            REQUIRE(LFileSystemLibrary::WriteTextFile(Paths.Last(), FString::Format("text {}", Index)).IsOk());
        }
    }
    MJobSystem Workers(3);
    MJobSystem* const Ways[] = {nullptr, &Workers};
    for (MJobSystem* const Jobs : Ways)
    {
        const TArray<TResult<FString>> Texts = LFileSystemLibrary::ReadTextFiles(Paths, Jobs);
        REQUIRE(Texts.Num() == 100);
        for (int32 Index = 0; Index < 100; ++Index)
        {
            REQUIRE(Texts[Index].IsOk() == (Index != 57));
            CHECK((Texts[Index].IsError() || *Texts[Index] == FString::Format("text {}", Index)));
        }
        CHECK(Texts[57].GetError().Message.Contains("57.txt"));

        const TArray<TOptional<uint64>> Stamps = LFileSystemLibrary::GetChangeStamps(Paths, Jobs);
        REQUIRE(Stamps.Num() == 100);
        for (int32 Index = 0; Index < 100; ++Index)
        {
            CHECK(Stamps[Index].IsSet() == (Index != 57));
            CHECK(Stamps[Index] == LFileSystemLibrary::GetChangeStamp(Paths[Index]));
        }
    }
}

TEST_CASE("LPathLibrary shows the home folder as ~")
{
    const FString Home = LPathLibrary::Normalize(LSystemLibrary::GetEnvironmentValue("HOME").IsEmpty() ? LSystemLibrary::GetEnvironmentValue("USERPROFILE") : LSystemLibrary::GetEnvironmentValue("HOME"));
    if (Home.Len() > 1)
    {
        CHECK(LPathLibrary::ToDisplayPath(LPathLibrary::Combine(Home, "Moon/Layout.toml")) == FString("~/Moon/Layout.toml"));
    }
    CHECK(LPathLibrary::ToDisplayPath("/elsewhere/Layout.toml") == FString("/elsewhere/Layout.toml"));
}

TEST_CASE("LFileErrorsLibrary gives the reason of an error as a part of a sentence")
{
    const FString Missing = LFileErrorsLibrary::GetReason(std::make_error_code(std::errc::no_such_file_or_directory));
    CHECK(Missing == "No such file or directory");

    // The text of Windows is in the language of the person
    const std::error_code Refused = std::error_code(5, std::system_category());
    const FString Reason = LFileErrorsLibrary::GetReason(Refused);
    CHECK_FALSE(Reason.IsEmpty());
    CHECK_FALSE(Reason.EndsWith("."));
    CHECK_FALSE(Reason.Contains("\n"));
    CHECK(LFileErrorsLibrary::GetReason(Refused.default_error_condition()) == Refused.default_error_condition().message().c_str());
}

TEST_CASE("LFileSystemLibrary reports errors instead of failing silently")
{
    const MTemporaryDirectory Temporary;
    const FString Missing = LPathLibrary::Combine(Temporary.GetPath(), "Missing.txt");

    const TResult<FString> Read = LFileSystemLibrary::ReadTextFile(Missing);
    CHECK(Read.IsError());
    CHECK(Read.GetError().Message.Contains("Missing.txt"));
    CHECK(LFileSystemLibrary::ListFiles(Missing).IsError());
    CHECK(LFileSystemLibrary::ReadBinaryFile(Missing).IsError());
}
