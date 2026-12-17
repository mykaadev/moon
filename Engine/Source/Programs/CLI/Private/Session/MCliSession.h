#pragma once

#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommands.h"
#include "Components/MComponentRegistry.h"
#include "CoreMinimal.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Prefabs/MPrefabLibrary.h"
#include "SceneEditing/MSceneDocument.h"
#include "Transactions/MTransactions.h"
#include "World/MSession.h"
#include "World/MWorld.h"

// What a CLI run works on: the project's assets and components, the open scene, and the
// registry of commands, as the editor has them, without a window
class MCliSession final
{
public: // Functions
    /** A session on the project whose content is in ContentDirectory and whose file is ProjectFile; bJson writes results as JSON */
    MCliSession(FStringView InContentDirectory, FStringView InProjectFile, bool bInJson);

    MCliSession(const MCliSession&) = delete;
    MCliSession& operator=(const MCliSession&) = delete;

    /** Registers the modules, finds the assets, starts the session and registers the commands */
    TResult<void> Start();

    /** Opens Desc's startup scene, the one -Scene names (a name, path or id) or else the project's, or a new scene when
     *  there is none */
    TResult<void> OpenScene(struct FApplicationDesc& Desc);

    /** Runs one command line; prints its result. True when it worked */
    bool Run(FStringView Line);

    /** The open scene */
    [[nodiscard]] MSceneDocument& GetScene() const { return *Scene; }

private:
    /** What the authoring commands work on, as in the editor; a command without --entity uses the last entity made or named */
    [[nodiscard]] struct FAuthoringCommandContext MakeCommandContext();

    /** Imports new files and reads the content folder again after a command changed it */
    void Rescan();

    /** Every command by category, or one command's inputs */
    [[nodiscard]] FString Help(FStringView Id) const;

    /** Prints a command's result: as text, errors on standard error, or as one JSON object per line */
    void Print(FStringView Line, bool bOk, FStringView Message, FStringView Entity) const;

private: // Variables
    /** The project's content folder */
    FString ContentDirectory;

    /** The project's file */
    FString ProjectFile;

    /** True to write JSON */
    bool bJson = false;

    /** The world the scene is edited in */
    TUniquePtr<MWorld> World = MWorld::Create();

    /** The linked modules, such as the project's own, which add their types and commands */
    TArray<TUniquePtr<MModule>> Modules;

    /** The registries the linked modules fill in their Register */
    MRegistries Registries;

    /** The world's undo history, made once the linked modules registered their component types */
    TUniquePtr<MTransactions> Transactions;

    /** The editor's commands, which the registries own */
    MCommands& Commands = Registries.GetRegistry<MCommands>();

    /** The project's assets */
    TUniquePtr<MAssetRegistry> Assets;

    /** The reader of the assets' meshes */
    TUniquePtr<MAssetLoader> Meshes;

    /** The project's assets and component types, and the prefab library that finds them */
    MSession Session;

    /** The project's prefabs, a subsystem of the session */
    MPrefabLibrary* Prefabs = nullptr;

    /** The open scene */
    TUniquePtr<MSceneDocument> Scene;

    /** The entity that commands use when --entity is left out */
    MEntity Selection;
};
