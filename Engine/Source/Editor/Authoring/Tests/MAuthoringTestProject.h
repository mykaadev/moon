#pragma once

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Authoring/Commands/Libraries/LAuthoringCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/CoreMinimal.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MSession.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

#include <doctest/doctest.h>

// A test project on disk with module Kit and prefab Rock
class MAuthoringTestProject final
{
public: // Functions
    /** Constructor */
    MAuthoringTestProject()
    {
        FAssetsAssetTypes::Register(AssetTypes);
        FWorldAssetTypes::Register(AssetTypes);
        const TUniquePtr<MWorld> Source = MWorld::Create();
        const FEntity Rock = AddSprite(*Source, "Rock", Gray);
        const FEntity Crystal = AddSprite(*Source, "Crystal", Gray);
        REQUIRE(Crystal.SetParent(Rock));
        RockId = WritePrefab("Rock", *Source);
        TResult<TUniquePtr<MAssetRegistry>> Created = MAssetRegistry::Create(Content, AssetTypes, {FModuleContent("Kit", ModuleContent)});
        REQUIRE(Created.IsOk());
        Registry = Created.StealValue();
        Session.Seed(*Registry);
        Session.Seed(Types);
        Library = &Session.AddSubsystem<SPrefabLibrarySubsystem>(EFramePhase::BeforeRender);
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
        Context.GetShownWorld = [this]() -> MWorld&
        {
            return Shown != nullptr ? *Shown : *World;
        };
        Context.Assets = Registry.Get();
        Context.AssetHistory = &History;
        Context.Types = &Types;
        Context.Prefabs = Library;
        Context.OnFilesChanged = [this]()
        {
            Rescanned = Registry->Rescan();
        };
        LAuthoringCommandsLibrary::RegisterAll(Commands, Context);
    }

    ~MAuthoringTestProject()
    {
        Document.Reset();
        (void)LFileSystemLibrary::DeleteDirectoryRecursively(Directory);
    }

    MAuthoringTestProject(const MAuthoringTestProject&) = delete;
    MAuthoringTestProject& operator=(const MAuthoringTestProject&) = delete;

    /** Adds a sprite entity named Name with the tint Tint to InWorld */
    static FEntity AddSprite(MWorld& InWorld, FStringView Name, FColor Tint)
    {
        const FEntity Entity = InWorld.CreateEntity(Name);
        Entity.SetId(FEntityId::New());
        Entity.AddComponent<CTransformComponent>();
        Entity.AddComponent<CSpriteComponent>().Tint = Tint;
        return Entity;
    }

    /** Writes the entities of Source as the prefab Name; its id */
    FAssetId WritePrefab(FStringView Name, MWorld& Source)
    {
        TArray<FString> Objects;
        for (const FEntity Entity : LSceneLibrary::GetObjectEntities(Source))
        {
            Objects.Add(LSceneLibrary::WriteObject(Entity, Types, Library));
        }
        const TResult<FAssetId> Id = LSceneLibrary::CreateFile(GetPrefabFile(Name), FWorldAssetTypes::Prefab, Content, Objects);
        REQUIRE(Id.IsOk());
        return *Id;
    }

    /** Writes the file Path. It never has the time and size that a file there had before, also when that one is gone, as both
     * change within one tick of the clock only in a test */
    static void WriteLater(FStringView Path, FStringView Text)
    {
        static TMap<FString, uint64> Stamps;
        const TOptional<uint64> Now = LFileSystemLibrary::GetChangeStamp(Path);
        const uint64 Before = Now.IsSet() ? *Now : Stamps.FindOrAdd(FString(Path));
        do
        {
            REQUIRE(LFileSystemLibrary::WriteTextFile(Path, Text).IsOk());
        }
        while (LFileSystemLibrary::GetChangeStamp(Path).Get(0) == Before);
        Stamps.FindOrAdd(FString(Path)) = LFileSystemLibrary::GetChangeStamp(Path).Get(0);
    }

    /** Writes the asset file Path of the type Type holding Data; its new id */
    static FAssetId WriteAsset(FStringView Path, FStringView Type, FStringView Data)
    {
        REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(Path)).IsOk());
        const TResult<FAssetMeta> Meta = LAssetFileLibrary::Create(Path, Type, Data);
        REQUIRE(Meta.IsOk());
        const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(Path);
        REQUIRE(Text.IsOk());
        WriteLater(Path, *Text);
        return Meta->Id;
    }

    /** The file of the prefab Name */
    [[nodiscard]] FString GetPrefabFile(FStringView Name) const
    {
        return MSceneDocument::GetPrefabFile(Content, FString::Format("Prefabs/{}", Name));
    }

    /** The entity folder of the scene or prefab file File, in the Content folder above it */
    [[nodiscard]] static FString GetEntities(FStringView File)
    {
        FString Root = LPathLibrary::GetDirectory(File);
        while (!Root.IsEmpty() && LPathLibrary::GetFileName(Root) != "Content")
        {
            Root = LPathLibrary::GetDirectory(Root);
        }
        return LSceneLibrary::GetEntitiesDirectory(Root, LAssetFileLibrary::LoadMetaOf(File).Id);
    }

    /** The text of the object with Id in the scene or prefab file File; empty when it has none */
    [[nodiscard]] static FString ReadObject(FStringView File, FEntityId Id)
    {
        const FString Path = LSceneLibrary::GetEntityFile(GetEntities(File), Id);
        return LFileSystemLibrary::IsFile(Path) ? *LFileSystemLibrary::ReadTextFile(Path) : FString();
    }

    /** Writes Text as the object with Id of the file File, or takes it out when Text is empty, as another program would */
    static void WriteObject(FStringView File, FEntityId Id, FStringView Text)
    {
        const FString Path = LSceneLibrary::GetEntityFile(GetEntities(File), Id);
        if (Text.IsEmpty())
        {
            REQUIRE(LFileSystemLibrary::DeleteFile(Path).IsOk());
            return;
        }
        REQUIRE(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(Path)).IsOk());
        WriteLater(Path, Text);
    }

    /** The text of the open document's object with Id in its file */
    [[nodiscard]] FString ReadObject(FEntityId Id) const { return ReadObject(Document->GetSceneFile(), Id); }

    /** Writes Text as the open document's object with Id in its file; empty takes it out */
    void WriteObject(FEntityId Id, FStringView Text) const { WriteObject(Document->GetSceneFile(), Id, Text); }

    /** Runs the command line Line */
    TResult<FCommandResult> Run(FStringView Line) { return Commands.RunLine(Line, EChangeSource::Tool); }

    /** Places an instance of the prefab Name; its root */
    FEntity Place(FStringView Name)
    {
        const TResult<FCommandResult> Placed = Run(FString::Format("prefab.place {}", Name));
        REQUIRE(Placed.IsOk());
        return LWorldCommandsLibrary::GetResultEntity(*World, *Placed);
    }

    /** Moves the prefab Name's file out of or back into the project */
    void HidePrefab(FStringView Name, bool bHide)
    {
        const FString File = GetPrefabFile(Name);
        const FString Hidden = LPathLibrary::Combine(Directory, FString::Format("Hidden-{}.asset", Name));
        REQUIRE(LFileSystemLibrary::Move(bHide ? File : Hidden, bHide ? Hidden : File).IsOk());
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
    [[nodiscard]] FEntity FindMember(FEntityId Root, FStringView Path) const
    {
        return World->FindById(SPrefabLibrarySubsystem::GetInstanceId(Root, Path));
    }

public: // Variables
    /** The prefab's tint */
    static constexpr FColor Gray = FColor::FromHex(0x808080);

    /** A tint that no prefab has */
    static constexpr FColor Red = FColor::FromHex(0xFF0000);

    /** The project's folder */
    FString Directory = LPathLibrary::Combine(LFileSystemLibrary::GetTempDirectory(), FString::Format("MoonAuthoringTest-{}", FGuid::NewGuid()));

    /** Its content folder */
    FString Content = LPathLibrary::Combine(Directory, "Content");

    /** The content folder of a module that the project links, Kit, empty at first */
    FString ModuleContent = LPathLibrary::Combine(Directory, "Kit/Content");

    /** The prefab Rock */
    FAssetId RockId;

    /** The registered asset types */
    MAssetTypeRegistry AssetTypes;

    /** The registered components */
    MComponentRegistry Types;

    /** The project's assets */
    TUniquePtr<MAssetRegistry> Registry;

    /** What the last scan of the content folder that a command asked for gave */
    TResult<void> Rescanned;

    /** The session that holds the library */
    MSession Session;

    /** The session's prefab library */
    SPrefabLibrarySubsystem* Library = nullptr;

    /** The scene's world */
    TUniquePtr<MWorld> World = MWorld::Create();

    /** The world that shows in place of the scene's, as a game's would; null while none does */
    MWorld* Shown = nullptr;

    /** Its history */
    MTransactions Transactions = MTransactions(*World, Types);

    /** The open scene */
    TUniquePtr<MSceneDocument> Document;

    /** The changes of asset files */
    FAssetHistory History;

    /** A second open document, such as the tab of a prefab; null without one */
    MSceneDocument* Other = nullptr;

    /** Every authoring command */
    MCommandRegistry Commands;
};
