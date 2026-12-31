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

<!-- stop {"id": "rescan", "file": "Engine/Source/Engine/Assets/Private/Assets/Registries/MAssetRegistry.cpp", "from": "TResult<void> MAssetRegistry::ScanFolder(", "to": null, "mark": ["ListFiles(Directory", "IsAssetPath", "AddFound"], "checked": "33d38659a958"} -->

Each asset is one .asset file: a head with its id and type, then its data. Worker threads read many heads at the same time, and a head whose file did not change is not read again. The id is in the file, so you can move or rename a file and nothing loses it. Two files with the same id are an error. A data table is one file with many assets: each of its rows has a head too, and the registry lists them all.

This function runs for the Content folder of the project, then for the one of each module that has assets. If no module registered the type, the registry keeps the asset under that type name and warns once per type.

[`Engine/Source/Engine/Assets/Private/Assets/Registries/MAssetRegistry.cpp`](../../Source/Engine/Assets/Private/Assets/Registries/MAssetRegistry.cpp)

## The asset types

<!-- stop {"id": "asset-type", "file": "Engine/Source/Engine/Assets/Public/Assets/Types/AssetsTypes.h", "from": "struct FAssetTypeDesc final", "to": "int32 Order", "mark": ["FName Name", "Extensions"], "checked": "decf6aeee62d"} -->

A type of asset is a desc: its name in asset heads, the extensions of the files it imports, how tools show it, and the text of a new one. The module that loads a type registers it, so the engine has no fixed list of types. A type with `bInTables` can also be a row of a data table.

[`Engine/Source/Engine/Assets/Public/Assets/Types/AssetsTypes.h`](../../Source/Engine/Assets/Public/Assets/Types/AssetsTypes.h)

## AssetTypes and files

<!-- stop {"id": "type-register", "file": "Engine/Source/Engine/World/Private/World/Types/FWorldAssetTypes.cpp", "from": "void FWorldAssetTypes::Register", "to": null, "mark": ["SceneDesc.NewText", "PrefabDesc"], "checked": "73e43fd0fb91"} -->

The world registers its types, and the text that a new scene starts with. A scene and a prefab keep their entities in a folder named by their id. If two types claim one extension, the startup check fails.

[`Engine/Source/Engine/World/Private/World/Types/FWorldAssetTypes.cpp`](../../Source/Engine/World/Private/World/Types/FWorldAssetTypes.cpp)

## Importing

<!-- stop {"id": "importer", "file": "Engine/Source/Editor/Authoring/Private/Authoring/AssetImport/Libraries/LAssetImporterLibrary.cpp", "from": "int32 Created = 0;", "to": "return Created", "mark": ["FindByExtension", "LAssetFileLibrary::Create"], "checked": "40733a45a64a"} -->

When you add a file whose extension a registered type claims, the importer turns it into a .asset file with a new id. The importer skips other extensions and logs each one time. A `.gltf` that keeps its data in other files cannot be one asset file, so it stays where it is, with the files it names, and the log says so. A file that another program still writes waits for the next time.

Before all this, it takes back a change of asset files that a crash cut off. Without this, an asset cut off halfway through a move would be lost, and the scenes that use it would lose it.

[`Engine/Source/Editor/Authoring/Private/Authoring/AssetImport/Libraries/LAssetImporterLibrary.cpp`](../../Source/Editor/Authoring/Private/Authoring/AssetImport/Libraries/LAssetImporterLibrary.cpp)

## Loading an asset

<!-- stop {"id": "asset-load", "file": "Engine/Source/Engine/World/Private/World/Flipbooks/Subsystems/SFlipbookLibrarySubsystem.cpp", "from": "const FFlipbook* SFlipbookLibrarySubsystem::FindFlipbook(", "to": null, "mark": ["Flipbooks.Find(*Assets, Id)", "Assets->LoadText", "LFlipbooksLibrary::Parse"], "checked": "2d2c34bd9276"} -->

The library reads a file the first time that something asks for it, and then keeps it. If the file is bad, the library logs the error one time.

[`Engine/Source/Engine/World/Private/World/Flipbooks/Subsystems/SFlipbookLibrarySubsystem.cpp`](../../Source/Engine/World/Private/World/Flipbooks/Subsystems/SFlipbookLibrarySubsystem.cpp)

## Reloading an asset

<!-- stop {"id": "asset-reload", "file": "Engine/Source/Engine/Assets/Public/Assets/Types/TAssetStore.h", "from": "const ValueType* Find(", "to": null, "mark": ["GetChangedAssets", "Values.Remove"], "checked": "5717bc04188f"} -->

The library keeps its flipbooks in a store, as sounds, data files and animation graphs are kept. When a file changes, the store forgets the old copy at the next request. The library then reads the new file, so you see the change while the game runs.

[`Engine/Source/Engine/Assets/Public/Assets/Types/TAssetStore.h`](../../Source/Engine/Assets/Public/Assets/Types/TAssetStore.h)

## Opening an asset

<!-- stop {"id": "cb-open", "file": "Engine/Source/Programs/Editor/Private/Editor/ContentBrowserPanel/Libraries/LContentBrowserStepsLibrary.cpp", "from": "TResult<FString> LContentBrowserStepsLibrary::OpenAsset(", "to": null, "mark": ["asset.open"], "checked": "1f2d2edcf0d5"} -->

The Content Browser does not open an asset itself. It runs the command asset.open, the same one that a script can run.

[`Engine/Source/Programs/Editor/Private/Editor/ContentBrowserPanel/Libraries/LContentBrowserStepsLibrary.cpp`](../../Source/Programs/Editor/Private/Editor/ContentBrowserPanel/Libraries/LContentBrowserStepsLibrary.cpp)

## Choosing the editor

<!-- stop {"id": "asset-open", "file": "Engine/Source/Programs/Editor/Private/Editor/AssetTabs/Tools/MAssetTabsTool.cpp", "from": "if (Entry->Type != FWorldAssetTypes::Scene && Entry->Type", "to": "GetTool<MSceneDialogsTool>().Open(Id)", "mark": ["asset.view", "prefab.edit", "scene.open"], "checked": "23718153463c"} -->

The type of the asset selects the editor. Scenes and prefabs open where you edit them, and each asset of another type opens in a tab of its own.

[`Engine/Source/Programs/Editor/Private/Editor/AssetTabs/Tools/MAssetTabsTool.cpp`](../../Source/Programs/Editor/Private/Editor/AssetTabs/Tools/MAssetTabsTool.cpp)

## An open asset's tab

<!-- stop {"id": "asset-viewer", "file": "Engine/Source/Programs/Editor/Private/Editor/AssetViewerPanel/Libraries/LAssetViewerLibrary.cpp", "from": "void LAssetViewerLibrary::Open(", "to": null, "mark": ["Data.Asset =", "GetRegistry<MAssetEditorRegistry>", "Own->Create", "MDataAssetEditor"], "checked": "c25181e11233"} -->

The tab shows an asset with its file size and the things that use it. If a module registered an editor for the type, the tab shows that editor, and the tab itself knows nothing about the type. A texture opens in one that cuts it into sprites, and a flipbook in one with a timeline. A type whose files hold one struct needs none: its values show beside a table of all files like it, or beside the rows of its data table. A mesh gets a small world of its own, so that you can see it in 3D. A material sits on a ball, another shape or a mesh in such a world, beside its values, which you can change. **Graph** shows it as nodes instead.

[`Engine/Source/Programs/Editor/Private/Editor/AssetViewerPanel/Libraries/LAssetViewerLibrary.cpp`](../../Source/Programs/Editor/Private/Editor/AssetViewerPanel/Libraries/LAssetViewerLibrary.cpp)

## What uses an asset

<!-- stop {"id": "asset-links", "file": "Engine/Source/Editor/Authoring/Private/Authoring/Commands/Libraries/LAssetCommandsLibrary.cpp", "from": "FAssetLinks LAssetCommandsLibrary::FindLinks(", "to": null, "mark": ["LAssetFilesLibrary::FindIds(", "Links.Links.Add(", "LAssetFilesLibrary::VisitSources("], "checked": "51db0cbe3560"} -->

The Reference Viewer shows who uses what. The files keep no list for this, because a list could be wrong. The function reads the text of every asset, of the open scenes and of the project file, and collects the ids in it. A file that cannot be read is in the answer too, because it can hold a link. The warning before a delete reads the same files.

[`Engine/Source/Editor/Authoring/Private/Authoring/Commands/Libraries/LAssetCommandsLibrary.cpp`](../../Source/Editor/Authoring/Private/Authoring/Commands/Libraries/LAssetCommandsLibrary.cpp)

## Colors and icons

<!-- stop {"id": "asset-icon", "file": "Engine/Source/Programs/Editor/Private/Editor/Thumbnails/Tools/MAssetThumbnailsTool.cpp", "from": "FAssetThumbnailView MAssetThumbnailsTool::Describe(", "to": "Desc->Describe(Editor, Entry, View);", "mark": ["GetHueColor", "Type->Icon", "Desc->Describe("], "checked": "4dd5f198ca5c"} -->

Each type of asset has its own color and icon. The module that registers the type picks them, and the Content Browser draws them, so you can find an asset quickly. The editor of the type may then put a picture in place of the icon.

[`Engine/Source/Programs/Editor/Private/Editor/Thumbnails/Tools/MAssetThumbnailsTool.cpp`](../../Source/Programs/Editor/Private/Editor/Thumbnails/Tools/MAssetThumbnailsTool.cpp)

## The panel of a tab

<!-- stop {"id": "asset-tab", "file": "Engine/Source/Editor/EditorFramework/Private/EditorFramework/Panels/Tools/MEditorTool.cpp", "from": "void MEditorTool::RegisterPanel(", "to": null, "mark": ["Panels.Register"], "checked": "1aaf5fa57315"} -->

The tab of an asset is a panel of a tool. The tool adds the panel to the registry, as all other tools do, and removes it when the tab closes.

[`Engine/Source/Editor/EditorFramework/Private/EditorFramework/Panels/Tools/MEditorTool.cpp`](../../Source/Editor/EditorFramework/Private/EditorFramework/Panels/Tools/MEditorTool.cpp)

## Your own asset type

<!-- stop {"id": "asset-type-own", "file": "Engine/Source/Engine/Audio/Private/Audio/Types/FAudioAssetTypes.cpp", "from": "void FAudioAssetTypes::Register", "to": null, "mark": ["SoundDesc.Name", "SoundDesc.Extensions", "AssetTypes.Register"], "checked": "8c024aafb833"} -->

This is all that the asset registry and the editor need to know about sounds. The two extensions are enough for the import: a `.wav` or `.ogg` file in the Content folder becomes a sound.

To add a type, call a function like this one from the Register of your module. Give the type a name, an icon and a color. Give it NewText if people must be able to make a new one in the Content Browser. If its file is text that names other assets, set `bTextReferences`. Two types cannot have the same name or the same extension. [Assets](../Technical/Assets.md#make-your-own-data-type) has a simpler way for values that a table can hold, with no new type.

[`Engine/Source/Engine/Audio/Private/Audio/Types/FAudioAssetTypes.cpp`](../../Source/Engine/Audio/Private/Audio/Types/FAudioAssetTypes.cpp)

## Your own asset editor

<!-- stop {"id": "asset-editor-own", "file": "Engine/Source/Programs/Editor/Private/Editor/Common/Libraries/LBuiltInAssetsLibrary.cpp", "from": "static FAssetEditorDesc MakeSound(", "to": null, "mark": ["MakeDesc<MSoundAssetEditor>", "Desc.Describe", "Desc.GetSummary"], "checked": "74dcf1b65326"} -->

An asset editor is a class that derives from `MAssetEditor`. It reads the asset, draws its view and its fields, says if there is a change, and saves. The tab does the rest. If the asset is one text file, derive from `MFileAssetEditor`, which reads and saves the file for you.

To add one, register a desc like this one in `MAssetEditorRegistry`, from an editor module: the type of the asset, and a function that makes your class. This one also says how a sound looks in lists: its waveform, and its length as text. A type without an editor still opens in a tab, which shows its size and what uses it.

[`Engine/Source/Programs/Editor/Private/Editor/Common/Libraries/LBuiltInAssetsLibrary.cpp`](../../Source/Programs/Editor/Private/Editor/Common/Libraries/LBuiltInAssetsLibrary.cpp)
