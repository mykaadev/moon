#pragma once

#include "Core/CoreMinimal.h"

// The start of a packed file
struct FPackHeader final
{
    /** "MOONPACK" read as a number, and the version of the format */
    static constexpr uint64 RightTag = 0x4B4341504E4F4F4Dull;
    static constexpr uint32 RightVersion = 1;

    /** What Flags holds: its blocks and its table are encrypted */
    static constexpr uint32 Encrypted = 1;

    uint64 Tag = RightTag;
    uint32 Version = RightVersion;
    uint32 Flags = 0;

    /** A number that no other packed file has, and what tells its key from others; 0 without one */
    uint64 Salt = 0;
    uint64 KeyId = 0;

    /** Where its table is, how large it is there, and in memory */
    uint64 TableOffset = 0;
    uint32 TableStored = 0;
    uint32 TableSize = 0;

    /** What proves that the table was not changed */
    TStaticArray<uint8, 16> TableProof;
};
static_assert(sizeof(FPackHeader) == 64, "A packed file starts with 64 bytes");

// A piece of the files in a packed file, which is read as a whole
struct FPackBlock final
{
    /** How large a block is in memory, at most */
    static constexpr int32 MostBytes = 65536;

    /** Where it is, how large it is there, and in memory; the same twice when it is not compressed */
    uint64 Offset = 0;
    uint32 Stored = 0;
    uint32 Size = 0;

    /** What proves that it was not changed */
    TStaticArray<uint8, 16> Proof;
};

// A file in a packed file
struct FPackEntry final
{
    /** Its path from the folder that the packed file stands for, with slashes */
    FString Path;

    /** How large it is */
    uint64 Size = 0;

    /** The block that it starts in, and where there. A file that goes on past the block has the next ones for itself */
    int32 Block = 0;
    uint32 Offset = 0;
};

// What a packed file holds
struct FPackTable final
{
    /** What it is called, such as "Forest" */
    FString Name;

    /** Its blocks, and its files by path */
    TArray<FPackBlock> Blocks;
    TArray<FPackEntry> Entries;
};
