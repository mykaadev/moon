#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Packing/Types/FPackFormat.h"
#include "Core/Packing/Types/FPackKey.h"

// A file that goes into a packed one
struct FPackInput final
{
    /** Its path in there, with slashes */
    FString Path;

    /** Where it is on the disk */
    FString Source;
};

// What came of packing
struct FPackReport final
{
    /** How many files there are, how large they are, and how large the packed file is */
    int32 Files = 0;
    uint64 Bytes = 0;
    uint64 PackedBytes = 0;
};

// Makes packed files
class LPackWriterLibrary final
{
public: // Functions
    LPackWriterLibrary() = delete;

    /** The number of the table where blocks have theirs */
    static constexpr uint32 TableNumber = 0xFFFFFFFF;

    /** Writes Inputs into one packed file at Path that is called Name, encrypted when Key is given, on the threads of Jobs */
    [[nodiscard]] static TResult<FPackReport> Write(
        FStringView Path, FStringView Name, TArray<FPackInput> Inputs, const FPackKey* Key, class MJobSystem* Jobs);

    /** Fills Out with what MakePieces was given; false when Bytes are not what it made */
    [[nodiscard]] static bool ReadPieces(TArrayView<const uint8> Bytes, TArrayView<uint8> Out);

private: // Types
    /** A block on its way into the file */
    struct FPiece final
    {
        /** What is in it, and what goes into the file */
        TArray<uint8> Bytes;
        TArray<uint8> Stored;
        TStaticArray<uint8, 16> Proof;
    };

private: // Functions
    /** Bytes of any length, compressed in pieces with the size of each before it */
    [[nodiscard]] static TArray<uint8> MakePieces(TArrayView<const uint8> Bytes);

    /** Compresses and encrypts the block Number, unless Cipher is null */
    [[nodiscard]] static bool Pack(FPiece& Piece, uint64 Salt, uint32 Number, const class MCipher* Cipher);

    /** Encrypts Bytes, or without Cipher only notes their hash, and gives the proof */
    [[nodiscard]] static bool Seal(TArray<uint8>& Bytes, uint64 Salt, uint32 Number, const MCipher* Cipher, TStaticArray<uint8, 16>& OutProof);
};
