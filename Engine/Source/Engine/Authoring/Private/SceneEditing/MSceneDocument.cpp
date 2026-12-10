#include "SceneEditing/MSceneDocument.h"

#include "AssetImport/Library/FAssetImporter.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Reflection/Library/FPropertyText.h"
#include "Scenes/Library/FScene.h"

// The name in an object file's [Object] table
struct FSceneDocumentObjectName final
{
    /** The entity's name */
    MPROPERTY()
    FString Name{};
};

MSceneDocument::MSceneDocument(MTransactions& InTransactions, const MComponentRegistry& InTypes,
    FStringView InContentDirectory, MPrefabLibrary* InPrefabs)
    : Transactions(InTransactions),
      Types(InTypes),
      ContentDirectory(InContentDirectory),
      Prefabs(InPrefabs)
{
}

void MSceneDocument::New()
{
    Clear();
    Kind = EDocumentKind::Scene;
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

bool MSceneDocument::IsChangedOnDisk(FStringView Path) const
{
    // Only the document's own object files, named by their objects' ids
    if (SceneFile.IsEmpty() || !FScene::IsObjectFile(Path)
        || FPath::Normalize(FPath::GetDirectory(Path)) != FPath::Normalize(FScene::GetObjectsDirectory(SceneFile)))
    {
        return false;
    }
    const FString Id = FPath::GetBaseFileName(Path);
    const FString* const Known = Saved.Find(Id);
    const TResult<FString> Text = FFileSystem::ReadTextFile(Path);
    if (Text.IsError())
    {
        return Known != nullptr;
    }
    return Known == nullptr || *Known != Text.GetValue();
}

TResult<int32> MSceneDocument::Open(FStringView Reference)
{
    // A folder with a .prefab file holds a prefab; else it is a scene
    const FString PrefabFile = GetPrefabFile(ContentDirectory, Reference);
    const EDocumentKind NewKind = FFileSystem::IsFile(PrefabFile) ? EDocumentKind::Prefab : EDocumentKind::Scene;
    const FString File = NewKind == EDocumentKind::Prefab ? PrefabFile : GetSceneFile(ContentDirectory, Reference);
    const TResult<TArray<FString>> Texts = FScene::ReadObjectFiles(File);
    ENGINE_RETURN_IF_ERROR(Texts);

    // The world empties first; a scene that fails to load leaves it empty and untitled. The scene's own settings come
    // with its objects
    Clear();
    const TResult<TArray<MEntity>> Entities = FScene::ReadObjects(Transactions.GetWorld(), Types, *Texts, Prefabs);
    if (Entities.IsError())
    {
        New();
        return MakeError("'{}' cannot open: {}", Reference, Entities.GetError().Message);
    }
    Kind = NewKind;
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
    const TResult<int32> Written = WriteChanges();

    // A saved prefab is read again the next time it is placed or followed
    if (Written.IsOk() && *Written > 0 && IsPrefab() && Prefabs != nullptr)
    {
        Prefabs->Forget();
    }
    return Written;
}

TResult<int32> MSceneDocument::SaveAs(FStringView Name)
{
    ENGINE_RETURN_IF_ERROR(ValidateName(Name));
    const FString Reference = FString::Format("Scenes/{}", Name);
    const FString File = GetSceneFile(ContentDirectory, Reference);
    if (FFileSystem::Exists(FPath::GetDirectory(File)))
    {
        return MakeError("'{}' exists already; choose another name.", Reference);
    }
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(FScene::GetObjectsDirectory(File)));
    ENGINE_RETURN_IF_ERROR(FFileSystem::WriteTextFile(File, FScene::MakeSceneFileText()));
    ENGINE_RETURN_IF_ERROR(FAssetImporter::ImportNewFiles(ContentDirectory));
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
    UnsavedIds.Clear();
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
    if (IsPrefab())
    {
        return;
    }

    // Settings the scene was saved without take their defaults
    MEntity Settings = GetSettings();
    if (Settings.IsValid())
    {
        if (Types.AddSceneSettings(Settings))
        {
            Saved.Add(Settings.GetId().ToString(), FScene::WriteObject(Settings, Types, Prefabs));
            CountedAt = UINT64_MAX;
        }
        return;
    }
    Settings = Transactions.GetWorld().CreateEntity("World Settings");
    Settings.SetId(FEntityId::New());
    (void)Types.AddSceneSettings(Settings);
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
        if (FPath::GetFileName(Folder) == FPath::GetBaseFileName(File) && Folder.StartsWith(Content)
            && Folder.Len() > Content.Len() + 1)
        {
            Scenes.Add(Folder.Mid(Content.Len() + 1));
        }
    }
    Scenes.Sort();
    return Scenes;
}

FString MSceneDocument::GetPrefabFile(FStringView ContentDirectory, FStringView Reference)
{
    return FindFile(ContentDirectory, Reference, "prefab");
}

FString MSceneDocument::GetSceneFile(FStringView ContentDirectory, FStringView Reference)
{
    return FindFile(ContentDirectory, Reference, FScene::FileExtension);
}

FString MSceneDocument::FindFile(FStringView ContentDirectory, FStringView Reference, FStringView Extension)
{
    const FString Folder = FPath::Combine(ContentDirectory, Reference);
    const FString Named = FPath::Combine(Folder, FString::Format("{}.{}", FPath::GetFileName(Reference), Extension));
    if (FFileSystem::IsFile(Named) || !FFileSystem::IsDirectory(Folder))
    {
        return Named;
    }
    FString Found;
    int32 Count = 0;
    if (const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Folder); Files.IsOk())
    {
        for (const FString& File : Files.GetValue())
        {
            if (FPath::GetExtension(File) == Extension)
            {
                Found = File;
                ++Count;
            }
        }
    }
    return Count == 1 ? Found : Named;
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
        const FString File = GetObjectFile(Id);
        ENGINE_RETURN_IF_ERROR(FFileSystem::WriteTextFile(File, Text));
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
        const FString File = GetObjectFile(Id);
        ENGINE_RETURN_IF_ERROR(FFileSystem::DeleteFile(File));
        Saved.Remove(Id);
        ++Changed;
    }
    CountedAt = UINT64_MAX;
    return Changed;
}

FString MSceneDocument::GetObjectFile(FStringView Id) const
{
    const FString FileName = FString::Format("{}.{}", Id, FScene::ObjectExtension);
    return FPath::Combine(FScene::GetObjectsDirectory(SceneFile), FileName);
}
