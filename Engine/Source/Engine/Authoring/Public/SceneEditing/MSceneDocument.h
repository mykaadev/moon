#pragma once

#include "Assets/FAssetId.h"
#include "Commands/MCommands.h"
#include "CoreMinimal.h"
#include "SceneEditing/ScenesTypes.h"
#include "Transactions/MTransactions.h"

// The document that a tool has open in its world, a scene or a prefab: its file, and each
// object's text as it was last loaded or saved, so Save writes only the objects that changed and
// removes the files of the ones that were deleted. Both types keep one file per object; a scene
// also has its World Settings. Opening or starting a document clears the world and its undo
// history. A document opens from its .scene or .prefab file and is named by its folder under the
// content folder, such as "Scenes/Arena" or "Prefabs/Ship"
//
// The document also knows what its files held when it last read or wrote them. When another program
// changed them since, Save fails and writes nothing, unless it is forced
//
//     MSceneDocument Scene(Transactions, Types, ContentDirectory);
//     Scene.Open(MSceneDocument::GetSceneFile(ContentDirectory, "Scenes/Arena"));
//     ...
//     if (Scene.GetUnsavedCount() > 0) { Scene.Save(); }
class MSceneDocument final
{
public: // Functions
    /** The scene of InTransactions's world, whose components InTypes lists, in the content folder InContentDirectory;
     *  prefab instances are read and written through InPrefabs when given */
    MSceneDocument(MTransactions& InTransactions, const class MComponentRegistry& InTypes,
        FStringView InContentDirectory, class MPrefabLibrary* InPrefabs = nullptr);

    MSceneDocument(const MSceneDocument&) = delete;
    MSceneDocument& operator=(const MSceneDocument&) = delete;

    /** Starts a scene without a file, in an empty world */
    void New();

    /** Opens the scene or prefab file File, such as ".../Scenes/Arena/Arena.scene", in the world: a prefab when it
     *  is a .prefab file. Returns how many entities it has */
    TResult<int32> Open(FStringView File);

    /** Writes the objects that changed and removes the files of the deleted ones. Returns how many files it changed.
     *  Fails for a scene without a file, and when GetConflicts has names. With bForce the objects changed here are
     *  written over the files all the same, a deleted document is written whole again, and the document then opens
     *  again when its files hold other changes */
    TResult<int32> Save(bool bForce = false);

    /** The names of the objects whose files another program changed, added or deleted since they were read or written
     *  here, sorted, when there is something to save; a file that holds what Save would write is no conflict */
    [[nodiscard]] TArray<FString> GetConflicts();

    /** Why Save would fail because of conflicts, or nothing */
    [[nodiscard]] TResult<void> CheckConflicts();

    /** Gives the scene the file Scenes/Name/Name.scene, which must not exist yet, makes it an asset with a .meta file,
     *  and writes every object. Returns how many files it wrote */
    TResult<int32> SaveAs(FStringView Name);

    /** What type of document this is */
    [[nodiscard]] EDocumentType GetType() const { return Type; }

    /** True for a prefab */
    [[nodiscard]] bool IsPrefab() const { return Type == EDocumentType::Prefab; }

    /** The content folder its files are in */
    [[nodiscard]] const FString& GetContentDirectory() const { return ContentDirectory; }

    /** The component types it reads and writes */
    [[nodiscard]] const class MComponentRegistry& GetTypes() const { return Types; }

    /** True for a scene that has no file yet */
    [[nodiscard]] bool IsUntitled() const { return SceneFile.IsEmpty(); }

    /** The scene's name, such as "Arena", or "Untitled" */
    [[nodiscard]] FString GetName() const;

    /** The scene's folder under the content folder, such as "Scenes/Arena", or empty for an untitled scene */
    [[nodiscard]] FString GetReference() const;

    /** The scene file, or empty for an untitled scene */
    [[nodiscard]] const FString& GetSceneFile() const { return SceneFile; }

    /** The asset id of the scene or prefab file, from its .meta file; invalid for an untitled scene */
    [[nodiscard]] FAssetId GetAssetId() const { return AssetId; }

    /** Reads the asset id again from the .meta file beside the document's file, which may be written after Open */
    void ReadAssetId();

    /** How many objects differ from their files: changed, added or deleted */
    [[nodiscard]] int32 GetUnsavedCount();

    /** True when Entity differs from its file, or has none yet */
    [[nodiscard]] bool IsUnsaved(MEntity Entity);

    /** The names of the objects that differ from their files, sorted, such as for a question before they are lost */
    [[nodiscard]] TArray<FString> GetUnsavedNames() const;

    /** A number that grows each time a scene opens or a new one starts, so views can follow */
    [[nodiscard]] uint64 GetOpenCount() const { return OpenCount; }

    /** The entity that holds the scene's settings */
    [[nodiscard]] MEntity GetSettings() const;

    /** The world that holds the scene */
    [[nodiscard]] MWorld& GetWorld() const;

    /** The prefabs that instances are read and written through, or null */
    [[nodiscard]] class MPrefabLibrary* GetPrefabs() const { return Prefabs; }

    /** The prefab file that Reference names in ContentDirectory: Prefabs/Ship is Prefabs/Ship/Ship.prefab */
    [[nodiscard]] static FString GetPrefabFile(FStringView ContentDirectory, FStringView Reference);

    /** The scene file that Reference names in ContentDirectory: Scenes/Arena is Scenes/Arena/Arena.scene */
    [[nodiscard]] static FString GetSceneFile(FStringView ContentDirectory, FStringView Reference);

    /** Checks that Name can name a scene: letters, digits, _ and -, starting with a letter */
    [[nodiscard]] static TResult<void> ValidateName(FStringView Name);

    /** True when Path is an object file of this document whose text on disk is not what the document last loaded or
     *  saved: another program changed, added or removed it */
    [[nodiscard]] bool IsChangedOnDisk(FStringView Path) const;

    /** True when an instance was opened without its prefab, and the prefab can be read now: the document shows the
     *  whole instance once it opens again */
    [[nodiscard]] bool HasReturnedPrefab() const;

private: // Functions
    /** The text of each authored entity of the world now, by its id */
    [[nodiscard]] TMap<FString, FString> WriteObjects() const;

    /** Writes the changed objects to SceneFile and removes the deleted ones */
    TResult<int32> WriteChanges();

    /** Writes the document's own file and its .meta file, with the id it had, after they were deleted; every object
     *  then counts as changed */
    TResult<void> WriteDocumentFile();

    /** The text of each object file beside the document file File now, by the object's id */
    [[nodiscard]] static TMap<FString, FString> ReadDisk(FStringView File);

    /** The text of the object file Path with lines that end in \n, which a version control program may change; empty
     *  when it cannot be read */
    [[nodiscard]] static FString ReadDiskText(FStringView Path);

    /** The name in the object text Text, or Id when it has none */
    [[nodiscard]] static FString ReadObjectName(FStringView Text, FStringView Id);

    /** The file of the object whose id is Id */
    [[nodiscard]] FString GetObjectFile(FStringView Id) const;

    /** Makes the settings entity when the scene has none, and gives it the settings structs it lacks, without counting
     *  either as unsaved */
    void EnsureSettings();

    /** Empties the world and the history, and forgets the file */
    void Clear();

private: // Variables
    /** What type of document is open */
    EDocumentType Type = EDocumentType::Scene;

    /** The undo history, whose world holds the scene */
    MTransactions& Transactions;

    /** The component types */
    const class MComponentRegistry& Types;

    /** The content folder */
    FString ContentDirectory;

    /** The scene file, or empty */
    FString SceneFile;

    /** The asset id of the scene file, or invalid */
    FAssetId AssetId;

    /** Each object's text as it was last loaded or saved, by its id */
    TMap<FString, FString> Saved;

    /** The text of each object file as it was last read or written here, by the object's id. It differs from Saved
     *  for a file that this engine did not write */
    TMap<FString, FString> OnDisk;

    /** The history's change count when the unsaved count was last counted */
    uint64 CountedAt = UINT64_MAX;

    /** The unsaved count then */
    int32 UnsavedCount = 0;

    /** The project's prefabs, or null */
    class MPrefabLibrary* Prefabs = nullptr;

    /** The ids of the entities that differ from their files then */
    TSet<FString> UnsavedIds;

    /** Grows with each New and Open */
    uint64 OpenCount = 0;
};
