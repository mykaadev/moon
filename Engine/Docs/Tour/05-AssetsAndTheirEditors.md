# Assets and their editors

<!-- route {"id": "asset-type", "family": "content"} -->

*From a file on disk to a window that shows it.*

The engine gives each content file an id and a type, loads it, and reloads it when it changes. The editor then shows it.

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

Each asset has a .meta file beside it with its id and type. The registry reads all of them, so you can move or rename a file and nothing loses it.

[`Engine/Source/Engine/Assets/Private/Assets/MAssetRegistry.cpp`](../../Source/Engine/Assets/Private/Assets/MAssetRegistry.cpp)

## The asset types

<!-- stop {"id": "asset-enum", "file": "Engine/Source/Engine/Assets/Public/Assets/AssetsTypes.h", "from": "enum class EAssetType", "to": 14, "mark": ["Mesh,"], "checked": "eee530868cb0"} -->

These are all the kinds of asset that the engine knows.

[`Engine/Source/Engine/Assets/Public/Assets/AssetsTypes.h`](../../Source/Engine/Assets/Public/Assets/AssetsTypes.h)

## Types and files

<!-- stop {"id": "asset-table", "file": "Engine/Source/Engine/Assets/Private/Assets/Library/FAssetTypes.cpp", "from": "static constexpr FAssetTypeInfo AssetTypes[]", "to": "static_assert(std::size", "mark": ["\"Flipbook\"", "static_assert"], "checked": "4a9c7d908d45"} -->

This table gives each type its name and its file extensions. If a type has no row here, the code does not compile.

[`Engine/Source/Engine/Assets/Private/Assets/Library/FAssetTypes.cpp`](../../Source/Engine/Assets/Private/Assets/Library/FAssetTypes.cpp)

## Importing

<!-- stop {"id": "importer", "file": "Engine/Source/Engine/Authoring/Private/AssetImport/Library/FAssetImporter.cpp", "from": "TResult<int32> FAssetImporter::ImportNewFiles", "to": "return Created", "mark": ["FromFileExtension", "FAssetId::New()", "FAssetMetaFile::Save"], "checked": "9f1758f38a0d"} -->

When you add a file with a known extension, the importer writes a .meta file for it with a new id. The file is then an asset.

[`Engine/Source/Engine/Authoring/Private/AssetImport/Library/FAssetImporter.cpp`](../../Source/Engine/Authoring/Private/AssetImport/Library/FAssetImporter.cpp)

## Loading an asset

<!-- stop {"id": "asset-load", "file": "Engine/Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp", "from": "const FFlipbook* MFlipbookLibrary::Find(", "to": null, "mark": ["Flipbooks.Find(Id)", "Assets->LoadText", "FFlipbooks::Parse"], "checked": "1900236d7c30"} -->

The library reads a file the first time that something asks for it, and then keeps it. If the file is bad, the library logs the error one time.

[`Engine/Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp`](../../Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp)

## Reloading an asset

<!-- stop {"id": "asset-reload", "file": "Engine/Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp", "from": "void MFlipbookLibrary::OnFrame(", "to": null, "mark": ["GetChangedAssets", "Flipbooks.Remove"], "checked": "c36832a834c3"} -->

When a file changes, the library forgets the old copy before the next frame draws. The next request reads the new file, so you see the change while the game runs.

[`Engine/Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp`](../../Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp)

## Opening an asset

<!-- stop {"id": "cb-open", "file": "Engine/Source/Programs/Editor/Private/ContentBrowserPanel/Library/FContentBrowserSteps.cpp", "from": "FRunResult FContentBrowserSteps::OpenAsset(", "to": null, "mark": ["asset.open"], "checked": "748229d644d1"} -->

The Content Browser does not open an asset itself. It runs the command asset.open, the same one that a script can run.

[`Engine/Source/Programs/Editor/Private/ContentBrowserPanel/Library/FContentBrowserSteps.cpp`](../../Source/Programs/Editor/Private/ContentBrowserPanel/Library/FContentBrowserSteps.cpp)

## Choosing the editor

<!-- stop {"id": "asset-open", "file": "Engine/Source/Programs/Editor/Private/MEditorCommands.cpp", "from": "if (Entry->Type != EAssetType::Scene && Entry->Type", "to": "return FCommandResult{};", "mark": ["asset.view", "prefab.edit", "scene.open"], "checked": "135add3477a9"} -->

The type of the asset selects the editor. Scenes and prefabs open where you edit them, and all other types open in the Asset Viewer.

[`Engine/Source/Programs/Editor/Private/MEditorCommands.cpp`](../../Source/Programs/Editor/Private/MEditorCommands.cpp)

## The Asset Viewer

<!-- stop {"id": "asset-viewer", "file": "Engine/Source/Programs/Editor/Private/AssetViewerPanel/Library/FAssetViewer.cpp", "from": "TResult<FCommandResult> FAssetViewer::Open(", "to": null, "mark": ["Viewable[]", "Data.Asset =", "MakePreview", "FocusPanel"], "checked": "79435b88cd8d"} -->

The Asset Viewer shows an asset with its file size and the things that use it. A mesh also gets a small world of its own, so that you can see it in 3D.

[`Engine/Source/Programs/Editor/Private/AssetViewerPanel/Library/FAssetViewer.cpp`](../../Source/Programs/Editor/Private/AssetViewerPanel/Library/FAssetViewer.cpp)

## Colors and icons

<!-- stop {"id": "asset-icon", "file": "Engine/Source/Editor/EditorFramework/Private/Thumbnails/Library/FAssetKinds.cpp", "from": "FColor FAssetKinds::GetColor(", "to": "EUIIcon FAssetKinds::GetIcon(", "mark": ["case EAssetType::Mesh"], "checked": "0f2412554f26"} -->

Each type of asset has its own color in the Content Browser, so you can find it quickly.

[`Engine/Source/Editor/EditorFramework/Private/Thumbnails/Library/FAssetKinds.cpp`](../../Source/Editor/EditorFramework/Private/Thumbnails/Library/FAssetKinds.cpp)

## An asset's editor

<!-- stop {"id": "asset-tab", "file": "Engine/Source/Editor/EditorFramework/Private/Panels/MEditorTool.cpp", "from": "void MEditorTool::RegisterPanel(", "to": null, "mark": ["Panels.Register"], "checked": "dd23ebff8802"} -->

The window of an asset editor is a panel of a tool. The tool adds the panel to the registry, as all other tools do.

[`Engine/Source/Editor/EditorFramework/Private/Panels/MEditorTool.cpp`](../../Source/Editor/EditorFramework/Private/Panels/MEditorTool.cpp)
