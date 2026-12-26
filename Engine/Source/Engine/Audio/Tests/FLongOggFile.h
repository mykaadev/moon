#pragma once

#include "Core/CoreMinimal.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"

#include <doctest/doctest.h>

// Makes an Ogg Vorbis file large enough to decode on a worker: 2048 samples of mono noise at 8 kHz
class FLongOggFile final
{
public: // Functions
    /** How long the sound lasts, in seconds */
    static constexpr float Duration = 0.256f;

    /** Writes the file into the temporary folder; one with bDamaged has a good start and end, and no sound that can be decoded */
    explicit FLongOggFile(bool bDamaged = false)
        : Path(LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonOggTest-{}.ogg", FGuid::NewGuid())))
    {
        // The three heads: one channel at 8 kHz in blocks of 512, no comments, and one codebook of the values -1 and 1
        static constexpr uint8 Start[] = {
            1, 'v', 'o', 'r', 'b', 'i', 's', 0, 0, 0, 0, 1, 0x40, 0x1F, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x99, 1};
        static constexpr uint8 Comments[] = {3, 'v', 'o', 'r', 'b', 'i', 's', 0, 0, 0, 0, 0, 0, 0, 0, 1};
        static constexpr uint8 Setup[] = {
            5, 'v', 'o', 'r', 'b', 'i', 's',
            0x00, 0x42, 0x43, 0x56, 0x01, 0x00, 0x02, 0x00, 0x00, 0x00, 0x10, 0x01, 0x00, 0x80, 0xE2, 0x02,
            0x00, 0x80, 0x62, 0x40, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x20, 0x10, 0x00, 0x00, 0x00, 0x00,
            0x80, 0x00, 0x00, 0x70, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x80,
        };
        AddPage(TArrayView<const uint8>(Start, GetArrayCount(Start)), 0);
        AddPage(TArrayView<const uint8>(Comments, GetArrayCount(Comments)), 0);
        AddPage(TArrayView<const uint8>(Setup, GetArrayCount(Setup)), 0);

        // The first block gives no samples and each other one 256. What follows a block's few bytes is skipped, and makes the file long
        TArray<uint8> Block = {0x4A, 0x4B, 0x93, 0x05};
        Block[0] = bDamaged ? 1 : Block[0];
        Block.SetNum(20000);
        for (int32 Index = 0; Index <= 8; ++Index)
        {
            AddPage(Block, Index * 256);
        }
        REQUIRE(LFileSystemLibrary::WriteBinaryFile(Path, File).IsOk());
    }

    /** Deletes the file */
    ~FLongOggFile() { (void)LFileSystemLibrary::DeleteFile(Path); }

    FLongOggFile(const FLongOggFile&) = delete;
    FLongOggFile& operator=(const FLongOggFile&) = delete;

    /** The file */
    const FString Path;

private:
    /** Adds a page that holds Packet, after which Frames samples have played */
    void AddPage(TArrayView<const uint8> Packet, int32 Frames)
    {
        const int32 First = File.Num();
        const uint8 Flags = PageCount == 0 ? 2 : (Frames == 2048 ? 4 : 0);
        File.Append({'O', 'g', 'g', 'S', 0, Flags});
        AddNumber(static_cast<uint32>(Frames));
        AddNumber(0);
        AddNumber(1);
        AddNumber(PageCount++);
        const int32 SumAt = File.Num();
        AddNumber(0);

        // The packet's length, as bytes of 255 and a smaller last one
        File.Add(static_cast<uint8>(Packet.Num() / 255 + 1));
        for (int32 Left = Packet.Num(); Left >= 0; Left -= 255)
        {
            File.Add(static_cast<uint8>(LMathLibrary::Min(Left, 255)));
        }
        for (const uint8 Byte : Packet)
        {
            File.Add(Byte);
        }

        // The checksum of the page while its own place is zero
        uint32 Sum = 0;
        for (int32 Index = First; Index < File.Num(); ++Index)
        {
            Sum ^= static_cast<uint32>(File[Index]) << 24;
            for (int32 Bit = 0; Bit < 8; ++Bit)
            {
                Sum = (Sum << 1) ^ ((Sum & 0x80000000u) != 0 ? 0x04C11DB7u : 0u);
            }
        }
        for (int32 Byte = 0; Byte < 4; ++Byte)
        {
            File[SumAt + Byte] = static_cast<uint8>(Sum >> (Byte * 8));
        }
    }

    /** Adds the four bytes of Number, the lowest first */
    void AddNumber(uint32 Number)
    {
        for (int32 Byte = 0; Byte < 4; ++Byte)
        {
            File.Add(static_cast<uint8>(Number >> (Byte * 8)));
        }
    }

private: // Variables
    /** What the file holds */
    TArray<uint8> File;

    /** How many pages it has */
    uint32 PageCount = 0;
};
