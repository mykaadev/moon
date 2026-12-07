#include "SaveGame/MSaveGames.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Reflection/Library/FPropertyText.h"
#include "Strings/Library/FChar.h"

// The header of a save file: the type of the struct it holds, and the file layout's version
struct MSTRUCT() FSaveGameHeader final
{
    MPROPERTY()
    FString Type;

    MPROPERTY()
    int32 Format = 0;
};

MSaveGames::MSaveGames(FString InDirectory)
    : Directory(MoveTemp(InDirectory))
{
}

TResult<void> MSaveGames::SaveStruct(FStringView Slot, const FStructInfo& Struct, const void* Object)
{
    if (const TResult<void> Checked = CheckSlotName(Slot); Checked.IsError())
    {
        return Checked;
    }
    const FSaveGameHeader Header{.Type = Struct.Name, .Format = FileFormat};
    const FString Text = FString::Format("{}\n[Values]\n{}", FPropertyText::WriteDocument(FReflection::GetStruct<FSaveGameHeader>(), &Header, "SaveGame"), FPropertyText::Write(Struct, Object, true, "Values"));
    if (Directory.IsEmpty())
    {
        MemorySlots.Add(FString(Slot), Text);
        return {};
    }
    if (const TResult<void> Made = FFileSystem::CreateDirectories(Directory); Made.IsError())
    {
        return Made;
    }
    return FFileSystem::WriteTextFile(GetSlotPath(Slot), Text);
}

TResult<bool> MSaveGames::LoadStruct(FStringView Slot, const FStructInfo& Struct, void* Object) const
{
    const TResult<TOptional<FString>> Text = ReadSlot(Slot);
    if (Text.IsError())
    {
        return Text.GetError();
    }
    if (!Text->IsSet())
    {
        return false;
    }

    // The header must name the same type, so one save is never read as another
    FSaveGameHeader Header;
    if (const TResult<void> Read = FPropertyText::Read(FReflection::GetStruct<FSaveGameHeader>(), &Header, Text->GetValue(), "SaveGame"); Read.IsError())
    {
        return MakeError("The save '{}' cannot be read: {}", Slot, Read.GetError().Message);
    }
    if (Header.Type != Struct.Name)
    {
        return MakeError("The save '{}' holds a {}, not a {}.", Slot, Header.Type.IsEmpty() ? FString("save of no type") : Header.Type, Struct.Name);
    }
    if (const TResult<void> Read = FPropertyText::Read(Struct, Object, Text->GetValue(), "Values"); Read.IsError())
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
    if (const TResult<void> Checked = CheckSlotName(Slot); Checked.IsError())
    {
        return Checked;
    }
    if (Directory.IsEmpty())
    {
        MemorySlots.Remove(FString(Slot));
        return {};
    }
    const FString Path = GetSlotPath(Slot);
    return FFileSystem::IsFile(Path) ? FFileSystem::DeleteFile(Path) : TResult<void>();
}

TResult<TOptional<FString>> MSaveGames::ReadSlot(FStringView Slot) const
{
    if (const TResult<void> Checked = CheckSlotName(Slot); Checked.IsError())
    {
        return Checked.GetError();
    }
    if (Directory.IsEmpty())
    {
        const FString* const Text = MemorySlots.Find(FString(Slot));
        return Text != nullptr ? TOptional<FString>(*Text) : TOptional<FString>();
    }
    const FString Path = GetSlotPath(Slot);
    if (!FFileSystem::IsFile(Path))
    {
        return TOptional<FString>();
    }
    TResult<FString> Text = FFileSystem::ReadTextFile(Path);
    if (Text.IsError())
    {
        return Text.GetError();
    }
    return TOptional<FString>(Text.StealValue());
}

FString MSaveGames::GetSlotPath(FStringView Slot) const
{
    return FPath::Combine(Directory, FString::Format("{}.sav", Slot));
}

TResult<void> MSaveGames::CheckSlotName(FStringView Slot)
{
    bool bValid = !Slot.IsEmpty();
    for (int32 Index = 0; Index < Slot.Len() && bValid; ++Index)
    {
        const char Character = Slot[Index];
        bValid = FChar::IsAlphaNumeric(Character) || Character == '-' || Character == '_';
    }
    if (!bValid)
    {
        return MakeError("'{}' is not a save slot name: use letters, digits, '-' and '_'.", Slot);
    }
    return {};
}
