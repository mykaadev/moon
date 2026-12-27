#include "Core/Packing/Libraries/LPackWriterLibrary.h"

#include "Core/Binary/Libraries/LBinaryLibrary.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/FileSystem/Libraries/LStdPathConversionLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Core/Packing/Libraries/LCompressionLibrary.h"
#include "Core/Packing/Libraries/LRandomBytesLibrary.h"
#include "Core/Packing/Objects/MCipher.h"
#include "Core/Packing/Objects/MPackedFile.h"

#include <fstream>

// How many blocks are in memory at once
static constexpr int32 BlocksAtOnce = 512;

bool LPackWriterLibrary::Seal(TArray<uint8>& Bytes, uint64 Salt, uint32 Number, const MCipher* Cipher, TStaticArray<uint8, 16>& OutProof)
{
    if (Cipher != nullptr)
    {
        return Cipher->Seal(Salt, Number, TArrayView<uint8>(Bytes.GetData(), Bytes.Num()), OutProof);
    }
    OutProof = TStaticArray<uint8, 16>();
    const uint64 Hash = LHashLibrary::Bytes(Number, Bytes);
    LMemoryLibrary::Copy(&OutProof[0], &Hash, sizeof(Hash));
    return true;
}

bool LPackWriterLibrary::Pack(FPiece& Piece, uint64 Salt, uint32 Number, const MCipher* Cipher)
{
    // What hardly gets smaller stays as it is, which is faster to read
    Piece.Stored = LCompressionLibrary::Compress(Piece.Bytes);
    if (Piece.Stored.Num() > Piece.Bytes.Num() - Piece.Bytes.Num() / 32)
    {
        Piece.Stored = Piece.Bytes;
    }
    return Seal(Piece.Stored, Salt, Number, Cipher, Piece.Proof);
}

TArray<uint8> LPackWriterLibrary::MakePieces(TArrayView<const uint8> Bytes)
{
    TArray<uint8> Out;
    for (int32 At = 0; At < Bytes.Num(); At += LCompressionLibrary::MostBytes)
    {
        const TArray<uint8> Piece = LCompressionLibrary::Compress(Bytes.Slice(At, LMathLibrary::Min(Bytes.Num() - At, LCompressionLibrary::MostBytes)));
        LBinaryLibrary::Write(Out, Piece.Num());
        Out.Append(Piece.GetData(), Piece.Num());
    }
    return Out;
}

bool LPackWriterLibrary::ReadPieces(TArrayView<const uint8> Bytes, TArrayView<uint8> Out)
{
    LBinaryLibrary::FReader Reader;
    Reader.Bytes = Bytes;
    for (int32 At = 0; At < Out.Num(); At += LCompressionLibrary::MostBytes)
    {
        int32 Count = 0;
        TArrayView<const uint8> Piece;
        if (!LBinaryLibrary::Read(Reader, Count) || !Reader.TakeView(Count, Piece)
            || !LCompressionLibrary::Decompress(Piece, TArrayView<uint8>(Out.GetData() + At, LMathLibrary::Min(Out.Num() - At, LCompressionLibrary::MostBytes))))
        {
            return false;
        }
    }
    return Reader.GetLeft() == 0;
}

TResult<FPackReport> LPackWriterLibrary::Write(FStringView Path, FStringView Name, TArray<FPackInput> Inputs, const FPackKey* Key, MJobSystem* Jobs)
{
    ENGINE_TRACE_SCOPE("Pack.Write");
    Inputs.Sort([](const FPackInput& Left, const FPackInput& Right) { return MPackedFile::IsBefore(Left.Path, Right.Path); });
    for (int32 Index = 1; Index < Inputs.Num(); ++Index)
    {
        if (!MPackedFile::IsBefore(Inputs[Index - 1].Path, Inputs[Index].Path))
        {
            return MakeError("'{}' would be twice in '{}'.", Inputs[Index].Path, Path);
        }
    }
    FPackHeader Header;
    if (!LRandomBytesLibrary::Fill(TArrayView<uint8>(reinterpret_cast<uint8*>(&Header.Salt), static_cast<int32>(sizeof(Header.Salt)))))
    {
        return MakeError("This computer gives no random numbers for '{}'.", Path);
    }
    TUniquePtr<MCipher> Cipher;
    if (Key != nullptr)
    {
        TResult<TUniquePtr<MCipher>> Made = MCipher::Create(*Key);
        ENGINE_RETURN_IF_ERROR(Made);
        Cipher = Made.StealValue();
        Header.Flags |= FPackHeader::Encrypted;
        Header.KeyId = Key->GetId();
    }

    // Into another file first, so that a stop in between leaves the one before
    ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(Path)));
    const FString Temporary = FString::Format("{}.tmp", Path);
    std::ofstream File(LStdPathConversionLibrary::ToStdPath(Temporary), std::ios::binary | std::ios::trunc);
    File.write(reinterpret_cast<const char*>(&Header), sizeof(Header));
    uint64 Offset = sizeof(Header);
    FPackTable Table;
    Table.Name = FString(Name);
    FPackReport Report;
    TArray<FPiece> Pieces;
    bool bGood = true;
    const auto Flush = [&]()
    {
        const int32 First = Table.Blocks.Num();
        const auto Work = [&](int32 Begin, int32 End, int32)
        {
            for (int32 Index = Begin; Index < End; ++Index)
            {
                if (!Pack(Pieces[Index], Header.Salt, static_cast<uint32>(First + Index), Cipher.Get()))
                {
                    Pieces[Index].Bytes.Clear();
                }
            }
        };
        if (Jobs != nullptr)
        {
            Jobs->ParallelFor(Pieces.Num(), 1, Work);
        }
        else
        {
            Work(0, Pieces.Num(), 0);
        }
        for (const FPiece& Piece : Pieces)
        {
            bGood = bGood && !Piece.Bytes.IsEmpty();
            FPackBlock& Block = Table.Blocks.Emplace();
            Block.Offset = Offset;
            Block.Stored = static_cast<uint32>(Piece.Stored.Num());
            Block.Size = static_cast<uint32>(Piece.Bytes.Num());
            Block.Proof = Piece.Proof;
            File.write(reinterpret_cast<const char*>(Piece.Stored.GetData()), Piece.Stored.Num());
            Offset += Block.Stored;
        }
        Pieces.Clear();
    };

    // Small files share a block and never lie in two; one that needs more has its blocks for itself
    bool bShares = false;
    for (const FPackInput& Input : Inputs)
    {
        const TResult<TArray<uint8>> Bytes = LFileSystemLibrary::ReadBinaryFile(Input.Source);
        ENGINE_RETURN_IF_ERROR(Bytes);
        const TArrayView<const uint8> All = Bytes.GetValue();
        const bool bFits = bShares && All.Num() <= FPackBlock::MostBytes - Pieces.Last().Bytes.Num();
        if (!bFits && Pieces.Num() >= BlocksAtOnce)
        {
            Flush();
        }
        FPackEntry& Entry = Table.Entries.Emplace();
        Entry.Path = Input.Path;
        Entry.Size = static_cast<uint64>(All.Num());
        Entry.Block = Table.Blocks.Num() + Pieces.Num() - (bFits ? 1 : 0);
        Entry.Offset = bFits ? static_cast<uint32>(Pieces.Last().Bytes.Num()) : 0u;
        if (bFits)
        {
            Pieces.Last().Bytes.Append(All.GetData(), All.Num());
        }
        else
        {
            for (int32 At = 0; At < All.Num(); At += FPackBlock::MostBytes)
            {
                Pieces.Emplace().Bytes.Append(All.GetData() + At, LMathLibrary::Min(All.Num() - At, FPackBlock::MostBytes));
            }
            bShares = !All.IsEmpty() && All.Num() < FPackBlock::MostBytes;
        }
        ++Report.Files;
        Report.Bytes += Entry.Size;
    }
    Flush();
    TArray<uint8> TableBytes;
    LBinaryLibrary::Write(TableBytes, Table);
    TArray<uint8> Stored = MakePieces(TableBytes);
    bGood = Seal(Stored, Header.Salt, TableNumber, Cipher.Get(), Header.TableProof) && bGood;
    Header.TableOffset = Offset;
    Header.TableStored = static_cast<uint32>(Stored.Num());
    Header.TableSize = static_cast<uint32>(TableBytes.Num());
    File.write(reinterpret_cast<const char*>(Stored.GetData()), Stored.Num());
    File.seekp(0);
    File.write(reinterpret_cast<const char*>(&Header), sizeof(Header));
    File.close();
    if (!bGood || !File)
    {
        (void)LFileSystemLibrary::DeleteFile(Temporary);
        return bGood ? MakeError("Cannot write '{}'. Is there room on the disk?", Path) : MakeError("The files of '{}' cannot be encrypted.", Path);
    }
    ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::Replace(Temporary, Path));
    Report.PackedBytes = Offset + Header.TableStored;
    return Report;
}
