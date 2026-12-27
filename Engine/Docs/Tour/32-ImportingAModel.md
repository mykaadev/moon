# Importing a model

<!-- route {"id": "model", "family": "content"} -->

*From a dropped file to a mesh that loads fast.*

An import does not convert a model. It puts the bytes of the file behind a short head and gives them an id. The slow work happens later, in the background, and its result is found by a hash of the asset, so it can never be out of date.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## [RunEditorShell](03-Modules.md#runeditorshell)

<!-- stop {"id": "run-ed"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [UpdateFrame](07-TheEditor.md#updateframe)

<!-- stop {"id": "update"} -->

## [Drawing the panels](07-TheEditor.md#drawing-the-panels)

<!-- stop {"id": "draw-panels"} -->

## A dropped file

<!-- stop {"id": "model-plan", "file": "Engine/Source/Programs/Editor/Private/Editor/ImportDialog/Libraries/LImportDialogLibrary.cpp", "from": "    // What the command would do with them", "to": null, "mark": ["Arguments.SetArgument(\"file\"", "LAssetCommandsLibrary::PlanImport(", "Data.Files.Add(MakeFile(Editor, File));", "Import(Data, Editor)"], "checked": "59aabf4d6dea"} -->

The Content Browser takes the files that you drop on the window or pick in a dialog, and gives them to the import dialog. The dialog does not decide what happens. PlanImport is the plan of the command `asset.import`, so the dialog shows what the command will do. A new file starts with the settings of its neighbors: those of the same type in the folder, if they are all the same.

If no new file has a setting to choose, no dialog opens and the import runs at once. For a model, a worker reads the file meanwhile, so the dialog can show how large the model is.

[`Engine/Source/Programs/Editor/Private/Editor/ImportDialog/Libraries/LImportDialogLibrary.cpp`](../../Source/Programs/Editor/Private/Editor/ImportDialog/Libraries/LImportDialogLibrary.cpp)

## One new asset

<!-- stop {"id": "model-one", "file": "Engine/Source/Editor/Authoring/Private/Authoring/Commands/Libraries/LAssetFilesLibrary.cpp", "from": "TResult<FAssetId> LAssetFilesLibrary::ImportOne(", "to": null, "mark": ["Meta.Id = FAssetId::New();", "LFileSystemLibrary::ReadTextFile(File.Source)", "Meta.Source = File.Source;", "LAssetFileLibrary::Save("], "checked": "335684d7e9cc"} -->

A new asset gets a new id. One that takes the place of another keeps the old id, so each scene that uses it shows the new model. The bytes of the file go in as they are, and the file itself is only read.

Each step is noted in a list of moves. If the third file of ten fails, the moves are taken back, so an import adds all of its files or none, and is one step to undo. The command `asset.undo` takes it back: changes of files have a history of their own, apart from that of the scene.

[`Engine/Source/Editor/Authoring/Private/Authoring/Commands/Libraries/LAssetFilesLibrary.cpp`](../../Source/Editor/Authoring/Private/Authoring/Commands/Libraries/LAssetFilesLibrary.cpp)

## What the file says

<!-- stop {"id": "model-head", "file": "Engine/Source/Engine/Assets/Private/Assets/Libraries/LAssetFileLibrary.cpp", "from": "FString LAssetFileLibrary::WriteMeta(", "to": null, "mark": ["LTomlWriterLibrary::Table(\"Asset\"", "\"Id\"", "\"Source\"", "LPropertyTextLibrary::Write(*Import.Struct"], "checked": "097c9887a790"} -->

The head of an `.asset` file is text: the id, the type, where the file came from, and the import settings that are not the default. A line that marks the start of the data follows, then the bytes of the model.

The id is inside the file, so you can rename or move the file and nothing that uses it breaks. To list all assets, the engine reads only the heads.

[`Engine/Source/Engine/Assets/Private/Assets/Libraries/LAssetFileLibrary.cpp`](../../Source/Engine/Assets/Private/Assets/Libraries/LAssetFileLibrary.cpp)

## Import it again

<!-- stop {"id": "model-again", "file": "Engine/Source/Editor/Authoring/Private/Authoring/Commands/Libraries/LAssetFilesLibrary.cpp", "from": "TResult<FCommandResult> LAssetFilesLibrary::Reimport(", "to": null, "mark": ["LoadMetaOf(Entry->File).Source", "Again.SetArgument(\"asset\"", "return Import(Again, Context);"], "checked": "fc6ebfa63f6a"} -->

The head keeps the path of the original, so the asset can take the new contents after you change the model in another program. This is the same import, which takes the place of the asset itself. The id and the settings stay.

The engine does not watch the original. It changes the asset only when you ask.

[`Engine/Source/Editor/Authoring/Private/Authoring/Commands/Libraries/LAssetFilesLibrary.cpp`](../../Source/Editor/Authoring/Private/Authoring/Commands/Libraries/LAssetFilesLibrary.cpp)

## [Files that change](16-BackgroundLoading.md#files-that-change)

<!-- stop {"id": "poll"} -->

## [Reading on a worker](16-BackgroundLoading.md#reading-on-a-worker)

<!-- stop {"id": "mesh-worker"} -->

## Reading the model

<!-- stop {"id": "model-gltf", "file": "Engine/Source/Engine/Assets/Private/Assets/Meshes/Libraries/LGltfFileLibrary.cpp", "from": "TResult<FMeshData> LGltfFileLibrary::Load(", "to": null, "mark": ["Data.Open(FilePath)", "CentimetersPerMeter * Scale", "LGltfReaderLibrary::AddNode(", "LMeshesLibrary::Finish(Import.Mesh);"], "checked": "e56d32d476ef"} -->

The import stores the model and makes no mesh from it. The mesh is made here, when something needs it and there is no cooked file. The reader walks through the nodes of the scene and collects one mesh, in centimeters. The Scale of the import settings comes in here.

So a new Scale or a better reader needs no new import. The asset still has all that the original had.

[`Engine/Source/Engine/Assets/Private/Assets/Meshes/Libraries/LGltfFileLibrary.cpp`](../../Source/Engine/Assets/Private/Assets/Meshes/Libraries/LGltfFileLibrary.cpp)

## A name that cannot be old

<!-- stop {"id": "model-key", "file": "Engine/Source/Engine/Assets/Private/Assets/Libraries/LCookedFileLibrary.cpp", "from": "uint64 LCookedFileLibrary::GetKey(", "to": "    return Key;", "mark": ["LHashLibrary::Bytes(0, Source)", "GetLayoutHash()", "ImportVersion", "ReadBinaryFile(SourcePath)"], "checked": "79df14a2d70d"} -->

The cooked file is a copy of the mesh as the engine holds it in memory, which loads faster than glTF. Its name is a hash of all that it depends on: the model in the asset file and its scale, the layout of the C++ types, how hard the images are compressed, and the version of the import code.

Nothing compares dates. If any of these changes, the name changes too, and the old file is not found. One of them needs a person: whoever changes what the import makes from the same file must raise ImportVersion.

[`Engine/Source/Engine/Assets/Private/Assets/Libraries/LCookedFileLibrary.cpp`](../../Source/Engine/Assets/Private/Assets/Libraries/LCookedFileLibrary.cpp)

## Cooking

<!-- stop {"id": "model-cook", "file": "Engine/Source/Editor/Authoring/Private/Authoring/AssetImport/Libraries/LCookLibrary.cpp", "from": "TResult<LCookLibrary::FReport> LCookLibrary::CookModel(", "to": null, "mark": ["LCookedFileLibrary::ReadKey(", "IsUpToDate(", "LMeshClustersLibrary::Cut(", "CompressImages(", "WriteBinaryFile(MeshPath"], "checked": "1f96f96889f3"} -->

Cooking reads the model as a load from the source does, cuts it into clusters for the renderer and compresses its images. The editor does this in the background for each mesh that it had to load without a cooked file, and `asset.cook` does it for all of them.

If a model cannot be cooked, it still loads from its source, only slower. If you delete the cooked files, the editor makes them again when it loads the models.

[`Engine/Source/Editor/Authoring/Private/Authoring/AssetImport/Libraries/LCookLibrary.cpp`](../../Source/Editor/Authoring/Private/Authoring/AssetImport/Libraries/LCookLibrary.cpp)

## [Your own asset type](05-AssetsAndTheirEditors.md#your-own-asset-type)

<!-- stop {"id": "asset-type-own"} -->

## Reading your own files

<!-- stop {"id": "model-own-read", "file": "Engine/Source/Engine/Audio/Private/Audio/Assets/ASoundAsset.cpp", "from": "TResult<TUniquePtr<ASoundAsset>> ASoundAsset::Load(", "to": null, "mark": ["LAssetFileLibrary::ReadBytes(Path)", "== \"OggS\"", "return MakeError("], "checked": "eb16a07e8db0"} -->

You do not write an importer. After you register a type with its extensions, as on the stop before, the import, the undo and `asset.reimport` work for its files. What is left is the code that reads the bytes.

This is that code for a sound. The path comes from MAssetRegistry::FindFile, which takes the id and the type. LAssetFileLibrary::ReadBytes gives you the original file, without the head. Check what is in it, and return an error with the path if it is wrong.

Only meshes and textures have import settings, so files of your own type open no dialog. [Assets](../Technical/Assets.md#types-of-asset) shows how to register the type and how to give it an editor.

[`Engine/Source/Engine/Audio/Private/Audio/Assets/ASoundAsset.cpp`](../../Source/Engine/Audio/Private/Audio/Assets/ASoundAsset.cpp)
