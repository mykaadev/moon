#pragma once

#include "Assets/FAssetsAssetTypes.h"
#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Commands/Library/FAuthoringCommands.h"
#include "Commands/Library/FWorldCommands.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "CoreMinimal.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Prefabs/MPrefabLibrary.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scenes/Library/FScene.h"
#include "Transactions/MTransactions.h"
#include "World/FWorldAssetTypes.h"
#include "World/MSession.h"

#include <doctest/doctest.h>

// A project on disk, with the module Kit, and with the prefab Rock, a gray sprite with a small Crystal under it, and what a tool has open on it:
// the scene document, its history and every authoring command
//
//     MAuthoringTestProject Project;
//     Project.Run("prefab.place Rock");
class MAuthoringTestProject final
{
public: // Functions
    /** Constructor */
    MAuthoringTestProject()
    {
        FAssetsAssetTypes::Register(AssetTypes);
        FWorldAssetTypes::Register(AssetTypes);
        const TUniquePtr<MWorld> Source = MWorld::Create();
        const MEntity Rock = AddSprite(*Source, "Rock", Gray);
        const MEntity Crystal = AddSprite(*Source, "Crystal", Gray);
        REQUIRE(Crystal.SetParent(Rock));
        RockId = WritePrefab("Rock", *Source);
        TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Content, AssetTypes, {FModuleContent("Kit", ModuleContent)});
        REQUIRE(Created.IsOk());
        Registry = Created.StealValue();
        Session.Seed(*Registry);
        Session.Seed(Types);
        Library = &Session.AddSubsystem<MPrefabLibrary>(EFramePhase::BeforeRender);
        Session.Start();
        Document = MakeUnique<MSceneDocument>(Transactions, Types, Content, Library);
        Document->New();
        Commands.SetHistory(Transactions);
        FAuthoringCommandContext Context;
        Context.GetScene = [this]() -> MSceneDocument&
        {
            return *Document;
        };
        Context.GetDocuments = [this]()
        {
            TArray<MSceneDocument*> Open = {Document.Get()};
            if (Other != nullptr)
            {
                Open.Add(Other);
            }
            return Open;
        };
        Context.Assets = Registry.Get();
        Context.AssetHistory = &History;
        Context.Types = &Types;
        Context.Prefabs = Library;
        Context.OnFilesChanged = [this]()
        {
            Rescanned = Registry->Rescan();
        };
        FAuthoringCommands::RegisterAll(Commands, Context);
    }

    ~MAuthoringTestProject()
    {
        Document.Reset();
        (void)FFileSystem::DeleteDirectoryRecursively(Directory);
    }

    MAuthoringTestProject(const MAuthoringTestProject&) = delete;
    MAuthoringTestProject& operator=(const MAuthoringTestProject&) = delete;

    /** Adds a sprite entity named Name with the tint Tint to InWorld */
    static MEntity AddSprite(MWorld& InWorld, FStringView Name, FColor Tint)
    {
        const MEntity Entity = InWorld.CreateEntity(Name);
        Entity.SetId(FEntityId::New());
        Entity.AddComponent<FTransformComponent>();
        Entity.AddComponent<FSpriteComponent>().Tint = Tint;
        return Entity;
    }

    /** Writes the entities of Source as the prefab Name; its id */
    FAssetId WritePrefab(FStringView Name, MWorld& Source)
    {
        const FString File = GetPrefabFile(Name);
        REQUIRE(FFileSystem::WriteTextFile(File, MPrefabLibrary::MakePrefabFileText()).IsOk());
        for (const MEntity Entity : FScene::GetObjectEntities(Source))
        {
            const FString Text = FScene::WriteObject(Entity, Types, Library);
            REQUIRE(FFileSystem::WriteTextFile(FScene::GetObjectFile(File, Entity.GetId()), Text).IsOk());
        }
        return WriteMeta(File, "Prefab");
    }

    /** Writes the .meta of the asset file File with the type Type; its new id */
    static FAssetId WriteMeta(FStringView File, FStringView Type)
    {
        const TResult<FAssetMeta> Meta = FAssetMetaFile::Create(File, Type);
        REQUIRE(Meta.IsOk());
        return Meta->Id;
    }

    /** The file of the prefab Name */
    [[nodiscard]] FString GetPrefabFile(FStringView Name) const
    {
        return MSceneDocument::GetPrefabFile(Content, FString::Format("Prefabs/{}", Name));
    }

    /** The object file of the open document's object with Id */
    [[nodiscard]] FString GetObjectFile(FEntityId Id) const
    {
        return FScene::GetObjectFile(Document->GetSceneFile(), Id);
    }

    /** Runs the command line Line */
    TResult<FCommandResult> Run(FStringView Line) { return Commands.RunLine(Line, EChangeSource::Tool); }

    /** Places an instance of the prefab Name; its root */
    MEntity Place(FStringView Name)
    {
        const TResult<FCommandResult> Placed = Run(FString::Format("prefab.place {}", Name));
        REQUIRE(Placed.IsOk());
        return FWorldCommands::GetResultEntity(*World, *Placed);
    }

    /** Moves the folder of the prefab Name out of the project, or back into it, as the registry and the library then find it */
    void HidePrefab(FStringView Name, bool bHide)
    {
        const FString Folder = FPath::GetDirectory(GetPrefabFile(Name));
        const FString Hidden = FPath::Combine(Directory, FString::Format("Hidden-{}", Name));
        REQUIRE(FFileSystem::Move(bHide ? Folder : Hidden, bHide ? Hidden : Folder).IsOk());
        ReadContentAgain();
    }

    /** Scans the content folder again and forgets the prefabs, as after another program changed files */
    void ReadContentAgain()
    {
        REQUIRE(Registry->Rescan().IsOk());
        Library->Forget();
    }

    /** Opens the open document's file again */
    void Reopen() { REQUIRE(Document->Open(Document->GetSceneFile()).IsOk()); }

    /** The entity at Path of the instance Root */
    [[nodiscard]] MEntity FindMember(FEntityId Root, FStringView Path) const
    {
        return World->FindById(MPrefabLibrary::GetInstanceId(Root, Path));
    }

public: // Variables
    /** The prefab's tint */
    static constexpr FColor Gray = FColor::FromHex(0x808080);

    /** A tint that no prefab has */
    static constexpr FColor Red = FColor::FromHex(0xFF0000);

    /** The project's folder */
    FString Directory = FPath::Combine(FFileSystem::GetTempDirectory(), FString::Format("MoonAuthoringTest-{}", FGuid::NewGuid()));

    /** Its content folder */
    FString Content = FPath::Combine(Directory, "Content");

    /** The content folder of a module that the project links, Kit, empty at first */
    FString ModuleContent = FPath::Combine(Directory, "Kit/Content");

    /** The prefab Rock */
    FAssetId RockId;

    /** The registered asset types */
    MAssetTypes AssetTypes;

    /** The registered components */
    MComponentRegistry Types;

    /** The project's assets */
    TUniquePtr<MAssetRegistry> Registry;

    /** What the last scan of the content folder that a command asked for gave */
    TResult<void> Rescanned;

    /** The session that holds the library */
    MSession Session;

    /** The session's prefab library */
    MPrefabLibrary* Library = nullptr;

    /** The scene's world */
    TUniquePtr<MWorld> World = MWorld::Create();

    /** Its history */
    MTransactions Transactions = MTransactions(*World, Types);

    /** The open scene */
    TUniquePtr<MSceneDocument> Document;

    /** The changes of asset files */
    FAssetHistory History;

    /** A second open document, such as the tab of a prefab; null without one */
    MSceneDocument* Other = nullptr;

    /** Every authoring command */
    MCommands Commands;
};
