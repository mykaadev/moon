# Assets and their editors

<!-- route {"id": "asset-type", "family": "content"} -->

*From a file to a window that shows it.*

How the engine finds a file, gives it a type, loads it, reloads it, and opens it in the editor.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## [RunEditorProgram](03-Modules.md#runeditorprogram)

<!-- stop {"id": "run-ed"} -->

## [MApplication::Create](02-Startup.md#mapplicationcreate)

<!-- stop {"id": "create"} -->

## [StartProject](02-Startup.md#startproject)

<!-- stop {"id": "project"} -->

## Finding the assets

<!-- stop {"id": "rescan", "file": "Engine/Source/Engine/Assets/Private/Assets/MAssetRegistry.cpp", "from": "TResult<void> MAssetRegistry::Rescan()", "to": null, "mark": ["ListFiles(ContentDirectory", "IsMetaPath", "Entries.Add"], "checked": "d9199aed47d4"} -->

Walks the content folder and reads every .meta file. Each asset has one beside it, holding its id and type. Assets are referred to by id, so files can be moved and renamed freely.

[`Engine/Source/Engine/Assets/Private/Assets/MAssetRegistry.cpp`](../../Source/Engine/Assets/Private/Assets/MAssetRegistry.cpp)

## The asset types

<!-- stop {"id": "asset-enum", "file": "Engine/Source/Engine/Assets/Public/Assets/AssetsTypes.h", "from": "enum class EAssetType", "to": 14, "mark": ["Mesh,"], "checked": "eee530868cb0"} -->

The kinds of asset the engine knows.

[`Engine/Source/Engine/Assets/Public/Assets/AssetsTypes.h`](../../Source/Engine/Assets/Public/Assets/AssetsTypes.h)

## Types and files

<!-- stop {"id": "asset-table", "file": "Engine/Source/Engine/Assets/Private/Assets/Library/FAssetTypes.cpp", "from": "static constexpr FAssetTypeInfo AssetTypes[]", "to": "static_assert(std::size", "mark": ["\"Flipbook\"", "static_assert"], "checked": "4a9c7d908d45"} -->

The name and file extensions of each type. A static_assert checks at compile time that every type has its row.

[`Engine/Source/Engine/Assets/Private/Assets/Library/FAssetTypes.cpp`](../../Source/Engine/Assets/Private/Assets/Library/FAssetTypes.cpp)

## Importing

<!-- stop {"id": "importer", "file": "Engine/Source/Engine/Authoring/Private/AssetImport/Library/FAssetImporter.cpp", "from": "TResult<int32> FAssetImporter::ImportNewFiles", "to": "return Created", "mark": ["FromFileExtension", "FAssetId::New()", "FAssetMetaFile::Save"], "checked": "9f1758f38a0d"} -->

Any file in the content folder with a known extension and no .meta file gets one, with a new id. Files dropped in while the editor runs appear at once.

[`Engine/Source/Engine/Authoring/Private/AssetImport/Library/FAssetImporter.cpp`](../../Source/Engine/Authoring/Private/AssetImport/Library/FAssetImporter.cpp)

## Loading an asset

<!-- stop {"id": "asset-load", "file": "Engine/Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp", "from": "const FFlipbook* MFlipbookLibrary::Find(", "to": null, "mark": ["Flipbooks.Find(Id)", "Assets.LoadText", "FFlipbooks::Parse"], "checked": "a7e716616277"} -->

A library keeps what it has read. The first request for an id reads the file into a struct. A file that cannot be read is remembered, so its error is logged once.

[`Engine/Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp`](../../Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp)

## Reloading an asset

<!-- stop {"id": "asset-reload", "file": "Engine/Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp", "from": "void MFlipbookLibrary::ForgetChanged()", "to": null, "mark": ["GetChangedAssets", "Flipbooks.Remove"], "checked": "0ac203cfdd24"} -->

Hot reload: changed assets are forgotten, and the next request reads them again.

[`Engine/Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp`](../../Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp)

## Opening an asset

<!-- stop {"id": "cb-open", "file": "Engine/Source/Programs/Editor/Private/ContentBrowserPanel/Library/FContentBrowserSteps.cpp", "from": "FRunResult FContentBrowserSteps::OpenAsset(", "to": null, "mark": ["asset.open"], "checked": "748229d644d1"} -->

Double-clicking in the Content Browser runs the asset.open command with the asset's id.

[`Engine/Source/Programs/Editor/Private/ContentBrowserPanel/Library/FContentBrowserSteps.cpp`](../../Source/Programs/Editor/Private/ContentBrowserPanel/Library/FContentBrowserSteps.cpp)

## Choosing the editor

<!-- stop {"id": "asset-open", "file": "Engine/Source/Programs/Editor/Private/MEditorCommands.cpp", "from": "if (Entry->Type != EAssetType::Scene && Entry->Type", "to": "return FCommandResult{};", "mark": ["asset.view", "prefab.edit", "scene.open"], "checked": "135add3477a9"} -->

Picks the editor for the asset's type. Prefabs and scenes have editors of their own, and other types open in the Asset Viewer.

[`Engine/Source/Programs/Editor/Private/MEditorCommands.cpp`](../../Source/Programs/Editor/Private/MEditorCommands.cpp)

## The Asset Viewer

<!-- stop {"id": "asset-viewer", "file": "Engine/Source/Programs/Editor/Private/AssetViewerPanel/Library/FAssetViewer.cpp", "from": "TResult<FCommandResult> FAssetViewer::Open(", "to": null, "mark": ["Viewable[]", "Data.Asset =", "MakePreview", "FocusPanel"], "checked": "1624f287ef21"} -->

Shows any asset: its name, its size and what uses it. Some types add more, such as the preview world of a mesh.

[`Engine/Source/Programs/Editor/Private/AssetViewerPanel/Library/FAssetViewer.cpp`](../../Source/Programs/Editor/Private/AssetViewerPanel/Library/FAssetViewer.cpp)

## Colors and icons

<!-- stop {"id": "asset-icon", "file": "Engine/Source/Editor/EditorFramework/Private/Thumbnails/FAssetKinds.cpp", "from": "FColor FAssetKinds::GetColor(", "to": "EUIIcon FAssetKinds::GetIcon(", "mark": ["case EAssetType::Mesh"], "checked": "81bc4c98fbab"} -->

How each type looks in every editor list: one color and one icon per type.

[`Engine/Source/Editor/EditorFramework/Private/Thumbnails/FAssetKinds.cpp`](../../Source/Editor/EditorFramework/Private/Thumbnails/FAssetKinds.cpp)

## An asset's editor

<!-- stop {"id": "asset-tab", "file": "Engine/Source/Editor/EditorFramework/Private/Panels/SEditorPanel.cpp", "from": "void SEditorPanel::Start()", "to": null, "mark": ["MakeTabs()"], "checked": "a8cfa24a4f8f"} -->

An asset editor is a panel, with a command that opens it on one asset.

[`Engine/Source/Editor/EditorFramework/Private/Panels/SEditorPanel.cpp`](../../Source/Editor/EditorFramework/Private/Panels/SEditorPanel.cpp)
