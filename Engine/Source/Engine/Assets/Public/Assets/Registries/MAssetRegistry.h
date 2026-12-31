#pragma once

#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/AssetsTypes.h"
#include "Assets/Types/FAssetProblem.h"
#include "Core/CoreMinimal.h"
#include "Core/FileSystem/Types/FileSystemTypes.h"
#include "Core/Modules/Objects/MModule.h"

// Finds the assets of the project's content folder and its modules' Content folders
class MAssetRegistry final
{
public: // Functions
    /** Scans ContentDirectory; fails with every problem found. The threads of InJobs read the files when it is given */
    [[nodiscard]] static TResult<TUniquePtr<MAssetRegistry>> Create(FStringView ContentDirectory, const MAssetTypeRegistry& InAssetTypes,
        TArray<FModuleContent> ModuleContent = {}, class MJobSystem* InJobs = nullptr);

    /** Stops watching */
    ~MAssetRegistry();

    MAssetRegistry(const MAssetRegistry&) = delete;
    MAssetRegistry& operator=(const MAssetRegistry&) = delete;

    /** Scans the content folders again and reads the files that are new or changed; the next PollChanges names what is different */
    TResult<void> Rescan();

    /** How often the content folders were scanned */
    [[nodiscard]] uint64 GetScanCount() const { return ScanCount; }

    /** Starts watching the project's content folder for changes outside Shipping builds */
    void WatchFiles();

    /** Finds the files that changed since the last call; call once per frame */
    void PollChanges();

    /** Has the next PollChanges find what changed until now */
    void PollSoon();

    /** The content files that changed outside the program, as the last PollChanges found them */
    [[nodiscard]] const TArray<FFileChange>& GetChangedFiles() const { return ChangedFiles; }

    /** The ids whose file changed, or that a scan found new, moved or gone, as of the last PollChanges */
    [[nodiscard]] const TArray<FAssetId>& GetChangedAssets() const { return ChangedAssets; }

    /** How often PollChanges found changed assets; whoever does not look every frame keeps it to ask later what changed since */
    [[nodiscard]] uint64 GetChangeCount() const { return ChangeCount; }

    /** The ids of GetChangedAssets of every poll after GetChangeCount was Since, each once */
    [[nodiscard]] TArray<FAssetId> GetChangedAssets(uint64 Since) const;

    /** The text of asset Id's data, read now after checking it is of type Expected */
    [[nodiscard]] TResult<FString> LoadText(FAssetId Id, FName Expected) const;

    /** The data of asset Id, read now after checking it is of type Expected */
    [[nodiscard]] TResult<TArray<uint8>> LoadData(FAssetId Id, FName Expected) const;

    /** The asset with Id, or null when there is none */
    [[nodiscard]] const FAssetEntry* FindAsset(FAssetId Id) const { return Entries.Find(Id); }

    /** The file of the asset Id, checked to be of the type Expected */
    [[nodiscard]] TResult<FString> FindFile(FAssetId Id, FName Expected) const;

    /** Number of assets */
    [[nodiscard]] int32 Num() const { return Entries.Num(); }

    /** Every asset, sorted by file, for tools that list them */
    [[nodiscard]] TArray<FAssetEntry> GetEntries() const;

    /** Every asset of the type Type, sorted by file */
    [[nodiscard]] TArray<FAssetEntry> GetEntries(FName Type) const;

    /** The table that has Row; null for an asset with a file of its own */
    [[nodiscard]] const FAssetEntry* FindTable(const FAssetEntry& Row) const;

    /** The rows of the table Table, in the order of its file */
    [[nodiscard]] TArray<FAssetEntry> GetRows(const FAssetEntry& Table) const;

    /** The asset files that the last scan left out, such as one whose head cannot be read */
    [[nodiscard]] const TArray<FAssetProblem>& GetProblems() const { return Problems; }

    /** The project's content folder, where new assets go */
    [[nodiscard]] const FString& GetContentDirectory() const { return ContentDirectory; }

    /** The modules whose Content folders were scanned */
    [[nodiscard]] const TArray<FModuleContent>& GetModuleContent() const { return ModuleContent; }

    /** Fails for a module's asset, which a project uses but never changes */
    [[nodiscard]] static TResult<void> CheckCanChange(const FAssetEntry& Entry);

    /** What the path people see for Entry starts with: "Content", or the name of its module */
    [[nodiscard]] static FString GetRootName(const FAssetEntry& Entry);

    /** The path of Entry in its content folder, such as "Sprites/Ship.asset" */
    [[nodiscard]] FString GetContentPath(const FAssetEntry& Entry) const;

    /** The content folder that holds Entry: the project's, or its module's */
    [[nodiscard]] FString GetContentRoot(const FAssetEntry& Entry) const;

    /** The path people see for Entry, such as "Content/Meshes/Crate" */
    [[nodiscard]] FString GetDisplayPath(const FAssetEntry& Entry) const;

    /** The one line that names Entry in tooltips: name, type and path */
    [[nodiscard]] FString Describe(const FAssetEntry& Entry) const;

    /** The name people see for Entry: its file's name without the extension, such as "Ship" */
    [[nodiscard]] static FString GetDisplayName(const FAssetEntry& Entry);

    /** Resolves Text to an asset, of the types Wanted if given */
    [[nodiscard]] TResult<FAssetEntry> Resolve(FStringView Text, TArrayView<const FName> Wanted = {}) const;

    /** The asset that Text names, of the type Type */
    [[nodiscard]] TResult<FAssetEntry> Resolve(FStringView Text, FName Type) const
    {
        return Resolve(Text, TArrayView<const FName>(&Type, 1));
    }

    /** The word for Type in messages, such as "texture" or "input actions" */
    [[nodiscard]] FString GetNoun(FName Type) const;

    /** The name people see for Type, such as "Input" for input actions */
    [[nodiscard]] FString GetLabel(FName Type) const;

    /** The types the registry knows */
    [[nodiscard]] const MAssetTypeRegistry& GetAssetTypes() const { return AssetTypes; }

private: // Types
    /** A row of a table, as its file said when it was last read */
    struct FRowHead
    {
        /** Its path through the table, as LAssetTablesLibrary tells */
        FString Path;

        /** Its id; invalid when its head cannot be read */
        FAssetId Id;

        /** The name of its type */
        FString Type;

        /** Why its head cannot be read, or empty */
        FString Problem;

        /** The hash of its text, which tells the rows that changed from the others */
        uint64 Hash = 0;

        /** True when Other is the same asset, whatever its values */
        [[nodiscard]] bool IsSameAsset(const FRowHead& Other) const { return Path == Other.Path && Id == Other.Id && Type == Other.Type && Problem == Other.Problem; }
    };

    /** What the head of an asset file said when it was last read */
    struct FAssetHead
    {
        /** The file, as the watcher names it */
        FString Path;

        /** The asset's id; invalid when the head cannot be read */
        FAssetId Id;

        /** The name of the asset's type */
        FString Type;

        /** Why the head cannot be read, or empty */
        FString Problem;

        /** What else is wrong with it */
        TArray<FString> Warnings;

        /** The rows of a table, in their order */
        TArray<FRowHead> Rows;

        /** The file's change stamp then; not set when something is wrong, so that each scan reads the file and tells it again */
        TOptional<uint64> Stamp;
    };

private: // Functions
    /** Constructor */
    MAssetRegistry(FStringView InContentDirectory, const MAssetTypeRegistry& InAssetTypes, TArray<FModuleContent> InModuleContent,
        class MJobSystem* InJobs);

    /** Fills the empty Entries from the content folders; fails with every problem found */
    TResult<void> Scan();

    /** Adds the assets of Directory and what is wrong with them, and the heads of its files to OutHeads */
    TResult<void> ScanFolder(FStringView Directory, FStringView Module, TMap<FString, FAssetHead>& OutHeads);

    /** True when the file at File has the name Name, with or without its extension, in any letter case and with or without spaces.
     * It makes no text, so every asset can be asked */
    [[nodiscard]] static bool HasName(FStringView File, FStringView Name);

    /** True when Wanted names the asset at Path, by name or path */
    [[nodiscard]] static bool IsNamedBy(FStringView Path, FStringView Wanted);

    /** The project asset whose own folder, Content/<asset id>, holds Path, as the watcher gives it; invalid when none does */
    [[nodiscard]] FAssetId FindOwner(FStringView Path) const;

    /** The asset whose file is at Path, as the watcher gives it; null when it is of none */
    [[nodiscard]] const FAssetEntry* FindAssetAt(const FString& Path) const;

    /** The head of each of Files, in their order */
    [[nodiscard]] TArray<FAssetHead> ReadHeads(TArrayView<const FString> Files) const;

    /** The head of File, read only when the known one is not of the file as it is now */
    [[nodiscard]] FAssetHead ReadHead(const FString& File) const;

    /** The rows of the table File; why they cannot be read, or empty */
    [[nodiscard]] static FString ReadRows(const FString& File, TArray<FRowHead>& OutRows);

    /** Adds an asset that a scan found, or what is wrong with it */
    void AddFound(FAssetId Id, const FString& Type, const FString& File, FStringView Module, const FString& Problem);

    /** Has the next PollChanges give out the rows whose values differ between Old and New, the heads of a table */
    void AddChangedRows(const FAssetHead& Old, const FAssetHead& New);

    /** The name of Type, a type no module registered, kept by the registry */
    [[nodiscard]] FName GetUnknownType(const FString& Type);

private: // Variables
    /** The types the registry knows */
    const MAssetTypeRegistry& AssetTypes;

    /** The worker threads, or null */
    class MJobSystem* Jobs = nullptr;

    /** The project's content folder */
    FString ContentDirectory;

    /** What the paths of the watcher start with: the content folder, normalized, and a slash */
    FString WatchedRoot;

    /** The Content folders of the modules */
    TArray<FModuleContent> ModuleContent;

    /** The assets, by id */
    TMap<FAssetId, FAssetEntry> Entries;

    /** The files that the last scan left out */
    TArray<FAssetProblem> Problems;

    /** The head of each asset file that the last scan or a later poll found, by its path */
    TMap<FString, FAssetHead> Heads;

    /** How often the content folders were scanned */
    uint64 ScanCount = 0;

    /** The types no module registered that scans found */
    TArray<TUniquePtr<FString>> UnknownTypes;

    /** Watches the project's content folder once WatchFiles started it; null otherwise */
    TUniquePtr<class MFileWatcher> Watcher;

    /** The files that changed, as the last PollChanges found them */
    TArray<FFileChange> ChangedFiles;

    /** The assets that changed, as the last PollChanges gave them out */
    TArray<FAssetId> ChangedAssets;

    /** The assets that changed since then, which the next PollChanges gives out */
    TArray<FAssetId> NextChangedAssets;

    /** How often PollChanges found changed assets */
    uint64 ChangeCount = 0;

    /** The ChangeCount of each asset's last change; an asset that never changed has none */
    TMap<FAssetId, uint64> LastChanges;
};
