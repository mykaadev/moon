#pragma once

#include "Commands.h"
#include "CoreMinimal.h"

// The level that a tool has open in its world: its file, and each object's text as it was last
// loaded or saved, so Save writes only the objects that changed and removes the files of the
// ones that were deleted. Opening or starting a level clears the world and its undo history.
// A level is named by its folder under the content folder, such as "Levels/Arena"
//
//     MLevelDocument Level(Transactions, Types, ContentDirectory);
//     Level.Open("Levels/Arena");
//     ...
//     if (Level.GetUnsavedCount() > 0) { Level.Save(); }
//
// Owner of:   the level's file and its saved texts
// Writes:     New, Open, Save, SaveAs
// Reads:      IsUntitled, GetName, GetReference, GetLevelFile, GetUnsavedCount, ListLevels
// Events:     none
// Uses:       the world and the history of the transactions, the component registry, level files
// Saved:      the level's files
class MLevelDocument final
{
public: // Functions
    /** The level of InTransactions's world, whose components InTypes lists, in the content folder InContentDirectory; prefab instances are read and written through InPrefabs when given */
    MLevelDocument(MTransactions& InTransactions, const class MComponentRegistry& InTypes, FStringView InContentDirectory, class MPrefabLibrary* InPrefabs = nullptr);

    MLevelDocument(const MLevelDocument&) = delete;
    MLevelDocument& operator=(const MLevelDocument&) = delete;

    /** Starts a level without a file, in an empty world */
    void New();

    /** Opens the level Reference, such as "Levels/Arena", in the world. Returns how many entities it has */
    TResult<int32> Open(FStringView Reference);

    /** Writes the objects that changed and removes the files of the deleted ones. Fails for a level without a file. Returns how many files it changed */
    TResult<int32> Save();

    /** Gives the level the file Levels/Name/Name.level, which must not exist yet, makes it an asset with a .meta file, and writes every object. Returns how many files it wrote */
    TResult<int32> SaveAs(FStringView Name);

    /** True for a level that has no file yet */
    [[nodiscard]] bool IsUntitled() const { return LevelFile.IsEmpty(); }

    /** The level's name, such as "Arena", or "Untitled" */
    [[nodiscard]] FString GetName() const;

    /** The level's folder under the content folder, such as "Levels/Arena", or empty for an untitled level */
    [[nodiscard]] FString GetReference() const;

    /** The level file, or empty for an untitled level */
    [[nodiscard]] const FString& GetLevelFile() const { return LevelFile; }

    /** How many objects differ from their files: changed, added or deleted */
    [[nodiscard]] int32 GetUnsavedCount();

    /** True when Entity differs from its file, or has none yet */
    [[nodiscard]] bool IsUnsaved(FEntity Entity);

    /** The names of the objects that differ from their files, sorted, such as for a question before they are lost */
    [[nodiscard]] TArray<FString> GetUnsavedNames() const;

    /** A number that grows each time a level opens or a new one starts, so views can follow */
    [[nodiscard]] uint64 GetOpenCount() const { return OpenCount; }

    /** The entity that holds the level's settings */
    [[nodiscard]] FEntity GetSettings() const;

    /** The world that holds the level */
    [[nodiscard]] MWorld& GetWorld() const;

    /** Every level in the content folder, as references such as "Levels/Arena", sorted */
    [[nodiscard]] TArray<FString> ListLevels() const;

    /** The level file that Reference names in ContentDirectory: Levels/Arena is Levels/Arena/Arena.level */
    [[nodiscard]] static FString GetLevelFile(FStringView ContentDirectory, FStringView Reference);

    /** Checks that Name can name a level: letters, digits, _ and -, starting with a letter */
    [[nodiscard]] static TResult<void> ValidateName(FStringView Name);

private:
    /** The text of each authored entity of the world now, by its id */
    [[nodiscard]] TMap<FString, FString> WriteObjects() const;

    /** Writes the changed objects to LevelFile and removes the deleted ones */
    TResult<int32> WriteChanges();

    /** Makes the settings entity when the level has none, as it was when loaded, so it is not an unsaved change */
    void EnsureSettings();

    /** Empties the world and the history, and forgets the file */
    void Clear();

private: // Variables
    /** The undo history, whose world holds the level */
    MTransactions& Transactions;

    /** The component types */
    const class MComponentRegistry& Types;

    /** The content folder */
    FString ContentDirectory;

    /** The level file, or empty */
    FString LevelFile;

    /** Each object's text as it was last loaded or saved, by its id */
    TMap<FString, FString> Saved;

    /** The history's change count when the unsaved count was last counted */
    uint64 CountedAt = UINT64_MAX;

    /** The unsaved count then */
    int32 UnsavedCount = 0;

    /** The project's prefabs, or null */
    class MPrefabLibrary* Prefabs = nullptr;

    /** The ids of the entities that differ from their files then */
    TArray<FString> UnsavedIds;

    /** Grows with each New and Open */
    uint64 OpenCount = 0;
};

// The level commands: level.new, level.open (Ctrl O), level.saveAs and file.saveAll (Ctrl S).
// Opening or starting a level with unsaved changes fails unless --discard is given
class FLevelCommands final
{
public: // Functions
    FLevelCommands() = delete;

    /** Registers the commands for Level. CanEdit is false while the level must not change, such as while a game plays; OnLevelAdded runs after level.saveAs made a new level asset. Either may be null */
    static void Register(MCommands& Commands, MLevelDocument& Level, const TFunction<bool()>& CanEdit, const TFunction<void()>& OnLevelAdded = {});

    /** Removes them */
    static void Unregister(MCommands& Commands);
};
