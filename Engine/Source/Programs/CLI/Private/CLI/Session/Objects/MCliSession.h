#pragma once

#include "Assets/Objects/MAssetLoader.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/CoreMinimal.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Json/Types/JsonTypes.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Registries/MComponentRegistry.h"

// What a CLI run works on: the project's assets, the open scene and the commands
class MCliSession final
{
public: // Functions
    /** A session on the project in ContentDirectory with file ProjectFile */
    MCliSession(FStringView InContentDirectory, FStringView InProjectFile, bool bInJson);

    MCliSession(const MCliSession&) = delete;
    MCliSession& operator=(const MCliSession&) = delete;

    /** Registers the modules, finds the assets, starts the session and registers the commands */
    TResult<void> Start();

    /** Opens Desc's startup scene: the one -Scene names, else the project's, else a new scene */
    TResult<void> OpenScene(struct FApplicationDesc& Desc);

    /** Runs one command line; prints its result. True when it worked */
    bool Run(FStringView Line);

    /** The open scene */
    [[nodiscard]] MSceneDocument& GetScene() const { return *Scene; }

private:
    /** What the authoring commands work on; a command without --entity uses the last entity */
    [[nodiscard]] struct FAuthoringCommandContext MakeCommandContext();

    /** Imports new files and reads the content folder again after a command changed it */
    void Rescan();

    /** Every command by category, or one command's inputs */
    [[nodiscard]] FString Help(FStringView Id) const;

    /** Prints a command's result: as text, errors on standard error, or as one JSON object per line, with the fields of List */
    void Print(FStringView Line, bool bOk, FStringView Message, FStringView Entity, TArray<FJsonField> List = {}) const;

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
    MCommandRegistry& Commands = Registries.GetRegistry<MCommandRegistry>();

    /** The threads that read the project's files */
    MJobSystem Jobs = MJobSystem(MJobSystem::GetDefaultWorkerCount());

    /** The project's assets */
    TUniquePtr<MAssetRegistry> Assets;

    /** The reader of the assets' meshes */
    TUniquePtr<MAssetLoader> Meshes;

    /** The project's assets and component types, and the prefab library that finds them */
    MSession Session;

    /** The project's prefabs, a subsystem of the session */
    SPrefabLibrarySubsystem* Prefabs = nullptr;

    /** The open scene */
    TUniquePtr<MSceneDocument> Scene;

    /** The entity that commands use when --entity is left out */
    FEntity Selection;
};
