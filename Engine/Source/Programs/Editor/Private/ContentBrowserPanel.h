#pragma once

#include "AssetCommands.h"
#include "AssetId.h"
#include "AssetType.h"
#include "Audio/Audio.h"
#include "CoreMinimal.h"
#include "Platform/FileDialog.h"
#include "UI/UIStyle.h"

// The Content Browser panel (Assets.ContentBrowser), as the Assets board draws it. Along the
// top: the folder as a breadcrumb, a chip for each kind of asset, the search and Import….
// Then three columns, which bars between them resize: the folders of Content as a striped tree
// with how many assets each holds; the assets of the folder as tiles, a picture for each
// texture; and the selected asset's details: its
// kind, path and id, the .meta file that keeps the id, Rename, Duplicate, Move… and Delete,
// what points at it and what it points at. A delete that would break references asks first
// and lists them. Double-clicking a texture places it as a sprite in the middle of the view;
// double-clicking a scene opens it
//
// Owner of:   the folder, the filters, the selected asset, the textures it shows as pictures
// Writes:     Start, Stop
// Reads:      nothing
// Events:     none
// Uses:       the editor, the asset manager, the asset commands, the UI layer
// Saved:      the columns' widths, how tall the folder rows are and how big the tiles are, as user settings
class SContentBrowserPanel final
{
public: // Functions
    /** The content browser of InEditor */
    explicit SContentBrowserPanel(class MEditor& InEditor);

    /** Releases the pictures */
    ~SContentBrowserPanel();

    SContentBrowserPanel(const SContentBrowserPanel&) = delete;
    SContentBrowserPanel& operator=(const SContentBrowserPanel&) = delete;

    /** Registers the panel */
    void Start();

    /** Removes the panel and lets the pictures go */
    void Stop();

    /** Draws the content of its panel */
    void Draw();

    /** Shows the folder of the asset Id and selects it */
    void BrowseTo(FAssetId Id);

private: // Types
    /** How big the tiles are */
    enum class ETileSize : uint8
    {
        Small,
        Medium,
        Large,
    };

    /** A folder of Content, with how many assets are in it and under it */
    struct FFolder
    {
        /** Its path in Content, such as "Sprites/Ships"; empty for Content itself */
        FString Path;

        /** The assets in it and in the folders under it */
        int32 Count = 0;
    };

private:
    /** Draws the breadcrumb, the kind chips, the search, the view options and Import… */
    void DrawToolBar(const TArray<FAssetEntry>& Entries);

    /** Draws the view options: how tall the folder rows are and how big the tiles are */
    void DrawViewMenu();

    /** Draws the folders, Width pixels wide */
    void DrawFolders(const TArray<FFolder>& Folders, float Width, float Height);

    /** Draws the tiles of the assets that pass the folder and the filters */
    void DrawTiles(const TArray<FAssetEntry>& Entries, float Width, float Height);

    /** Draws one asset as a tile Width pixels wide; true when it was double-clicked */
    [[nodiscard]] bool DrawTile(const FAssetEntry& Entry, float Width);

    /** Draws the details of the selected asset, Width pixels wide */
    void DrawDetails(float Width, float Height);

    /** Draws the confirmation of a delete, with the references that will break */
    void DrawDeleteConfirm(const FAssetEntry& Entry);

    /** Draws the right-click menu of the selected asset */
    void DrawAssetMenu(const FAssetEntry& Entry);

    /** Runs the asset command Id on the selected asset with Arguments; keeps its message as the note */
    void RunOnSelected(FStringView Id, FCommandArguments Arguments);

    /** Finds what points at the selected asset and what it points at, when either may have changed */
    void RefreshReferences();

    /** The folders of Content that hold assets, with their counts, sorted by path */
    [[nodiscard]] TArray<FFolder> GatherFolders(const TArray<FAssetEntry>& Entries) const;

    /** The folder of Entry in Content: the directory of its file, or for a scene the directory of its folder */
    [[nodiscard]] FString GetFolderOf(const FAssetEntry& Entry) const;

    /** A short line about Entry for people, such as "32 × 48 px" or "14 object files" */
    [[nodiscard]] FString Describe(const FAssetEntry& Entry);

    /** The tone that colors the kind of asset Type */
    [[nodiscard]] static EUITone GetTone(EAssetType Type);

    /** Adds an entity in the middle of the view with a sprite of the texture Entry, Size centimeters: in the edit world as one transaction of commands, in the play world at once */
    void PlaceSprite(const FAssetEntry& Entry, FVector2 Size);

    /** Plays the sound Entry once, to hear it, ending the one heard before */
    void PlaySound(const FAssetEntry& Entry);

    /** The sound Entry, loaded once while the panel exists; null when it cannot load */
    [[nodiscard]] TSharedPtr<class MSound> FindSound(const FAssetEntry& Entry);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The shown folder in Content; empty for Content itself */
    FString Folder;

    /** The kind shown, or every kind when empty */
    TOptional<EAssetType> TypeFilter;

    /** Text that the names must contain */
    FString Search;

    /** The selected asset */
    FAssetId Selected;

    /** The textures shown as pictures, kept while the panel exists */
    TMap<FAssetId, TSharedPtr<class MTexture>> Pictures;

    /** The sounds heard or described, kept while the panel exists */
    TMap<FAssetId, TSharedPtr<class MSound>> Sounds;

    /** The sound playing to be heard */
    FSoundHandle Hearing;

    /** What points at the selected asset, what it points at, and the line about it */
    TArray<FAssetReference> References;
    TArray<FAssetId> Dependencies;
    FString Info;

    /** The selected asset and the edit world's change count when the references were found */
    FAssetId ReferencesOf;
    uint64 ReferencesAt = UINT64_MAX;

    /** True while the name of the selected asset is typed, and the name being typed */
    bool bRenaming = false;
    FString Draft;

    /** True while a delete waits for a yes */
    bool bConfirmingDelete = false;

    /** The new folder typed in the Move… menu */
    FString MoveTarget;

    /** The last command's message about the selected asset, and whether it worked */
    FString Note;
    bool bNoteFailed = false;

    /** The dialog that picks a file to import */
    MFileDialog ImportDialog;

    /** True when a tile was right-clicked, until its menu opens */
    bool bOpenAssetMenu = false;

    /** The widths of the folders and of the details, in pixels before scaling */
    float FoldersWidth = 170.0f;
    float DetailsWidth = 270.0f;

    /** True for taller folder rows */
    bool bComfortableRows = false;

    /** How big the tiles are */
    ETileSize TileSize = ETileSize::Medium;
};
