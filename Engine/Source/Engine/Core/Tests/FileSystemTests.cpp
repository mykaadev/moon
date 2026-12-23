#include "FileSystem/Library/FFileErrors.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "Misc/Library/FSystem.h"
#include "Strings/Library/FWideText.h"
#include "TestHelpers.h"

#include <cstdlib>
#include <filesystem>

TEST_CASE("FPath splits and joins path text")
{
    CHECK(FPath::Combine("Content", "Maps") == "Content/Maps");
    CHECK(FPath::Combine("Content/", "Maps") == "Content/Maps");
    CHECK(FPath::Combine("", "Maps") == "Maps");
    CHECK(FPath::Combine("Content", "/Absolute") == "/Absolute");

    CHECK(FPath::GetFileName("Content/Maps/Main.scene") == "Main.scene");
    CHECK(FPath::GetBaseFileName("Content/Maps/Main.scene") == "Main");
    CHECK(FPath::GetExtension("Content/Maps/Main.scene") == "scene");
    CHECK(FPath::GetExtension("Content/Maps/README").IsEmpty());
    CHECK(FPath::GetDirectory("Content/Maps/Main.scene") == "Content/Maps");
    CHECK(FPath::GetDirectory("Main.scene").IsEmpty());

    CHECK(FPath::Normalize("Content/./Maps/../Textures/") == "Content/Textures");
    CHECK(FPath::IsAbsolute("/home"));
    CHECK_FALSE(FPath::IsAbsolute("Content"));
    CHECK(FPath::IsAbsolute(FPath::MakeAbsolute("Content")));
}

TEST_CASE("Two paths are the same file, or one is in a folder, in any capitals and spelling")
{
    CHECK(FPath::IsSame("Content/Maps/Main.scene", "content/MAPS/main.Scene"));
    CHECK(FPath::IsSame("Content\\Maps", "Content/Maps/"));
    CHECK(FPath::IsSame("Content/Art/../Maps", "Content/./Maps"));
    CHECK_FALSE(FPath::IsSame("Content/Maps", "Content/Maps2"));
    CHECK_FALSE(FPath::IsSame("", "Content"));

    CHECK(FPath::IsInside("Content/Ships/Red/Hull.asset", "content/ships"));
    CHECK(FPath::IsInside("Content\\Ships\\Hull.asset", "Content/Ships/"));
    CHECK(FPath::IsInside("Content/SHIPS", "Content/Ships"));
    CHECK(FPath::IsInside("/Content/Ships", "/"));
    CHECK_FALSE(FPath::IsInside("Content/Ships2/Hull.asset", "Content/Ships"));
    CHECK_FALSE(FPath::IsInside("Content/Ships/../Hull.asset", "Content/Ships"));
    CHECK_FALSE(FPath::IsInside("Content", "Content/Ships"));
    CHECK_FALSE(FPath::IsInside("", "Content"));
    CHECK_FALSE(FPath::IsInside("/Content", ""));
}

TEST_CASE("FFileSystem writes, reads and lists files")
{
    const MTemporaryDirectory Temporary;
    const FString Folder = FPath::Combine(Temporary.GetPath(), "Nested/Folder");

    REQUIRE(FFileSystem::CreateDirectories(Folder).IsOk());
    CHECK(FFileSystem::IsDirectory(Folder));
    CHECK(FFileSystem::IsDirectoryEmpty(Folder));

    const FString File = FPath::Combine(Folder, "Notes.txt");
    REQUIRE(FFileSystem::WriteTextFile(File, "first").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(File, "second ✓").IsOk());
    CHECK(FFileSystem::IsFile(File));
    CHECK_FALSE(FFileSystem::IsDirectoryEmpty(Folder));

    const TResult<FString> Contents = FFileSystem::ReadTextFile(File);
    REQUIRE(Contents.IsOk());
    CHECK(Contents.GetValue() == "second ✓");

    // "second " is 7 bytes; the check mark is the UTF-8 sequence E2 9C 93
    const TResult<TArray<uint8>> Bytes = FFileSystem::ReadBinaryFile(File);
    REQUIRE(Bytes.IsOk());
    REQUIRE(Bytes->Num() == 10);
    CHECK((*Bytes)[0] == 's');
    CHECK((*Bytes)[7] == 0xE2);
    CHECK((*Bytes)[8] == 0x9C);
    CHECK((*Bytes)[9] == 0x93);
    const TOptional<uint64> Size = FFileSystem::GetFileSize(File);
    REQUIRE(Size.IsSet());
    CHECK(Size.GetValue() == 10);
    CHECK_FALSE(FFileSystem::GetFileSize(FPath::Combine(Folder, "Missing.txt")).IsSet());

    const FString Copy = FPath::Combine(Temporary.GetPath(), "Copy.txt");
    REQUIRE(FFileSystem::CopyFile(File, Copy).IsOk());

    // Move keeps an existing file; Replace swaps it
    const FString Newer = FPath::Combine(Temporary.GetPath(), "Newer.txt");
    REQUIRE(FFileSystem::WriteTextFile(Newer, "newer").IsOk());
    CHECK(FFileSystem::Move(Newer, Copy).IsError());
    REQUIRE(FFileSystem::Replace(Newer, Copy).IsOk());
    CHECK(FFileSystem::ReadTextFile(Copy).GetValue() == "newer");
    CHECK_FALSE(FFileSystem::Exists(Newer));

    // A file just written changed a moment ago; a missing one has no age
    const TOptional<double> Age = FFileSystem::GetSecondsSinceChange(Copy);
    REQUIRE(Age.IsSet());
    CHECK(Age.GetValue() < 60.0);
    CHECK_FALSE(FFileSystem::GetSecondsSinceChange(Newer).IsSet());

    // Of two files written in one second, the first is older
    FSystem::Sleep(0.02);
    REQUIRE(FFileSystem::WriteTextFile(Newer, "newest").IsOk());
    const double Later = FFileSystem::GetSecondsSinceChange(Newer).Get(1000.0);
    CHECK(FFileSystem::GetSecondsSinceChange(File).Get(0.0) > Later);
    CHECK(Later < 0.5);

    // A change within the same second is seen, also when the size stays
    const TOptional<uint64> Before = FFileSystem::GetChangeStamp(Newer);
    FSystem::Sleep(0.02);
    REQUIRE(FFileSystem::WriteTextFile(Newer, "neweST").IsOk());
    CHECK(FFileSystem::GetChangeStamp(Newer).Get(0) != Before.Get(0));
    REQUIRE(FFileSystem::DeleteFile(Newer).IsOk());

    const TResult<TArray<FString>> TopLevel = FFileSystem::ListFiles(Temporary.GetPath());
    REQUIRE(TopLevel.IsOk());
    CHECK(TopLevel.GetValue() == TArray<FString>{Copy});

    const TResult<TArray<FString>> Everything = FFileSystem::ListFiles(Temporary.GetPath(), true);
    REQUIRE(Everything.IsOk());
    CHECK(Everything.GetValue().Num() == 2);

    const TResult<TArray<FString>> Directories = FFileSystem::ListDirectories(Temporary.GetPath());
    REQUIRE(Directories.IsOk());
    CHECK(Directories.GetValue() == TArray<FString>{FPath::Combine(Temporary.GetPath(), "Nested")});
}

TEST_CASE("FFileSystem writes a file into a folder it creates")
{
    const MTemporaryDirectory Temporary;
    const FString File = FPath::Combine(Temporary.GetPath(), "Made/On/Write.txt");
    REQUIRE(FFileSystem::WriteTextFile(File, "made").IsOk());
    CHECK(FFileSystem::ReadTextFile(File).GetValue() == FString("made"));
}

TEST_CASE("FFileSystem adds text at the end of a file")
{
    const MTemporaryDirectory Temporary;
    const FString File = FPath::Combine(Temporary.GetPath(), "Added.txt");
    REQUIRE(FFileSystem::AppendTextFile(File, "one\n").IsOk());
    REQUIRE(FFileSystem::AppendTextFile(File, "two ✓\n").IsOk());
    CHECK(FFileSystem::ReadTextFile(File).GetValue() == "one\ntwo ✓\n");
    CHECK(FFileSystem::AppendTextFile(FPath::Combine(Temporary.GetPath(), "Missing/Added.txt"), "one").IsError());
}

/** Makes Link lead to the folder Target, as a junction on Windows, which needs no rights */
static void MakeLink(const FString& Target, const FString& Link)
{
#if defined(_WIN32)
    const FString Command = FString::Format("mklink /J \"{}\" \"{}\" > nul", Link.Replace("/", "\\"), Target.Replace("/", "\\"));
    REQUIRE(_wsystem(FWideText::FromUtf8(Command).c_str()) == 0);
#else
    std::filesystem::create_directory_symlink(Target.GetCStr(), Link.GetCStr());
#endif
}

TEST_CASE("FFileSystem lists a folder whose links lead elsewhere, nowhere or back up")
{
    const MTemporaryDirectory Temporary;
    const FString Folder = FPath::Combine(Temporary.GetPath(), "Listed");
    const FString Shared = FPath::Combine(Temporary.GetPath(), "Shared");
    const FString Gone = FPath::Combine(Temporary.GetPath(), "Gone");
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Folder, "Own/A.txt"), "a").IsOk());
    REQUIRE(FFileSystem::WriteTextFile(FPath::Combine(Shared, "B.txt"), "b").IsOk());
    REQUIRE(FFileSystem::CreateDirectories(Gone).IsOk());
    MakeLink(Shared, FPath::Combine(Folder, "ToShared"));
    MakeLink(Gone, FPath::Combine(Folder, "ToNothing"));
    REQUIRE(FFileSystem::DeleteDirectoryRecursively(Gone).IsOk());

    // Windows follows links, and one that leads to nothing is no error
    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Folder, true);
    REQUIRE(Files.IsOk());
    CHECK(Files->Contains(FPath::Combine(Folder, "Own/A.txt")));
#if defined(_WIN32)
    CHECK(Files->Contains(FPath::Combine(Folder, "ToShared/B.txt")));
#endif
    CHECK(FFileSystem::ListDirectories(Folder)->Contains(FPath::Combine(Folder, "ToShared")));

    // A link back up ends too
    MakeLink(Folder, FPath::Combine(Folder, "Own/Up"));
    CHECK(FFileSystem::ListFiles(Folder, true).IsOk());

    // The links go with the folder, and what they lead to stays
    REQUIRE(FFileSystem::DeleteDirectoryRecursively(Folder).IsOk());
    CHECK_FALSE(FFileSystem::Exists(Folder));
    CHECK(FFileSystem::IsFile(FPath::Combine(Shared, "B.txt")));
}

TEST_CASE("FFileSystem reads many files on worker threads, each text or error in its place")
{
    const MTemporaryDirectory Temporary;
    TArray<FString> Paths;
    for (int32 Index = 0; Index < 100; ++Index)
    {
        Paths.Add(FPath::Combine(Temporary.GetPath(), FString::Format("{}.txt", Index)));
        if (Index != 57)
        {
            REQUIRE(FFileSystem::WriteTextFile(Paths.Last(), FString::Format("text {}", Index)).IsOk());
        }
    }
    MJobSystem Workers(3);
    MJobSystem* const Ways[] = {nullptr, &Workers};
    for (MJobSystem* const Jobs : Ways)
    {
        const TArray<TResult<FString>> Texts = FFileSystem::ReadTextFiles(Paths, Jobs);
        REQUIRE(Texts.Num() == 100);
        for (int32 Index = 0; Index < 100; ++Index)
        {
            REQUIRE(Texts[Index].IsOk() == (Index != 57));
            CHECK((Texts[Index].IsError() || *Texts[Index] == FString::Format("text {}", Index)));
        }
        CHECK(Texts[57].GetError().Message.Contains("57.txt"));

        const TArray<TOptional<uint64>> Stamps = FFileSystem::GetChangeStamps(Paths, Jobs);
        REQUIRE(Stamps.Num() == 100);
        for (int32 Index = 0; Index < 100; ++Index)
        {
            CHECK(Stamps[Index].IsSet() == (Index != 57));
            CHECK(Stamps[Index] == FFileSystem::GetChangeStamp(Paths[Index]));
        }
    }
}

TEST_CASE("FPath shows the home folder as ~")
{
    const FString Home = FPath::Normalize(FSystem::GetEnvironmentValue("HOME").IsEmpty() ? FSystem::GetEnvironmentValue("USERPROFILE") : FSystem::GetEnvironmentValue("HOME"));
    if (Home.Len() > 1)
    {
        CHECK(FPath::ToDisplayPath(FPath::Combine(Home, "Moon/Layout.toml")) == FString("~/Moon/Layout.toml"));
    }
    CHECK(FPath::ToDisplayPath("/elsewhere/Layout.toml") == FString("/elsewhere/Layout.toml"));
}

TEST_CASE("FFileErrors gives the reason of an error as a part of a sentence")
{
    const FString Missing = FFileErrors::GetReason(std::make_error_code(std::errc::no_such_file_or_directory));
    CHECK(Missing == "No such file or directory");

    // The text of Windows is in the language of the person
    const std::error_code Refused = std::error_code(5, std::system_category());
    const FString Reason = FFileErrors::GetReason(Refused);
    CHECK_FALSE(Reason.IsEmpty());
    CHECK_FALSE(Reason.EndsWith("."));
    CHECK_FALSE(Reason.Contains("\n"));
    CHECK(FFileErrors::GetReason(Refused.default_error_condition()) == Refused.default_error_condition().message().c_str());
}

TEST_CASE("FFileSystem reports errors instead of failing silently")
{
    const MTemporaryDirectory Temporary;
    const FString Missing = FPath::Combine(Temporary.GetPath(), "Missing.txt");

    const TResult<FString> Read = FFileSystem::ReadTextFile(Missing);
    CHECK(Read.IsError());
    CHECK(Read.GetError().Message.Contains("Missing.txt"));
    CHECK(FFileSystem::ListFiles(Missing).IsError());
    CHECK(FFileSystem::ReadBinaryFile(Missing).IsError());
}
