#include "Core/Packing/Objects/MPackedFile.h"

#include "Core/Binary/Libraries/LBinaryLibrary.h"
#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Core/Packing/Libraries/LCompressionLibrary.h"
#include "Core/Packing/Libraries/LPackWriterLibrary.h"
#include "Core/Packing/Objects/MCipher.h"
#include "Core/Packing/Objects/MMappedFile.h"

MPackedFile::MPackedFile() = default;

MPackedFile::~MPackedFile() = default;

bool MPackedFile::IsBefore(FStringView Left, FStringView Right)
{
    const auto Lower = [](char Letter) { return Letter >= 'A' && Letter <= 'Z' ? static_cast<char>(Letter + 32) : Letter; };
    const int32 Count = LMathLibrary::Min(Left.Len(), Right.Len());
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const uint8 A = static_cast<uint8>(Lower(Left[Index]));
        const uint8 B = static_cast<uint8>(Lower(Right[Index]));
        if (A != B)
        {
            return A < B;
        }
    }
    return Left.Len() < Right.Len();
}

TResult<TUniquePtr<MPackedFile>> MPackedFile::Open(FStringView Path, const FPackKey* Key)
{
    TResult<TUniquePtr<MMappedFile>> Opened = MMappedFile::Open(Path);
    ENGINE_RETURN_IF_ERROR(Opened);
    TUniquePtr<MPackedFile> Made(new MPackedFile());
    Made->Path = FString(Path);
    Made->File = Opened.StealValue();
    const uint64 Size = Made->File->GetSize();
    if (Size < sizeof(FPackHeader))
    {
        return MakeError("'{}' is not a packed file of a moon game.", Path);
    }
    LMemoryLibrary::Copy(&Made->Header, Made->File->GetBytes(0, static_cast<int32>(sizeof(FPackHeader))).GetData(), sizeof(FPackHeader));
    const FPackHeader& Header = Made->Header;
    if (Header.Tag != FPackHeader::RightTag)
    {
        return MakeError("'{}' is not a packed file of a moon game.", Path);
    }
    if (Header.Version != FPackHeader::RightVersion)
    {
        return MakeError("'{}' was made by another version of the engine. Pack the game again.", Path);
    }
    if ((Header.Flags & FPackHeader::Encrypted) != 0)
    {
        if (Key == nullptr || Key->GetId() != Header.KeyId)
        {
            return MakeError("'{}' is encrypted with another key than this program has. Pack the game and its chunks with the same key.", Path);
        }
        TResult<TUniquePtr<MCipher>> Cipher = MCipher::Create(*Key);
        ENGINE_RETURN_IF_ERROR(Cipher);
        Made->Cipher = Cipher.StealValue();
    }
    static constexpr uint32 MostTable = 1u << 30;
    if (Header.TableSize > MostTable || Header.TableStored > MostTable || Header.TableOffset > Size || Header.TableStored > Size - Header.TableOffset)
    {
        return MakeError("'{}' is damaged. Copy it again.", Path);
    }

    // The table is too large for one block, so it is a row of them, each with its size before it
    TArray<uint8> Bytes;
    Bytes.SetNum(static_cast<int32>(Header.TableSize));
    const TArrayView<const uint8> Stored = Made->File->GetBytes(Header.TableOffset, static_cast<int32>(Header.TableStored));
    if (!Made->Unpack(Stored, LPackWriterLibrary::TableNumber, Header.TableProof, Bytes))
    {
        return MakeError("'{}' is damaged. Copy it again.", Path);
    }
    LBinaryLibrary::FReader Reader;
    Reader.Bytes = Bytes;
    if (!LBinaryLibrary::Read(Reader, Made->Table))
    {
        return MakeError("'{}' is damaged. Copy it again.", Path);
    }

    // Nothing that a table says is believed before it is checked, so that a damaged one cannot read past the file
    for (const FPackBlock& Block : Made->Table.Blocks)
    {
        if (Block.Size > static_cast<uint32>(FPackBlock::MostBytes) || Block.Stored > Block.Size || Block.Offset > Size || Block.Stored > Size - Block.Offset)
        {
            return MakeError("'{}' is damaged. Copy it again.", Path);
        }
    }
    for (const FPackEntry& Entry : Made->Table.Entries)
    {
        const uint64 Blocks = (static_cast<uint64>(Entry.Offset) + Entry.Size + FPackBlock::MostBytes - 1) / FPackBlock::MostBytes;
        if (Entry.Block < 0 || Entry.Offset > static_cast<uint32>(FPackBlock::MostBytes) || Entry.Size > static_cast<uint64>(INT32_MAX)
            || static_cast<uint64>(Entry.Block) + Blocks > static_cast<uint64>(Made->Table.Blocks.Num()))
        {
            return MakeError("'{}' is damaged. Copy it again.", Path);
        }
    }
    return Made;
}

int32 MPackedFile::Find(FStringView EntryPath) const
{
    int32 Low = 0;
    int32 High = Table.Entries.Num();
    while (Low < High)
    {
        const int32 Middle = (Low + High) / 2;
        if (IsBefore(Table.Entries[Middle].Path, EntryPath))
        {
            Low = Middle + 1;
        }
        else
        {
            High = Middle;
        }
    }
    return Low < Table.Entries.Num() && !IsBefore(EntryPath, Table.Entries[Low].Path) ? Low : IndexNone;
}

uint64 MPackedFile::GetStamp(int32 Entry) const
{
    return HashCombine(Header.Salt, static_cast<uint64>(Entry) + 1);
}

bool MPackedFile::Unpack(TArrayView<const uint8> Stored, uint32 Number, const TStaticArray<uint8, 16>& Proof, TArrayView<uint8> Out) const
{
    TArray<uint8> Opened;
    if (Cipher.IsValid())
    {
        Opened.Append(Stored.GetData(), Stored.Num());
        if (!Cipher->Open(Header.Salt, Number, TArrayView<uint8>(Opened.GetData(), Opened.Num()), Proof))
        {
            return false;
        }
        Stored = Opened;
    }
    else
    {
        uint64 Hash = 0;
        LMemoryLibrary::Copy(&Hash, &Proof[0], sizeof(Hash));
        if (LHashLibrary::Bytes(Number, Stored) != Hash)
        {
            return false;
        }
    }
    if (Number == LPackWriterLibrary::TableNumber)
    {
        return LPackWriterLibrary::ReadPieces(Stored, Out);
    }
    if (Stored.Num() == Out.Num())
    {
        LMemoryLibrary::Copy(Out.GetData(), Stored.GetData(), static_cast<size_t>(Out.Num()));
        return true;
    }
    return LCompressionLibrary::Decompress(Stored, Out);
}

bool MPackedFile::ReadBlock(int32 Index, TArrayView<uint8> Out) const
{
    const FPackBlock& Block = Table.Blocks[Index];
    return Out.Num() == static_cast<int32>(Block.Size) && Unpack(File->GetBytes(Block.Offset, static_cast<int32>(Block.Stored)), static_cast<uint32>(Index), Block.Proof, Out);
}

TSharedPtr<const TArray<uint8>> MPackedFile::FindBlock(int32 Index) const
{
    {
        const MScopeLock Lock(Mutex);
        ++Asked;
        for (FKeptBlock& Each : Kept)
        {
            if (Each.Block == Index)
            {
                Each.Used = Asked;
                return Each.Bytes;
            }
        }
    }

    // Outside of the lock, so that threads read at the same time; two that want the same one both read it
    const TSharedPtr<TArray<uint8>> Bytes = MakeShared<TArray<uint8>>();
    Bytes->SetNum(static_cast<int32>(Table.Blocks[Index].Size));
    if (!ReadBlock(Index, TArrayView<uint8>(Bytes->GetData(), Bytes->Num())))
    {
        return nullptr;
    }
    const MScopeLock Lock(Mutex);
    FKeptBlock* Place = Kept.Num() < MostKept ? &Kept.Emplace() : &Kept[0];
    for (FKeptBlock& Each : Kept)
    {
        Place = Each.Used < Place->Used ? &Each : Place;
    }
    Place->Block = Index;
    Place->Used = Asked;
    Place->Bytes = Bytes;
    return Bytes;
}

TResult<TArray<uint8>> MPackedFile::Read(int32 Entry, uint64 Most) const
{
    const FPackEntry& Found = Table.Entries[Entry];
    TArray<uint8> Bytes;
    Bytes.SetNum(static_cast<int32>(LMathLibrary::Min(Found.Size, Most)));
    int32 Done = 0;
    uint32 Skip = Found.Offset;
    for (int32 Index = Found.Block; Done < Bytes.Num(); ++Index)
    {
        const int32 InBlock = static_cast<int32>(Table.Blocks[Index].Size);
        const int32 Count = LMathLibrary::Min(InBlock - static_cast<int32>(Skip), Bytes.Num() - Done);
        bool bGood = Count > 0;
        if (bGood && Skip == 0 && Count == InBlock)
        {
            // All of the block is for this file, so it goes straight to its place
            bGood = ReadBlock(Index, TArrayView<uint8>(Bytes.GetData() + Done, Count));
        }
        else if (bGood)
        {
            const TSharedPtr<const TArray<uint8>> Block = FindBlock(Index);
            bGood = Block.IsValid();
            if (bGood)
            {
                LMemoryLibrary::Copy(Bytes.GetData() + Done, Block->GetData() + Skip, static_cast<size_t>(Count));
            }
        }
        if (!bGood)
        {
            return MakeError("'{}' in '{}' is damaged. Copy the game again.", Found.Path, Path);
        }
        Done += Count;
        Skip = 0;
    }
    return Bytes;
}
