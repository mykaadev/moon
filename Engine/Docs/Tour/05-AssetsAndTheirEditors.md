# Assets and their editors

<!-- route {"id": "asset-type", "family": "content"} -->

*From a file on disk to a window that shows it.*

The engine gives each content file an id and a type, loads it, and reloads it when it changes. The editor then shows it.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## [RunEditorShell](03-Modules.md#runeditorshell)

<!-- stop {"id": "run-ed"} -->

## [MApplication::Create](02-Startup.md#mapplicationcreate)

<!-- stop {"id": "create"} -->

## [StartProject](02-Startup.md#startproject)

<!-- stop {"id": "project"} -->

## Finding the assets

<!-- stop {"id": "rescan", "file": "Engine/Source/Engine/Assets/Private/Assets/MAssetRegistry.cpp", "from": "TResult<void> MAssetRegistry::Rescan()", "to": null, "mark": ["ListFiles(ContentDirectory", "IsMetaPath", "Kinds.Find", "Entries.Add"], "checked": "1f90acd3f620"} -->

Each asset has a .meta file beside it with its id and kind. The registry reads all of them, so you can move or rename a file and nothing loses it. If no module registered the kind, the registry keeps the asset under that kind name and warns once per kind.

[`Engine/Source/Engine/Assets/Private/Assets/MAssetRegistry.cpp`](../../Source/Engine/Assets/Private/Assets/MAssetRegistry.cpp)

## The asset kinds

<!-- stop {"id": "asset-kind", "file": "Engine/Source/Engine/Assets/Public/Assets/AssetsTypes.h", "from": "struct FAssetKindDesc final", "to": "int32 Order", "mark": ["FName Name", "Extensions", "bFolderAsset"], "checked": "dc26eb56f2fb"} -->

A kind of asset is a desc: its name in .meta files, the extensions of its files, and how tools show it. The module that loads a kind registers it, so the engine has no fixed list of kinds.

[`Engine/Source/Engine/Assets/Public/Assets/AssetsTypes.h`](../../Source/Engine/Assets/Public/Assets/AssetsTypes.h)

## Kinds and files

<!-- stop {"id": "kind-register", "file": "Engine/Source/Engine/World/Private/World/FWorldAssetKinds.cpp", "from": "void FWorldAssetKinds::Register", "to": null, "mark": ["FScene::FileExtension", "bFolderAsset = true"], "checked": "e0e214a51aa8"} -->

The world registers its kinds with their extensions. A scene and a prefab are folders, with their objects beside the file. If two kinds claim one extension, the startup check fails.

[`Engine/Source/Engine/World/Private/World/FWorldAssetKinds.cpp`](../../Source/Engine/World/Private/World/FWorldAssetKinds.cpp)

## Importing

<!-- stop {"id": "importer", "file": "Engine/Source/Engine/Authoring/Private/AssetImport/Library/FAssetImporter.cpp", "from": "TResult<int32> FAssetImporter::ImportNewFiles", "to": "return Created", "mark": ["FindByExtension", "FAssetId::New()", "FAssetMetaFile::Save"], "checked": "7624b9b70d8d"} -->

When you add a file whose extension a registered kind claims, the importer writes a .meta file for it with a new id. The file is then an asset. The importer skips other extensions and logs each one time.

[`Engine/Source/Engine/Authoring/Private/AssetImport/Library/FAssetImporter.cpp`](../../Source/Engine/Authoring/Private/AssetImport/Library/FAssetImporter.cpp)

## Loading an asset

<!-- stop {"id": "asset-load", "file": "Engine/Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp", "from": "const FFlipbook* MFlipbookLibrary::Find(", "to": null, "mark": ["Flipbooks.Find(Id)", "Assets->LoadText", "FFlipbooks::Parse"], "checked": "0131381fc989"} -->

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

<!-- stop {"id": "asset-open", "file": "Engine/Source/Programs/Editor/Private/MEditorCommands.cpp", "from": "if (Entry->Kind != FWorldAssetKinds::Scene && Entry->Kind", "to": "return FCommandResult{};", "mark": ["asset.view", "prefab.edit", "scene.open"], "checked": "eb0894a1219c"} -->

The kind of the asset selects the editor. Scenes and prefabs open where you edit them, and all other kinds open in the Asset Viewer.

[`Engine/Source/Programs/Editor/Private/MEditorCommands.cpp`](../../Source/Programs/Editor/Private/MEditorCommands.cpp)

## The Asset Viewer

<!-- stop {"id": "asset-viewer", "file": "Engine/Source/Programs/Editor/Private/AssetViewerPanel/Library/FAssetViewer.cpp", "from": "TResult<FCommandResult> FAssetViewer::Open(", "to": null, "mark": ["TArray<FName> Viewable", "Data.Asset =", "MakePreview", "FocusPanel"], "checked": "d28070536122"} -->

The Asset Viewer opens every registered kind that is not a folder asset. It shows an asset with its file size and the things that use it. A mesh also gets a small world of its own, so that you can see it in 3D.

[`Engine/Source/Programs/Editor/Private/AssetViewerPanel/Library/FAssetViewer.cpp`](../../Source/Programs/Editor/Private/AssetViewerPanel/Library/FAssetViewer.cpp)

## Colors and icons

<!-- stop {"id": "asset-icon", "file": "Engine/Source/Programs/Editor/Private/Thumbnails/Library/FAssetThumbnails.cpp", "from": "FAssetThumbnailView FAssetThumbnails::Describe(", "to": "if (Entry.Kind == FAssetsAssetKinds::Texture)", "mark": ["GetHueColor", "Kind->Icon"], "checked": "204ad5dda3db"} -->

Each kind of asset has its own color and icon. The module that registers the kind picks them, and the Content Browser draws them, so you can find an asset quickly.

[`Engine/Source/Programs/Editor/Private/Thumbnails/Library/FAssetThumbnails.cpp`](../../Source/Programs/Editor/Private/Thumbnails/Library/FAssetThumbnails.cpp)

## An asset's editor

<!-- stop {"id": "asset-tab", "file": "Engine/Source/Editor/EditorFramework/Private/Panels/MEditorTool.cpp", "from": "void MEditorTool::RegisterPanel(", "to": null, "mark": ["Panels.Register"], "checked": "dd23ebff8802"} -->

The window of an asset editor is a panel of a tool. The tool adds the panel to the registry, as all other tools do.

[`Engine/Source/Editor/EditorFramework/Private/Panels/MEditorTool.cpp`](../../Source/Editor/EditorFramework/Private/Panels/MEditorTool.cpp)
