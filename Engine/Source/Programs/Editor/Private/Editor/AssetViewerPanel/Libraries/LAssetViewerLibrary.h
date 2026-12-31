#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/AssetViewerPanel/Types/AssetViewerPanelTypes.h"
#include "Editor/AssetViewerPanel/Types/FAssetViewerData.h"
#include "EditorFramework/AssetEditors/Types/AssetEditorsTypes.h"
#include "EditorFramework/Menus/Types/FMenuItem.h"

// The library of an open asset's tab: the asset on its own with a column of facts
class LAssetViewerLibrary final
{
public: // Functions
    LAssetViewerLibrary() = delete;

    /** Opens the asset of Entry into Data, with the editor of its type */
    static void Open(FAssetViewerData& Data, class MEditor& Editor, const FAssetEntry& Entry);

    /** Saves what waits and closes the editor */
    static void Stop(FAssetViewerData& Data, class MEditor& Editor);

    /** Reads how the shown asset is imported into Data */
    static void ReadImport(FAssetViewerData& Data, class MEditor& Editor);

    /** Writes Data.Meta's import settings into the head of the shown asset's file as an undoable change */
    [[nodiscard]] static TResult<FString> SaveImport(FAssetViewerData& Data, class MEditor& Editor);

    /** The ⋯ menu of the shown asset: Show in Content Browser, Copy Path, Show in File Manager */
    [[nodiscard]] static TArray<FMenuItem> BuildAssetMenu(const FAssetViewerData& Data, class MEditor& Editor);

    /** Runs an item of the ⋯ menu on the shown asset; the text to show, empty for none */
    [[nodiscard]] static TResult<FString> RunAssetMenuItem(const FAssetViewerData& Data, class MEditor& Editor, const FMenuItem& Item);

    /** Rereads what changed outside the tab; Data has no asset any more once it is gone */
    static void Refresh(FAssetViewerData& Data, class MEditor& Editor);

    /** The facts column: Asset, type details, then Used By; a section shows only with rows */
    [[nodiscard]] static TArray<FAssetFactSectionView> GetFacts(const FAssetViewerData& Data, class MEditor& Editor);

    /** The shown asset's name, without extension; empty before one is opened */
    [[nodiscard]] static FString GetTitle(const FAssetViewerData& Data, class MEditor& Editor);

    /** The section Name, such as Used By: each asset of Users once, as rows that open it */
    [[nodiscard]] static FAssetFactSectionView MakeUsers(FStringView Name, const FAssetUsers& Users, class MEditor& Editor);

private: // Functions
};
