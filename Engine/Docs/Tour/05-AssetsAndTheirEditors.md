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

<!-- stop {"id": "rescan", "file": "Engine/Source/Engine/Assets/Private/Assets/MAssetRegistry.cpp", "from": "TResult<void> MAssetRegistry::ScanFolder(", "to": null, "mark": ["ListFiles(Directory", "IsMetaPath", "AssetTypes.FindDesc", "Entries.Add"], "checked": "c1d42944fda1"} -->

Each asset has a .meta file beside it with its id and type. The registry reads all of them, so you can move or rename a file and nothing loses it. Rescan calls this for the Content folder of the project, then for the one of each module that has assets. If no module registered the type, the registry keeps the asset under that type name and warns once per type.

[`Engine/Source/Engine/Assets/Private/Assets/MAssetRegistry.cpp`](../../Source/Engine/Assets/Private/Assets/MAssetRegistry.cpp)

## The asset types

<!-- stop {"id": "asset-type", "file": "Engine/Source/Engine/Assets/Public/Assets/AssetsTypes.h", "from": "struct FAssetTypeDesc final", "to": "int32 Order", "mark": ["FName Name", "Extensions", "bFolderAsset"], "checked": "a5b8841f006e"} -->

A type of asset is a desc: its name in .meta files, the extensions of its files, and how tools show it. The module that loads a type registers it, so the engine has no fixed list of types.

[`Engine/Source/Engine/Assets/Public/Assets/AssetsTypes.h`](../../Source/Engine/Assets/Public/Assets/AssetsTypes.h)

## AssetTypes and files

<!-- stop {"id": "type-register", "file": "Engine/Source/Engine/World/Private/World/FWorldAssetTypes.cpp", "from": "void FWorldAssetTypes::Register", "to": null, "mark": ["FScene::FileExtension", "bFolderAsset = true"], "checked": "b9c1c939a19f"} -->

The world registers its types with their extensions. A scene and a prefab are folders, with their objects beside the file. If two types claim one extension, the startup check fails.

[`Engine/Source/Engine/World/Private/World/FWorldAssetTypes.cpp`](../../Source/Engine/World/Private/World/FWorldAssetTypes.cpp)

## Importing

<!-- stop {"id": "importer", "file": "Engine/Source/Engine/Authoring/Private/AssetImport/Library/FAssetImporter.cpp", "from": "TResult<int32> FAssetImporter::ImportNewFiles", "to": "return Created", "mark": ["FindByExtension", "GetMetaPath", "FAssetMetaFile::Create"], "checked": "7901c2d06670"} -->

When you add a file whose extension a registered type claims, the importer writes a .meta file for it with a new id. The file is then an asset. The importer skips other extensions and logs each one time.

First it takes back a move of asset files that a crash cut off. Without this, a file that lost its `.meta` would get a new id, and the scenes that use it would lose it.

[`Engine/Source/Engine/Authoring/Private/AssetImport/Library/FAssetImporter.cpp`](../../Source/Engine/Authoring/Private/AssetImport/Library/FAssetImporter.cpp)

## Loading an asset

<!-- stop {"id": "asset-load", "file": "Engine/Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp", "from": "const FFlipbook* MFlipbookLibrary::FindFlipbook(", "to": null, "mark": ["Flipbooks.Find(Id)", "Assets->LoadText", "FFlipbooks::Parse"], "checked": "755eea237539"} -->

The library reads a file the first time that something asks for it, and then keeps it. If the file is bad, the library logs the error one time.

[`Engine/Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp`](../../Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp)

## Reloading an asset

<!-- stop {"id": "asset-reload", "file": "Engine/Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp", "from": "void MFlipbookLibrary::OnFrame(", "to": null, "mark": ["GetChangedAssets", "Flipbooks.Remove"], "checked": "c36832a834c3"} -->

When a file changes, the library forgets the old copy before the next frame draws. The next request reads the new file, so you see the change while the game runs.

[`Engine/Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp`](../../Source/Engine/World/Private/Flipbooks/MFlipbookLibrary.cpp)

## Opening an asset

<!-- stop {"id": "cb-open", "file": "Engine/Source/Programs/Editor/Private/ContentBrowserPanel/Library/FContentBrowserSteps.cpp", "from": "TResult<FString> FContentBrowserSteps::OpenAsset(", "to": null, "mark": ["asset.open"], "checked": "4ea6dceb54f3"} -->

The Content Browser does not open an asset itself. It runs the command asset.open, the same one that a script can run.

[`Engine/Source/Programs/Editor/Private/ContentBrowserPanel/Library/FContentBrowserSteps.cpp`](../../Source/Programs/Editor/Private/ContentBrowserPanel/Library/FContentBrowserSteps.cpp)

## Choosing the editor

<!-- stop {"id": "asset-open", "file": "Engine/Source/Programs/Editor/Private/MEditorCommands.cpp", "from": "if (Entry->Type != FWorldAssetTypes::Scene && Entry->Type", "to": "return FCommandResult();", "mark": ["asset.view", "prefab.edit", "scene.open"], "checked": "ef883dfee6fa"} -->

The type of the asset selects the editor. Scenes and prefabs open where you edit them, and all other types open in the Asset Viewer.

[`Engine/Source/Programs/Editor/Private/MEditorCommands.cpp`](../../Source/Programs/Editor/Private/MEditorCommands.cpp)

## The Asset Viewer

<!-- stop {"id": "asset-viewer", "file": "Engine/Source/Programs/Editor/Private/AssetViewerPanel/Library/FAssetViewer.cpp", "from": "TResult<FCommandResult> FAssetViewer::Open(", "to": null, "mark": ["TArray<FName> Viewable", "Data.Asset =", "MakePreview", "FocusPanel"], "checked": "ef67f74bb4c1"} -->

The Asset Viewer opens every registered type that is not a folder asset. It shows an asset with its file size and the things that use it. A mesh also gets a small world of its own, so that you can see it in 3D. A material sits on a ball in such a world, beside its values, which you can change. An input file shows its actions and their keys.

[`Engine/Source/Programs/Editor/Private/AssetViewerPanel/Library/FAssetViewer.cpp`](../../Source/Programs/Editor/Private/AssetViewerPanel/Library/FAssetViewer.cpp)

## Colors and icons

<!-- stop {"id": "asset-icon", "file": "Engine/Source/Programs/Editor/Private/Thumbnails/Library/FAssetThumbnails.cpp", "from": "FAssetThumbnailView FAssetThumbnails::Describe(", "to": "if (Entry.Type == FAssetsAssetTypes::Texture)", "mark": ["GetHueColor", "Type->Icon"], "checked": "dab5d1ce7107"} -->

Each type of asset has its own color and icon. The module that registers the type picks them, and the Content Browser draws them, so you can find an asset quickly.

[`Engine/Source/Programs/Editor/Private/Thumbnails/Library/FAssetThumbnails.cpp`](../../Source/Programs/Editor/Private/Thumbnails/Library/FAssetThumbnails.cpp)

## An asset's editor

<!-- stop {"id": "asset-tab", "file": "Engine/Source/Editor/EditorFramework/Private/Panels/MEditorTool.cpp", "from": "void MEditorTool::RegisterPanel(", "to": null, "mark": ["Panels.Register"], "checked": "dd23ebff8802"} -->

The window of an asset editor is a panel of a tool. The tool adds the panel to the registry, as all other tools do.

[`Engine/Source/Editor/EditorFramework/Private/Panels/MEditorTool.cpp`](../../Source/Editor/EditorFramework/Private/Panels/MEditorTool.cpp)
