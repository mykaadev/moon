#pragma once

#include "Assets/Types/FAssetId.h"
#include "Authoring/SceneEditing/Types/FSceneBackup.h"
#include "Authoring/SceneEditing/Types/FSceneKey.h"
#include "Authoring/SceneEditing/Types/ScenesTypes.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"

// The open scene or prefab document: its file and each object's last text
class MSceneDocument final
{
public: // Functions
    /** The scene of InTransactions's world, in InContentDirectory; InJobs reads its files when it is given */
    MSceneDocument(MTransactions& InTransactions, const class MComponentRegistry& InTypes,
        FStringView InContentDirectory, class SPrefabLibrarySubsystem* InPrefabs = nullptr, class MJobSystem* InJobs = nullptr);

    MSceneDocument(const MSceneDocument&) = delete;
    MSceneDocument& operator=(const MSceneDocument&) = delete;

    /** Starts a scene without a file, in an empty world */
    void New();

    /** Opens the scene or prefab file File in the world and returns its entity count */
    TResult<int32> Open(FStringView File);

    /** Writes the objects that changed and removes the files of the deleted ones */
    TResult<int32> Save(bool bForce = false);

    /** Writes them as Save does, right after CheckConflicts found nothing: it does not read the files again */
    TResult<int32> SaveChecked();

    /** The sorted names of objects whose files changed outside; identical files are no conflict */
    [[nodiscard]] TArray<FString> GetConflicts();

    /** Why Save would fail because of conflicts, or nothing */
    [[nodiscard]] TResult<void> CheckConflicts();

    /** Gives the scene a new file Scenes/Name.asset, and writes every object */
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

    /** The scene file under the content folder without its extension, such as "Scenes/Arena" */
    [[nodiscard]] FString GetReference() const;

    /** The scene file, or empty for an untitled scene */
    [[nodiscard]] const FString& GetSceneFile() const { return SceneFile; }

    /** The folder of the document's entity files, or empty when untitled */
    [[nodiscard]] const FString& GetEntitiesDirectory() const { return EntitiesDirectory; }

    /** The asset id of the scene or prefab, from its file; invalid for an untitled scene */
    [[nodiscard]] FAssetId GetAssetId() const { return AssetId; }

    /** Fails when an instance of Placed here would put the document in itself, at any depth, as saved or as it is in Open */
    [[nodiscard]] TResult<void> CheckCanHold(FAssetId Placed, TArrayView<const MSceneDocument* const> Open = {}) const;

    /** Reads the asset id again from the document's file */
    void ReadAssetId();

    /** How many objects differ from their files: changed, added or deleted */
    [[nodiscard]] int32 GetUnsavedCount();

    /** True when Entity differs from its file, or has none yet */
    [[nodiscard]] bool IsUnsaved(FEntity Entity);

    /** The names of the objects that differ from their files, sorted */
    [[nodiscard]] TArray<FString> GetUnsavedNames() const;

    /** The objects that differ from their files, as text to keep elsewhere */
    [[nodiscard]] FSceneBackup WriteBackup();

    /** Puts the objects of Backup in the world as one change that can be undone, and saves nothing */
    TResult<void> RestoreBackup(const FSceneBackup& Backup);

    /** A number that grows each time a scene opens or a new one starts, so views can follow */
    [[nodiscard]] uint64 GetOpenCount() const { return OpenCount; }

    /** What a view of the document depends on, with the assets of Assets; a view keeps what it made while this is the same */
    [[nodiscard]] FSceneKey MakeKey(const class MAssetRegistry& Assets) const;

    /** The entity that holds the scene's settings */
    [[nodiscard]] FEntity GetSettings() const;

    /** The world that holds the scene */
    [[nodiscard]] MWorld& GetWorld() const;

    /** The prefabs that instances are read and written through, or null */
    [[nodiscard]] class SPrefabLibrarySubsystem* GetPrefabs() const { return Prefabs; }

    /** The prefab file that Reference names in ContentDirectory */
    [[nodiscard]] static FString GetPrefabFile(FStringView ContentDirectory, FStringView Reference);

    /** The scene file that Reference names in ContentDirectory */
    [[nodiscard]] static FString GetSceneFile(FStringView ContentDirectory, FStringView Reference);

    /** Checks that Name can name a scene: letters, digits, _ and -, starting with a letter */
    [[nodiscard]] static TResult<void> ValidateName(FStringView Name);

    /** True when Path's file on disk differs from what the document last loaded or saved */
    [[nodiscard]] bool IsChangedOnDisk(FStringView Path) const;

    /** True when an instance opened without its prefab and the prefab can now be read */
    [[nodiscard]] bool HasReturnedPrefab() const;

private: // Functions
    /** The text of each authored entity of the world now, by its id */
    [[nodiscard]] TMap<FEntityId, FString> WriteObjects() const;

    /** The entity that is saved as the object Id, or an invalid handle */
    [[nodiscard]] FEntity FindObject(FEntityId Id) const;

    /** The entity whose file has the name Id, or an invalid handle */
    [[nodiscard]] FEntity FindObject(FStringView Id) const;

    /** The ids of the objects that may differ from their files in another way than when they were last compared */
    [[nodiscard]] TSet<FEntityId> FindTouched() const;

    /** The entity that Entity is saved in: itself, or the root of its instance; invalid when it is not saved */
    [[nodiscard]] static FEntity GetObject(FEntity Entity);

    /** True when neither the history nor a prefab changed anything since the unsaved ids were found */
    [[nodiscard]] bool IsCounted() const;

    /** Notes that the unsaved ids are right for the world as it is now */
    void SetCounted();

    /** How often the prefabs were forgotten so far */
    [[nodiscard]] uint64 GetPrefabCount() const;

    /** The ids of the saved objects that the world no longer has */
    [[nodiscard]] TArray<FEntityId> FindDeleted() const;

    /** Writes the changed objects to SceneFile and removes the deleted ones */
    TResult<int32> WriteChanges();

    /** Rewrites the document's file with the same id */
    TResult<void> WriteDocumentFile();

    /** The text of each of the document's entity files now, by the object's id; empty when unreadable */
    [[nodiscard]] TMap<FString, FString> ReadDisk() const;

    /** True when the file of the object Id has the Stamp that it had as it was last read or written here, so OnDisk has its text */
    [[nodiscard]] bool IsAsKnown(FStringView Id, const TOptional<uint64>& Stamp) const;

    /** The content folder that holds File and the entity folder of Id; the project's when none does */
    [[nodiscard]] FString FindContentRoot(FStringView File, const FAssetId& Id) const;

    /** Text of an object file with \n line ends, to compare; empty when the file was unreadable */
    [[nodiscard]] static FString MakeDiskText(const TResult<FString>& Text);

    /** The name in the object text Text, or Id when it has none */
    [[nodiscard]] static FString ReadObjectName(FStringView Text, FStringView Id);

    /** The file of the object whose id is Id */
    [[nodiscard]] FString GetObjectFile(FStringView Id) const;

    /** Records and destroys the objects of Backup and what is under them; the texts of what must come back */
    [[nodiscard]] TArray<FString> RemoveForBackup(const FSceneBackup& Backup);

    /** Makes the settings entity and any missing settings structs, without marking them unsaved */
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

    /** The folder of the scene's entity files, or empty */
    FString EntitiesDirectory;

    /** Each object's text as it was last loaded or saved, by its id */
    TMap<FEntityId, FString> Saved;

    /** Each object file's text as last read or written here */
    TMap<FString, FString> OnDisk;

    /** The change stamp of each of those files then, so that a file that did not change is not read again */
    TMap<FString, uint64> Stamps;

    /** The history's change count when the objects were last compared with their files, or the largest number when all must be */
    uint64 CountedAt = UINT64_MAX;

    /** How often the prefabs were forgotten then */
    uint64 CountedPrefabs = 0;

    /** The project's prefabs, or null */
    class SPrefabLibrarySubsystem* Prefabs = nullptr;

    /** The worker threads, or null */
    class MJobSystem* Jobs = nullptr;

    /** The ids of the objects that differ from their files then: changed, added or deleted */
    TSet<FEntityId> UnsavedIds;

    /** Grows with each New and Open */
    uint64 OpenCount = 0;

    /** Grows each time the objects are written */
    uint64 SaveCount = 0;
};
