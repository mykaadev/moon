#pragma once

#include "Commands.h"
#include "CoreMinimal.h"

// The scene that a tool has open in its world: its file, and each object's text as it was last
// loaded or saved, so Save writes only the objects that changed and removes the files of the
// ones that were deleted. Opening or starting a scene clears the world and its undo history.
// A scene is named by its folder under the content folder, such as "Scenes/Arena"
//
//     MSceneDocument Scene(Transactions, Types, ContentDirectory);
//     Scene.Open("Scenes/Arena");
//     ...
//     if (Scene.GetUnsavedCount() > 0) { Scene.Save(); }
//
// Owner of:   the scene's file and its saved texts
// Writes:     New, Open, Save, SaveAs
// Reads:      IsUntitled, GetName, GetReference, GetSceneFile, GetUnsavedCount, ListScenes
// Events:     none
// Uses:       the world and the history of the transactions, the component registry, scene files
// Saved:      the scene's files
class MSceneDocument final
{
public: // Functions
    /** The scene of InTransactions's world, whose components InTypes lists, in the content folder InContentDirectory; prefab instances are read and written through InPrefabs when given */
    MSceneDocument(MTransactions& InTransactions, const class MComponentRegistry& InTypes, FStringView InContentDirectory, class MPrefabLibrary* InPrefabs = nullptr);

    MSceneDocument(const MSceneDocument&) = delete;
    MSceneDocument& operator=(const MSceneDocument&) = delete;

    /** Starts a scene without a file, in an empty world */
    void New();

    /** Opens the scene Reference, such as "Scenes/Arena", in the world. Returns how many entities it has */
    TResult<int32> Open(FStringView Reference);

    /** Writes the objects that changed and removes the files of the deleted ones. Fails for a scene without a file. Returns how many files it changed */
    TResult<int32> Save();

    /** Gives the scene the file Scenes/Name/Name.scene, which must not exist yet, makes it an asset with a .meta file, and writes every object. Returns how many files it wrote */
    TResult<int32> SaveAs(FStringView Name);

    /** True for a scene that has no file yet */
    [[nodiscard]] bool IsUntitled() const { return SceneFile.IsEmpty(); }

    /** The scene's name, such as "Arena", or "Untitled" */
    [[nodiscard]] FString GetName() const;

    /** The scene's folder under the content folder, such as "Scenes/Arena", or empty for an untitled scene */
    [[nodiscard]] FString GetReference() const;

    /** The scene file, or empty for an untitled scene */
    [[nodiscard]] const FString& GetSceneFile() const { return SceneFile; }

    /** How many objects differ from their files: changed, added or deleted */
    [[nodiscard]] int32 GetUnsavedCount();

    /** True when Entity differs from its file, or has none yet */
    [[nodiscard]] bool IsUnsaved(FEntity Entity);

    /** The names of the objects that differ from their files, sorted, such as for a question before they are lost */
    [[nodiscard]] TArray<FString> GetUnsavedNames() const;

    /** A number that grows each time a scene opens or a new one starts, so views can follow */
    [[nodiscard]] uint64 GetOpenCount() const { return OpenCount; }

    /** The entity that holds the scene's settings */
    [[nodiscard]] FEntity GetSettings() const;

    /** The world that holds the scene */
    [[nodiscard]] MWorld& GetWorld() const;

    /** The prefabs that instances are read and written through, or null */
    [[nodiscard]] class MPrefabLibrary* GetPrefabs() const { return Prefabs; }

    /** Every scene in the content folder, as references such as "Scenes/Arena", sorted */
    [[nodiscard]] TArray<FString> ListScenes() const;

    /** The scene file that Reference names in ContentDirectory: Scenes/Arena is Scenes/Arena/Arena.scene */
    [[nodiscard]] static FString GetSceneFile(FStringView ContentDirectory, FStringView Reference);

    /** Checks that Name can name a scene: letters, digits, _ and -, starting with a letter */
    [[nodiscard]] static TResult<void> ValidateName(FStringView Name);

private:
    /** The text of each authored entity of the world now, by its id */
    [[nodiscard]] TMap<FString, FString> WriteObjects() const;

    /** Writes the changed objects to SceneFile and removes the deleted ones */
    TResult<int32> WriteChanges();

    /** Makes the settings entity when the scene has none, as it was when loaded, so it is not an unsaved change */
    void EnsureSettings();

    /** Empties the world and the history, and forgets the file */
    void Clear();

private: // Variables
    /** The undo history, whose world holds the scene */
    MTransactions& Transactions;

    /** The component types */
    const class MComponentRegistry& Types;

    /** The content folder */
    FString ContentDirectory;

    /** The scene file, or empty */
    FString SceneFile;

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

// The scene commands: scene.new, scene.open (Ctrl O), scene.saveAs and file.saveAll (Ctrl S).
// Opening or starting a scene with unsaved changes fails unless --discard is given
class FSceneCommands final
{
public: // Functions
    FSceneCommands() = delete;

    /** Registers the commands for Scene. CanEdit is false while the scene must not change, such as while a game plays; OnSceneAdded runs after scene.saveAs made a new scene asset. Either may be null */
    static void Register(MCommands& Commands, MSceneDocument& Scene, const TFunction<bool()>& CanEdit, const TFunction<void()>& OnSceneAdded = {});

    /** Removes them */
    static void Unregister(MCommands& Commands);
};
