#pragma once

#include "CliProgram.h"
#include "CoreMinimal.h"
#include "Application/MApplication.h"
#include "Commands/Library/FAssetCommands.h"
#include "AssetImport/Library/FAssetImporter.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommands.h"
#include "FileSystem/Library/FPath.h"
#include "SceneEditing/MSceneDocument.h"
#include "Commands/Library/FPrefabCommands.h"
#include "Projects/Data/FProjectDescriptor.h"
#include "Transactions/MTransactions.h"
#include "Components/MComponentRegistry.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Commands/Library/FWorldCommands.h"
#include <cstdio>
#include <iostream>
#include <string>

// What a CLI run works on: the project's assets and components, the open scene, and the
// registry of commands, as the editor has them, without a window
class MCliSession final
{
public: // Functions
    /** A session on the project whose content is in ContentDirectory and whose file is ProjectFile; bJson writes results as JSON */
    MCliSession(FStringView InContentDirectory, FStringView InProjectFile, bool bInJson);

    MCliSession(const MCliSession&) = delete;
    MCliSession& operator=(const MCliSession&) = delete;

    /** Finds the assets, makes the registries, registers the components and the commands */
    TResult<void> Start(FRegisterComponentsFunction RegisterComponents);

    /** Opens the scene Reference, or the startup scene StartupScene when it is empty, or a new scene when there is neither */
    TResult<void> OpenScene(FStringView Reference, FAssetId StartupScene);

    /** Runs one command line; prints its result. True when it worked */
    bool Run(FStringView Line);

    /** The open scene */
    [[nodiscard]] MSceneDocument& GetScene() const { return *Scene; }

private:
    /** Every command by category, or one command's inputs */
    [[nodiscard]] FString Help(FStringView Id) const;


    /** Prints a command's result: as text, errors on standard error, or as one JSON object per line */
    void Print(FStringView Line, bool bOk, FStringView Message, FStringView Entity) const;

private: // Variables
    /** The project's content folder and file */
    FString ContentDirectory;
    FString ProjectFile;

    /** True to write JSON */
    bool bJson = false;

    /** The world, its history and its commands */
    TUniquePtr<MWorld> World = MWorld::Create();
    MComponentRegistry Types;
    MTransactions Transactions{*World, Types};
    MCommands Commands{Transactions};

    /** The project's assets, the reader of their meshes, its prefabs and the open scene */
    TUniquePtr<MAssetRegistry> Assets;
    TUniquePtr<MAssetLoader> Meshes;
    TUniquePtr<MPrefabLibrary> Prefabs;
    TUniquePtr<MSceneDocument> Scene;

    /** The entity that commands use when --entity is left out */
    MEntity Selection;
};
