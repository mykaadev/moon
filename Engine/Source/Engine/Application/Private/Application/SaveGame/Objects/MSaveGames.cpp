#include "Application/SaveGame/Objects/MSaveGames.h"

#include "Application/SaveGame/Types/FSaveGameHeader.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Strings/Libraries/LCharLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"

MSaveGames::MSaveGames(FString InDirectory)
    : Directory(MoveTemp(InDirectory))
{
}

TResult<void> MSaveGames::SaveStruct(FStringView Slot, const FStructInfo& Struct, const void* Object)
{
    ENGINE_RETURN_IF_ERROR(CheckSlotName(Slot));
    FSaveGameHeader Header;
    Header.Type = Struct.Name;
    Header.Format = FileFormat;
    const FString Text = FString::Format("{}\n[Values]\n{}", LPropertyTextLibrary::WriteDocument(LReflectionLibrary::GetStruct<FSaveGameHeader>(), &Header, "SaveGame"), LPropertyTextLibrary::Write(Struct, Object, true, "Values"));
    if (Directory.IsEmpty())
    {
        MemorySlots.Add(FString(Slot), Text);
        return {};
    }
    return LFileSystemLibrary::WriteTextFile(GetSlotPath(Slot), Text);
}

TResult<bool> MSaveGames::LoadStruct(FStringView Slot, const FStructInfo& Struct, void* Object) const
{
    const TResult<TOptional<FString>> Text = ReadSlot(Slot);
    ENGINE_RETURN_IF_ERROR(Text);
    if (!Text->IsSet())
    {
        return false;
    }

    // The text is parsed once for its two tables, as a save can be large
    const TResult<FTomlNode> Root = FTomlNode::Parse(Text->GetValue());
    if (Root.IsError())
    {
        return MakeError("The save '{}' cannot be read: The text is not TOML: {}", Slot, Root.GetError().Message);
    }
    const auto ReadTable = [&Root](FStringView Name, const FStructInfo& Type, void* Target) -> TResult<void>
    {
        const FTomlNode Table = (*Root)[Name];
        if (!Table.IsTable())
        {
            return MakeError("There is no table [{}].", Name);
        }
        return LPropertyTextLibrary::Read(Type, Target, Table);
    };

    // The header must name the same type, so one save is never read as another
    FSaveGameHeader Header;
    if (const TResult<void> Read = ReadTable("SaveGame", LReflectionLibrary::GetStruct<FSaveGameHeader>(), &Header); Read.IsError())
    {
        return MakeError("The save '{}' cannot be read: {}", Slot, Read.GetError().Message);
    }
    if (Header.Type != Struct.Name)
    {
        return MakeError("The save '{}' holds a {}, not a {}.", Slot, Header.Type.IsEmpty() ? FString("save of no type") : Header.Type, Struct.Name);
    }
    if (const TResult<void> Read = ReadTable("Values", Struct, Object); Read.IsError())
    {
        return MakeError("The save '{}': {}", Slot, Read.GetError().Message);
    }
    return true;
}

bool MSaveGames::Exists(FStringView Slot) const
{
    const TResult<TOptional<FString>> Text = ReadSlot(Slot);
    return Text.IsOk() && Text->IsSet();
}

TResult<void> MSaveGames::Delete(FStringView Slot)
{
    ENGINE_RETURN_IF_ERROR(CheckSlotName(Slot));
    if (Directory.IsEmpty())
    {
        MemorySlots.Remove(FString(Slot));
        return {};
    }
    const FString Path = GetSlotPath(Slot);
    return LFileSystemLibrary::IsFile(Path) ? LFileSystemLibrary::DeleteFile(Path) : TResult<void>();
}

TResult<TOptional<FString>> MSaveGames::ReadSlot(FStringView Slot) const
{
    ENGINE_RETURN_IF_ERROR(CheckSlotName(Slot));
    if (Directory.IsEmpty())
    {
        const FString* const Text = MemorySlots.Find(FString(Slot));
        return Text != nullptr ? TOptional<FString>(*Text) : TOptional<FString>();
    }
    const FString Path = GetSlotPath(Slot);
    if (!LFileSystemLibrary::IsFile(Path))
    {
        return TOptional<FString>();
    }
    TResult<FString> Text = LFileSystemLibrary::ReadTextFile(Path);
    ENGINE_RETURN_IF_ERROR(Text);
    return TOptional<FString>(Text.StealValue());
}

FString MSaveGames::GetSlotPath(FStringView Slot) const
{
    return LPathLibrary::Combine(Directory, FString::Format("{}.sav", Slot));
}

TResult<void> MSaveGames::CheckSlotName(FStringView Slot)
{
    bool bValid = !Slot.IsEmpty();
    for (int32 Index = 0; Index < Slot.Len() && bValid; ++Index)
    {
        const char Character = Slot[Index];
        bValid = LCharLibrary::IsAlphaNumeric(Character) || Character == '-' || Character == '_';
    }
    if (!bValid)
    {
        return MakeError("'{}' is not a save slot name: use letters, digits, '-' and '_'.", Slot);
    }
    return {};
}
