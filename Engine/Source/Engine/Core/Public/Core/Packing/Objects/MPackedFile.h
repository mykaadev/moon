#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Packing/Types/FPackFormat.h"
#include "Core/Packing/Types/FPackKey.h"
#include "Core/Threading/Objects/MMutex.h"

// One file that holds many, compressed and maybe encrypted. Any thread can read from it
class MPackedFile final
{
public: // Functions
    /** Opens the packed file at Path; an encrypted one needs Key */
    [[nodiscard]] static TResult<TUniquePtr<MPackedFile>> Open(FStringView Path, const FPackKey* Key);

    /** Closes it */
    ~MPackedFile();

    MPackedFile(const MPackedFile&) = delete;
    MPackedFile& operator=(const MPackedFile&) = delete;

    /** What it is called, such as "Forest" */
    [[nodiscard]] const FString& GetName() const { return Table.Name; }

    /** Where it is */
    [[nodiscard]] const FString& GetPath() const { return Path; }

    /** The files that it holds, by path */
    [[nodiscard]] const TArray<FPackEntry>& GetEntries() const { return Table.Entries; }

    /** The number of the file at EntryPath among them, whatever its capitals; IndexNone for none */
    [[nodiscard]] int32 Find(FStringView EntryPath) const;

    /** The first Most bytes of the file Entry, or all of it */
    [[nodiscard]] TResult<TArray<uint8>> Read(int32 Entry, uint64 Most = ~0ull) const;

    /** A number that changes when the file Entry does */
    [[nodiscard]] uint64 GetStamp(int32 Entry) const;

    /** True when Left comes before Right among the files, whatever their capitals */
    [[nodiscard]] static bool IsBefore(FStringView Left, FStringView Right);

private: // Types
    /** A block that was read, kept as small files share one */
    struct FKeptBlock final
    {
        /** Which one, and when it was last used */
        int32 Block = IndexNone;
        uint64 Used = 0;

        /** What is in it */
        TSharedPtr<const TArray<uint8>> Bytes;
    };

private: // Functions
    /** Constructor */
    MPackedFile();

    /** Reads the block Index into Out, which is as large as the block; false when the file is damaged */
    [[nodiscard]] bool ReadBlock(int32 Index, TArrayView<uint8> Out) const;

    /** The bytes of the block Index, read before or now; null when the file is damaged */
    [[nodiscard]] TSharedPtr<const TArray<uint8>> FindBlock(int32 Index) const;

    /** Undoes what the writer did to Stored, the bytes with the number Number, and puts them into Out */
    [[nodiscard]] bool Unpack(TArrayView<const uint8> Stored, uint32 Number, const TStaticArray<uint8, 16>& Proof, TArrayView<uint8> Out) const;

private: // Variables
    /** How many blocks are kept */
    static constexpr int32 MostKept = 64;

    /** Where it is */
    FString Path;

    /** The file, its start and what it holds */
    TUniquePtr<class MMappedFile> File;
    FPackHeader Header;
    FPackTable Table;

    /** What decrypts it; null for one that is not encrypted */
    TUniquePtr<class MCipher> Cipher;

    /** Guards what follows */
    mutable MMutex Mutex;

    /** The blocks that small files were read from last, and how often one was asked for */
    mutable TArray<FKeptBlock> Kept;
    mutable uint64 Asked = 0;
};
