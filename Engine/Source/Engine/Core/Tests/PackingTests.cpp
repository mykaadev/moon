#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Math/Types/FRandomStream.h"
#include "Core/Packing/Libraries/LCompressionLibrary.h"
#include "Core/Packing/Libraries/LPackWriterLibrary.h"
#include "Core/Packing/Libraries/LPackedFilesLibrary.h"
#include "Core/Packing/Objects/MPackedFile.h"
#include "TestHelpers.h"

#include <doctest/doctest.h>

// Count bytes that repeat every Period bytes, or never with 0
static TArray<uint8> MakeBytes(int32 Count, int32 Period)
{
    FRandomStream Random(7);
    TArray<uint8> Bytes;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Bytes.Add(Period > 0 && Index >= Period ? Bytes[Index - Period] : static_cast<uint8>(Random.IntInRange(0, 255)));
    }
    return Bytes;
}

TEST_CASE("Packing.Compression")
{
    for (const int32 Period : {0, 1, 3, 100, 5000})
    {
        for (const int32 Count : {0, 1, 12, 13, 300, 65536})
        {
            const TArray<uint8> Bytes = MakeBytes(Count, Period);
            const TArray<uint8> Small = LCompressionLibrary::Compress(Bytes);
            TArray<uint8> Back;
            Back.SetNum(Count);
            REQUIRE(LCompressionLibrary::Decompress(Small, Back));
            CHECK(Back == Bytes);
            if (Period > 0 && Count == 65536)
            {
                CHECK(Small.Num() < Count / 10);
            }
        }
    }

    // Damaged bytes give an answer or an error, and never touch anything else
    const TArray<uint8> Source = MakeBytes(4000, 90);
    const TArray<uint8> Good = LCompressionLibrary::Compress(Source);
    FRandomStream Random(3);
    for (int32 Try = 0; Try < 2000; ++Try)
    {
        TArray<uint8> Bad = Good;
        Bad[Random.IntInRange(0, Bad.Num() - 1)] = static_cast<uint8>(Random.IntInRange(0, 255));
        Bad.SetNum(Random.IntInRange(1, Bad.Num()));
        TArray<uint8> Back;
        Back.SetNum(4000);
        (void)LCompressionLibrary::Decompress(Bad, Back);
    }
}

TEST_CASE("Packing.Files")
{
    const MTemporaryDirectory Directory;
    const FString Loose = LPathLibrary::Combine(Directory.GetPath(), "Loose");
    const FString Large = "Content/Large.bin";
    const TArray<uint8> LargeBytes = MakeBytes(200000, 777);
    REQUIRE(LFileSystemLibrary::WriteBinaryFile(LPathLibrary::Combine(Loose, Large), LargeBytes).IsOk());
    TArray<FString> Paths;
    Paths.Add(Large);
    for (int32 Index = 0; Index < 300; ++Index)
    {
        Paths.Add(FString::Format("Content/Scene/Entity{}.entity", Index));
        REQUIRE(LFileSystemLibrary::WriteTextFile(LPathLibrary::Combine(Loose, Paths.Last()), FString::Format("Name = {}\r\n#~ data\nrest {}", Index, Index)).IsOk());
    }
    TArray<FPackInput> Inputs;
    for (const FString& Path : Paths)
    {
        FPackInput& Input = Inputs.Emplace();
        Input.Path = Path;
        Input.Source = LPathLibrary::Combine(Loose, Path);
    }
    const FPackKey Key = FPackKey::MakeNew().GetValue();
    const FPackKey Other = FPackKey::MakeNew().GetValue();
    CHECK(FPackKey::FromText(Key.ToText())->GetId() == Key.GetId());
    const FString Game = LPathLibrary::Combine(Directory.GetPath(), "Game");
    for (const FPackKey* const Used : {static_cast<const FPackKey*>(nullptr), &Key})
    {
        const FString Path = LPathLibrary::Combine(Directory.GetPath(), Used != nullptr ? "Secret.pack" : "Open.pack");
        REQUIRE(LPackWriterLibrary::Write(Path, "Forest", Inputs, Used, nullptr).IsOk());
        if (Used != nullptr)
        {
            // Without its key it does not open, and it shows no name of a file
            CHECK(MPackedFile::Open(Path, nullptr).IsError());
            CHECK(MPackedFile::Open(Path, &Other).IsError());
            const FString Raw = LFileSystemLibrary::ReadTextFile(Path).GetValue();
            CHECK_FALSE(Raw.Contains("Entity"));
        }
        TResult<TUniquePtr<MPackedFile>> Opened = MPackedFile::Open(Path, Used);
        REQUIRE(Opened.IsOk());
        LPackedFilesLibrary::Mount(TSharedPtr<const MPackedFile>(Opened.StealValue()), Game);

        // Whoever reads files finds those in it
        CHECK(LPackedFilesLibrary::IsMounted("forest"));
        CHECK(LFileSystemLibrary::ReadBinaryFile(LPathLibrary::Combine(Game, "content/LARGE.bin")).GetValue() == LargeBytes);
        CHECK(LFileSystemLibrary::ReadTextFileUntil(LPathLibrary::Combine(Game, "Content/Scene/Entity42.entity"), "#~ data").GetValue() == "Name = 42\r\n");
        CHECK(LFileSystemLibrary::ListFiles(LPathLibrary::Combine(Game, "Content"), true)->Num() == 301);
        CHECK(LFileSystemLibrary::ListFiles(LPathLibrary::Combine(Game, "Content"))->Num() == 1);
        CHECK(LFileSystemLibrary::ListDirectories(LPathLibrary::Combine(Game, "Content"))->Num() == 1);
        CHECK(LFileSystemLibrary::IsDirectory(LPathLibrary::Combine(Game, "Content/Scene")));
        CHECK_FALSE(LFileSystemLibrary::IsFile(LPathLibrary::Combine(Game, "Content/Scene")));
        CHECK(LFileSystemLibrary::ReadTextFile(LPathLibrary::Combine(Game, "Content/None.txt")).IsError());
        LPackedFilesLibrary::UnmountAll();

        // A byte that changed is found, wherever it is
        TArray<uint8> Bytes = LFileSystemLibrary::ReadBinaryFile(Path).GetValue();
        for (const int32 At : {100, Bytes.Num() / 2, Bytes.Num() - 5})
        {
            TArray<uint8> Bad = Bytes;
            Bad[At] = static_cast<uint8>(Bad[At] ^ 1);
            const FString BadPath = LPathLibrary::Combine(Directory.GetPath(), "Bad.pack");
            REQUIRE(LFileSystemLibrary::WriteBinaryFile(BadPath, Bad).IsOk());
            const TResult<TUniquePtr<MPackedFile>> Damaged = MPackedFile::Open(BadPath, Used);
            bool bFound = Damaged.IsError();
            for (int32 Entry = 0; !bFound && Entry < Damaged.GetValue()->GetEntries().Num(); ++Entry)
            {
                bFound = Damaged.GetValue()->Read(Entry).IsError();
            }
            CHECK(bFound);
        }
    }
}
