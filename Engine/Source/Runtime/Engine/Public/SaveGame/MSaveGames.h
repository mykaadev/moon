#pragma once

#include "CoreMinimal.h"
#include "Reflection/Library/FReflection.h"

// Keeps a game's progress between runs in named save slots. A save is a reflected struct; its
// properties are written as TOML, under a header that names the struct's type, through a
// temporary file so a crash never leaves half a save. Without a folder, as in automated runs,
// the slots live in memory only
//
//     FMyProgress Progress;
//     TResult<bool> Found = Application.GetSaveGames().Load("Progress", Progress);
//     Progress.Level = 3;
//     Application.GetSaveGames().Save("Progress", Progress);
class MSaveGames final
{
public: // Functions
    /** Save slots in the folder InDirectory, which is made when first written; in memory when it is empty */
    explicit MSaveGames(FString InDirectory);

    /** Writes Object to the slot Slot, replacing what it held */
    template <typename SaveType>
    TResult<void> Save(FStringView Slot, const SaveType& Object)
    {
        return SaveStruct(Slot, FReflection::GetStruct<SaveType>(), &Object);
    }

    /** Reads the slot Slot into Object; false, with Object untouched, when the slot holds nothing */
    template <typename SaveType>
    [[nodiscard]] TResult<bool> Load(FStringView Slot, SaveType& Object) const
    {
        return LoadStruct(Slot, FReflection::GetStruct<SaveType>(), &Object);
    }

    /** True when the slot Slot holds a save */
    [[nodiscard]] bool Exists(FStringView Slot) const;

    /** Empties the slot Slot */
    TResult<void> Delete(FStringView Slot);

    /** The folder of the slots; empty when they live in memory */
    [[nodiscard]] const FString& GetDirectory() const { return Directory; }

private:
    /** Writes Object, an instance of Struct, to the slot Slot */
    TResult<void> SaveStruct(FStringView Slot, const FStructInfo& Struct, const void* Object);

    /** Reads the slot Slot into Object, an instance of Struct; false when the slot holds nothing */
    [[nodiscard]] TResult<bool> LoadStruct(FStringView Slot, const FStructInfo& Struct, void* Object) const;

    /** The text of the slot Slot; empty when it holds nothing */
    [[nodiscard]] TResult<TOptional<FString>> ReadSlot(FStringView Slot) const;

    /** The file of the slot Slot */
    [[nodiscard]] FString GetSlotPath(FStringView Slot) const;

    /** An error when Slot is not a name of letters, digits, '-' and '_' */
    [[nodiscard]] static TResult<void> CheckSlotName(FStringView Slot);

private: // Variables
    /** The folder of the slots; empty when they live in memory */
    FString Directory;

    /** The slots' texts, by slot, when they live in memory */
    TMap<FString, FString> MemorySlots;

    /** The version of the save file layout, written in every save */
    static constexpr int32 FileFormat = 1;
};
