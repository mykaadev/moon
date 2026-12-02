#include "Scenes/MSceneDocument.h"

#include "Assets/Library/FAssetImporter.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Reflection/Library/FPropertyText.h"
#include "Components/MComponentRegistry.h"
#include "Components/Data/Components.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Scenes/Library/FScene.h"

// The name in an object file's [Object] table
struct FSceneDocumentObjectName final
{
    /** The entity's name */
    MPROPERTY()
    FString Name{};
};

MSceneDocument::MSceneDocument(MTransactions& InTransactions, const MComponentRegistry& InTypes, FStringView InContentDirectory, MPrefabLibrary* InPrefabs)
    : Transactions(InTransactions), Types(InTypes), ContentDirectory(InContentDirectory), Prefabs(InPrefabs)
{
}

void MSceneDocument::New()
{
    Clear();
    EnsureSettings();
    ++OpenCount;
}

void MSceneDocument::Clear()
{
    Transactions.GetWorld().Clear();
    Transactions.Clear();
    SceneFile.Clear();
    Saved = TMap<FString, FString>();
}

TResult<int32> MSceneDocument::Open(FStringView Reference)
{
    const FString File = GetSceneFile(ContentDirectory, Reference);
    const TResult<TArray<FString>> Texts = FScene::ReadObjectFiles(File);
    if (Texts.IsError())
    {
        return Texts.GetError();
    }

    // The world empties first; a scene that fails to load leaves it empty and untitled. The scene's own settings come with its objects
    Clear();
    const TResult<TArray<MEntity>> Entities = FScene::ReadObjects(Transactions.GetWorld(), Types, *Texts, Prefabs);
    if (Entities.IsError())
    {
        New();
        return MakeError("The scene '{}' cannot open: {}", Reference, Entities.GetError().Message);
    }
    SceneFile = File;
    Saved = WriteObjects();
    EnsureSettings();
    CountedAt = UINT64_MAX;
    ++OpenCount;
    return Entities->Num();
}

TResult<int32> MSceneDocument::Save()
{
    if (IsUntitled())
    {
        return MakeError("The scene has no file yet: save it with a name, as scene.saveAs --name=Arena does.");
    }
    return WriteChanges();
}

TResult<int32> MSceneDocument::SaveAs(FStringView Name)
{
    if (const TResult<void> Valid = ValidateName(Name); Valid.IsError())
    {
        return Valid.GetError();
    }
    const FString Reference = FString::Format("Scenes/{}", Name);
    const FString File = GetSceneFile(ContentDirectory, Reference);
    if (FFileSystem::Exists(FPath::GetDirectory(File)))
    {
        return MakeError("'{}' exists already; choose another name.", Reference);
    }
    if (const TResult<void> Made = FFileSystem::CreateDirectories(FScene::GetObjectsDirectory(File)); Made.IsError())
    {
        return Made.GetError();
    }
    if (const TResult<void> Written = FFileSystem::WriteTextFile(File, FScene::MakeSceneFileText()); Written.IsError())
    {
        return Written.GetError();
    }
    if (const TResult<int32> Imported = FAssetImporter::ImportNewFiles(ContentDirectory); Imported.IsError())
    {
        return Imported.GetError();
    }
    SceneFile = File;
    Saved = TMap<FString, FString>();
    return WriteChanges();
}

FString MSceneDocument::GetName() const
{
    return IsUntitled() ? FString("Untitled") : FPath::GetBaseFileName(SceneFile);
}

FString MSceneDocument::GetReference() const
{
    if (IsUntitled())
    {
        return FString();
    }
    const FString Folder = FPath::Normalize(FPath::GetDirectory(SceneFile));
    const FString Content = FPath::Normalize(ContentDirectory);
    return Folder.StartsWith(Content) && Folder.Len() > Content.Len() + 1 ? Folder.Mid(Content.Len() + 1) : Folder;
}

int32 MSceneDocument::GetUnsavedCount()
{
    // Counted again only after the world changed
    if (CountedAt == Transactions.GetChangeCount())
    {
        return UnsavedCount;
    }
    const TMap<FString, FString> Now = WriteObjects();
    int32 Count = 0;
    UnsavedIds.SetNum(0);
    for (const auto& [Id, Text] : Now)
    {
        const FString* const Before = Saved.Find(Id);
        if (Before == nullptr || *Before != Text)
        {
            UnsavedIds.Add(Id);
            ++Count;
        }
    }
    for (const auto& [Id, Text] : Saved)
    {
        Count += Now.Find(Id) == nullptr ? 1 : 0;
    }
    CountedAt = Transactions.GetChangeCount();
    UnsavedCount = Count;
    return Count;
}

bool MSceneDocument::IsUnsaved(MEntity Entity)
{
    (void)GetUnsavedCount();
    // An entity inside an instance is saved in its root's object
    const MEntity Object = MPrefabLibrary::IsSavedAsObject(Entity) ? Entity : MPrefabLibrary::FindInstanceRoot(Entity);
    return Object.IsValid() && Object.GetId().IsValid() && UnsavedIds.Contains(Object.GetId().ToString());
}

TArray<FString> MSceneDocument::GetUnsavedNames() const
{
    TArray<FString> Names;
    const TMap<FString, FString> Now = WriteObjects();
    for (const MEntity Entity : FScene::GetObjectEntities(Transactions.GetWorld()))
    {
        const FString* const Before = Saved.Find(Entity.GetId().ToString());
        const FString* const Text = Now.Find(Entity.GetId().ToString());
        if (Before == nullptr || (Text != nullptr && *Before != *Text))
        {
            Names.Add(FString(Entity.GetName()));
        }
    }

    // A deleted object's name is in its saved text
    for (const auto& [Id, Text] : Saved)
    {
        if (Now.Find(Id) == nullptr)
        {
            FSceneDocumentObjectName Header;
            (void)FPropertyText::Read(FReflection::GetStruct<FSceneDocumentObjectName>(), &Header, Text, "Object");
            Names.Add(FString::Format("{} (deleted)", Header.Name));
        }
    }
    Names.Sort();
    return Names;
}

MWorld& MSceneDocument::GetWorld() const
{
    return Transactions.GetWorld();
}

MEntity MSceneDocument::GetSettings() const
{
    return FScene::FindSettings(Transactions.GetWorld());
}

void MSceneDocument::EnsureSettings()
{
    if (GetSettings().IsValid())
    {
        return;
    }
    const MEntity Settings = Transactions.GetWorld().CreateEntity("World Settings");
    Settings.SetId(FEntityId::New());
    Settings.Add<FSceneSettingsComponent>();
    Saved.Add(Settings.GetId().ToString(), FScene::WriteObject(Settings, Types, Prefabs));
    CountedAt = UINT64_MAX;
}

TArray<FString> MSceneDocument::ListScenes() const
{
    TArray<FString> Scenes;
    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(ContentDirectory, true);
    if (Files.IsError())
    {
        return Scenes;
    }
    const FString Content = FPath::Normalize(ContentDirectory);
    for (const FString& File : *Files)
    {
        if (!FPath::GetExtension(File).Equals(FScene::FileExtension, ECaseSensitivity::Insensitive))
        {
            continue;
        }
        const FString Folder = FPath::Normalize(FPath::GetDirectory(File));
        if (FPath::GetFileName(Folder) == FPath::GetBaseFileName(File) && Folder.StartsWith(Content) && Folder.Len() > Content.Len() + 1)
        {
            Scenes.Add(Folder.Mid(Content.Len() + 1));
        }
    }
    Scenes.Sort();
    return Scenes;
}

FString MSceneDocument::GetSceneFile(FStringView ContentDirectory, FStringView Reference)
{
    return FPath::Combine(FPath::Combine(ContentDirectory, Reference), FString::Format("{}.{}", FPath::GetFileName(Reference), FScene::FileExtension));
}

TResult<void> MSceneDocument::ValidateName(FStringView Name)
{
    bool bValid = !Name.IsEmpty() && Name.Len() <= 64 && FChar::IsAlpha(Name[0]);
    for (const char Character : Name)
    {
        bValid = bValid && (FChar::IsAlphaNumeric(Character) || Character == '_' || Character == '-');
    }
    if (!bValid)
    {
        return MakeError("'{}' cannot name a scene: use letters, digits, _ and -, starting with a letter.", Name);
    }
    return {};
}

TMap<FString, FString> MSceneDocument::WriteObjects() const
{
    TMap<FString, FString> Texts;
    for (const MEntity Entity : FScene::GetObjectEntities(Transactions.GetWorld()))
    {
        Texts.Add(Entity.GetId().ToString(), FScene::WriteObject(Entity, Types, Prefabs));
    }
    return Texts;
}

TResult<int32> MSceneDocument::WriteChanges()
{
    // Each file is replaced at once, so a failure leaves whole files; what was written counts as saved
    const TMap<FString, FString> Now = WriteObjects();
    int32 Changed = 0;
    for (const auto& [Id, Text] : Now)
    {
        const FString* const Before = Saved.Find(Id);
        if (Before != nullptr && *Before == Text)
        {
            continue;
        }
        const FString File = FPath::Combine(FScene::GetObjectsDirectory(SceneFile), FString::Format("{}.{}", Id, FScene::ObjectExtension));
        if (const TResult<void> Written = FFileSystem::WriteTextFile(File, Text); Written.IsError())
        {
            return Written.GetError();
        }
        Saved.Add(Id, Text);
        ++Changed;
    }
    TArray<FString> Deleted;
    for (const auto& [Id, Text] : Saved)
    {
        if (Now.Find(Id) == nullptr)
        {
            Deleted.Add(Id);
        }
    }
    for (const FString& Id : Deleted)
    {
        const FString File = FPath::Combine(FScene::GetObjectsDirectory(SceneFile), FString::Format("{}.{}", Id, FScene::ObjectExtension));
        if (const TResult<void> Removed = FFileSystem::DeleteFile(File); Removed.IsError())
        {
            return Removed.GetError();
        }
        Saved.Remove(Id);
        ++Changed;
    }
    CountedAt = UINT64_MAX;
    return Changed;
}

void FSceneCommands::Register(MCommands& Commands, MSceneDocument& Scene, const TFunction<bool()>& CanEdit, const TFunction<void()>& OnSceneAdded)
{
    // Leaving a scene with unsaved changes takes --discard
    const auto CheckDiscard = [&Scene](const MCommandArguments& Arguments) -> TResult<void>
    {
        const FString* const Discard = Arguments.Find("discard");
        if (Scene.GetUnsavedCount() > 0 && (Discard == nullptr || *Discard != "true"))
        {
            return MakeError("{} has {} unsaved {}: save with file.saveAll, or add --discard.", Scene.GetName(), Scene.GetUnsavedCount(), Scene.GetUnsavedCount() == 1 ? "object" : "objects");
        }
        return {};
    };
    const FCommandInput Discard{.Name = "discard", .Type = "bool", .Description = "Leave the scene even with unsaved changes"};

    Commands.Register({
        .Id = "scene.new",
        .Title = "New Scene",
        .Category = "Scene",
        .Description = "Starts an empty scene without a file. The undo history starts again.",
        .Inputs = {Discard},
        .CanRun = CanEdit,
        .Run = [&Scene, CheckDiscard](const MCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            if (const TResult<void> Checked = CheckDiscard(Arguments); Checked.IsError())
            {
                return Checked.GetError();
            }
            Scene.New();
            return FCommandResult{.Message = "Started a new scene."};
        },
    });
    Commands.Register({
        .Id = "scene.open",
        .Title = "Open Scene",
        .Category = "Scene",
        .Description = "Loads a scene into the edit world, in place of the open one. The undo history starts again.",
        .Shortcut = "Ctrl O",
        .Inputs = {{.Name = "scene", .Type = "FString", .bRequired = true, .Description = "The scene's folder in Content, such as Scenes/Arena"}, Discard},
        .CanRun = CanEdit,
        .Run = [&Scene, CheckDiscard](const MCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            if (const TResult<void> Checked = CheckDiscard(Arguments); Checked.IsError())
            {
                return Checked.GetError();
            }
            const TResult<int32> Opened = Scene.Open(*Arguments.Find("scene"));
            if (Opened.IsError())
            {
                return Opened.GetError();
            }
            return FCommandResult{.Message = FString::Format("Opened {} ({} entities).", Scene.GetName(), *Opened)};
        },
    });
    Commands.Register({
        .Id = "scene.saveAs",
        .Title = "Save Scene as",
        .Category = "Scene",
        .Description = "Gives the scene a file, Scenes/Name/Name.scene, and writes every object.",
        .Inputs = {{.Name = "name", .Type = "FString", .bRequired = true, .Description = "Letters, digits, _ and -, starting with a letter"}},
        .CanRun = CanEdit,
        .Run = [&Scene, OnSceneAdded](const MCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            const TResult<int32> Written = Scene.SaveAs(*Arguments.Find("name"));
            if (Written.IsError())
            {
                return Written.GetError();
            }
            if (OnSceneAdded)
            {
                OnSceneAdded();
            }
            return FCommandResult{.Message = FString::Format("Saved {} as {} ({} objects).", Scene.GetName(), Scene.GetReference(), *Written)};
        },
    });
    Commands.Register({
        .Id = "file.saveAll",
        .Title = "Save All",
        .Category = "File",
        .Description = "Writes the scene's objects that changed, and removes the files of the deleted ones.",
        .Shortcut = "Ctrl S",
        .Run = [&Scene](const MCommandArguments&) -> TResult<FCommandResult>
        {
            const TResult<int32> Written = Scene.Save();
            if (Written.IsError())
            {
                return Written.GetError();
            }
            return FCommandResult{.Message = *Written == 0 ? FString::Format("{} has nothing to save.", Scene.GetName()) : FString::Format("Saved {} ({} {}).", Scene.GetName(), *Written, *Written == 1 ? "file" : "files")};
        },
    });
}

void FSceneCommands::Unregister(MCommands& Commands)
{
    for (const FStringView Id : {"scene.new", "scene.open", "scene.saveAs", "file.saveAll"})
    {
        Commands.Unregister(Id);
    }
}
