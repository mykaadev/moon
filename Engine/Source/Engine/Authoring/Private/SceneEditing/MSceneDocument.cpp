#include "SceneEditing/MSceneDocument.h"

#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FWorldCommands.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Reflection/Library/FPropertyText.h"
#include "SceneEditing/Data/FSceneDocumentObjectName.h"
#include "Scenes/Library/FScene.h"
#include "World/FWorldAssetTypes.h"

/** The most objects that a refused save names */
static constexpr int32 MaxListedConflicts = 6;

MSceneDocument::MSceneDocument(MTransactions& InTransactions, const MComponentRegistry& InTypes,
    FStringView InContentDirectory, MPrefabLibrary* InPrefabs, MJobSystem* InJobs)
    : Transactions(InTransactions),
      Types(InTypes),
      ContentDirectory(InContentDirectory),
      Prefabs(InPrefabs),
      Jobs(InJobs)
{
}

void MSceneDocument::New()
{
    Clear();
    Type = EDocumentType::Scene;
    EnsureSettings();
    ++OpenCount;
}

void MSceneDocument::Clear()
{
    Transactions.GetWorld().Clear();
    Transactions.Clear();
    SceneFile.Clear();
    AssetId = FAssetId();
    EntitiesDirectory = FString();
    Saved = TMap<FEntityId, FString>();
    OnDisk = TMap<FString, FString>();
    Stamps = TMap<FString, uint64>();
}

bool MSceneDocument::IsChangedOnDisk(FStringView Path) const
{
    // Only the document's own object files, named by their objects' ids
    if (SceneFile.IsEmpty() || !FScene::IsEntityFile(Path) || !FPath::IsSame(FPath::GetDirectory(Path), EntitiesDirectory))
    {
        return false;
    }
    const FString Id = FPath::GetBaseFileName(Path);
    const FString* const Known = OnDisk.Find(Id);
    if (!FFileSystem::IsFile(Path))
    {
        return Known != nullptr;
    }
    return Known == nullptr || (!IsAsKnown(Id, FFileSystem::GetChangeStamp(Path)) && *Known != MakeDiskText(FFileSystem::ReadTextFile(Path)));
}

bool MSceneDocument::HasReturnedPrefab() const
{
    if (Prefabs == nullptr)
    {
        return false;
    }
    bool bReturned = false;
    GetWorld().Each<FUnreadObjectComponent, FPrefabLinkComponent>(
        [this, &bReturned](MEntity, const FUnreadObjectComponent& Unread, const FPrefabLinkComponent& Link)
    {
        bReturned = bReturned || (Unread.bPrefabMissing && !Prefabs->GetProblem(Link.Prefab).IsSet());
    });
    return bReturned;
}

TResult<int32> MSceneDocument::Open(FStringView InFile)
{
    // The file is copied first: it may be this document's own file, which Clear resets
    const FString File(InFile);
    const TResult<FAssetMeta> Meta = FAssetFile::LoadMeta(File);
    ENGINE_RETURN_IF_ERROR(Meta);
    const EDocumentType NewType = FName::FromRuntime(Meta->Type) == FWorldAssetTypes::Prefab ? EDocumentType::Prefab : EDocumentType::Scene;

    // Each file is read once, so what the document knows of the disk is what it opens
    const TResult<TArray<FString>> Files = FScene::FindEntityFiles(FScene::GetEntitiesDirectory(FindContentRoot(File, Meta->Id), Meta->Id));
    ENGINE_RETURN_IF_ERROR(Files);
    TArray<FString> Texts;
    TMap<FString, FString> Disk;
    const TArray<TOptional<uint64>> Found = FFileSystem::GetChangeStamps(*Files, Jobs);
    TArray<TResult<FString>> Read = FFileSystem::ReadTextFiles(*Files, Jobs);
    for (int32 Index = 0; Index < Read.Num(); ++Index)
    {
        ENGINE_RETURN_IF_ERROR(Read[Index]);
        Disk.Add(FPath::GetBaseFileName((*Files)[Index]), MakeDiskText(Read[Index]));
        Texts.Add(Read[Index].StealValue());
    }

    // The world empties first; a scene that fails to load stays empty and untitled
    Clear();
    const TResult<TArray<MEntity>> Entities = FScene::ReadObjects(Transactions.GetWorld(), Types, Texts, Prefabs);
    if (Entities.IsError())
    {
        New();
        return MakeError("'{}' cannot open: {}", FPath::GetBaseFileName(File), Entities.GetError().Message);
    }
    Type = NewType;
    SceneFile = File;
    ReadAssetId();
    Saved = WriteObjects();
    OnDisk = MoveTemp(Disk);
    for (int32 Index = 0; Index < Files->Num(); ++Index)
    {
        Stamps.Add(FPath::GetBaseFileName((*Files)[Index]), Found[Index].Get(0));
    }
    EnsureSettings();
    CountedAt = UINT64_MAX;
    ++OpenCount;
    return Entities->Num();
}

TResult<int32> MSceneDocument::Save(bool bForce)
{
    if (!bForce)
    {
        ENGINE_RETURN_IF_ERROR(CheckConflicts());
    }
    else if (!IsUntitled() && !FFileSystem::IsFile(SceneFile))
    {
        ENGINE_RETURN_IF_ERROR(WriteDocumentFile());
    }
    const TResult<int32> Written = SaveChecked();
    ENGINE_RETURN_IF_ERROR(Written);

    // What other programs changed in the files that were not written is not in the world yet
    if (bForce && ReadDisk() != OnDisk)
    {
        ENGINE_RETURN_IF_ERROR(Open(SceneFile));
    }
    return Written;
}

TResult<int32> MSceneDocument::SaveChecked()
{
    if (IsUntitled())
    {
        return MakeError("The scene has no file yet: save it with a name, as scene.saveAs --name=Arena does.");
    }
    const TResult<int32> Written = WriteChanges();
    ENGINE_RETURN_IF_ERROR(Written);

    // A saved prefab or placed scene is read again the next time it is placed or followed
    if (*Written > 0 && Prefabs != nullptr && (IsPrefab() || Prefabs->HasRead(AssetId)))
    {
        Prefabs->Forget();
    }
    return Written;
}

TArray<FString> MSceneDocument::GetConflicts()
{
    TArray<FString> Names;
    if (IsUntitled() || GetUnsavedCount() == 0)
    {
        return Names;
    }
    if (!FFileSystem::IsFile(SceneFile))
    {
        Names.Add(FString::Format("{} (deleted)", FPath::GetFileName(SceneFile)));
        return Names;
    }
    const TMap<FString, FString> Disk = ReadDisk();
    for (const auto& [Id, Text] : Disk)
    {
        const FString* const Known = OnDisk.Find(Id);
        if (Known != nullptr && *Known == Text)
        {
            continue;
        }

        // The other program may have made the same change
        const MEntity Mine = FindObject(Id);
        if (Mine.IsValid() && FScene::WriteObject(Mine, Types, Prefabs) == Text)
        {
            continue;
        }
        Names.Add(Known != nullptr ? ReadObjectName(*Known, Id)
                                   : FString::Format("{} (new)", ReadObjectName(Text, Id)));
    }

    // A file that is gone is no conflict when the object was deleted here too
    for (const auto& [Id, Text] : OnDisk)
    {
        if (Disk.Find(Id) == nullptr && FindObject(Id).IsValid())
        {
            Names.Add(FString::Format("{} (deleted)", ReadObjectName(Text, Id)));
        }
    }
    Names.Sort();
    return Names;
}

TResult<void> MSceneDocument::CheckConflicts()
{
    TArray<FString> Names = GetConflicts();
    if (Names.IsEmpty())
    {
        return {};
    }
    const int32 More = Names.Num() - MaxListedConflicts;
    Names.SetNum(FMath::Min(Names.Num(), MaxListedConflicts));
    return MakeError("{} is not saved: another program changed its files since they were read here: {}{}. Add --force "
                     "to write the objects changed here over them, or open it again with --discard to lose the changes "
                     "made here.",
        GetName(), FString::Join(Names, ", "), More > 0 ? FString::Format(" and {} more", More) : FString());
}

TResult<int32> MSceneDocument::SaveAs(FStringView Name)
{
    ENGINE_RETURN_IF_ERROR(ValidateName(Name));
    const FString Reference = FString::Format("Scenes/{}", Name);
    const FString File = GetSceneFile(ContentDirectory, Reference);
    if (FFileSystem::Exists(File))
    {
        return MakeError("'{}' exists already; choose another name.", Reference);
    }
    ENGINE_RETURN_IF_ERROR(FScene::CreateFile(File, FWorldAssetTypes::Scene, ContentDirectory, TArrayView<const FString>()));
    SceneFile = File;
    ReadAssetId();
    Saved = TMap<FEntityId, FString>();
    OnDisk = TMap<FString, FString>();
    Stamps = TMap<FString, uint64>();
    CountedAt = UINT64_MAX;
    return WriteChanges();
}

TResult<void> MSceneDocument::WriteDocumentFile()
{
    // The file is made again with the id it had, so what used it still finds it
    const FName FileType = IsPrefab() ? FWorldAssetTypes::Prefab : FWorldAssetTypes::Scene;
    FAssetMeta Meta;
    Meta.Id = AssetId.IsValid() ? AssetId : FAssetId::New();
    Meta.Type = FString(FileType.GetText());
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(FPath::GetDirectory(SceneFile)));
    ENGINE_RETURN_IF_ERROR(FAssetFile::Save(SceneFile, Meta, IsPrefab() ? MPrefabLibrary::MakePrefabFileText() : FScene::MakeSceneFileText()));
    ReadAssetId();
    Saved = TMap<FEntityId, FString>();
    CountedAt = UINT64_MAX;
    return {};
}

FString MSceneDocument::GetName() const
{
    return IsUntitled() ? FString("Untitled") : FPath::GetBaseFileName(SceneFile);
}

TResult<void> MSceneDocument::CheckCanHold(FAssetId Placed, TArrayView<const MSceneDocument* const> Open) const
{
    // Nothing can hold a document without a file
    if (!AssetId.IsValid() || Prefabs == nullptr)
    {
        return {};
    }
    const FStringView Noun = IsPrefab() ? "prefab" : "scene";
    if (Placed == AssetId)
    {
        return MakeError("'{}' cannot be placed in itself: a {} cannot contain itself.", GetName(), Noun);
    }

    // Placed and what it holds, once each. An instance links to its own prefab only, so each prefab found is asked too
    TArray<FAssetId> Held = {Placed};
    const auto AddHeld = [&Held](MWorld& World)
    {
        World.Each<FPrefabLinkComponent>([&Held](MEntity, const FPrefabLinkComponent& Link)
        {
            Held.AddUnique(Link.Prefab);
        });
    };
    for (int32 Index = 0; Index < Held.Num(); ++Index)
    {
        if (MWorld* const World = Prefabs->GetWorld(Held[Index]))
        {
            AddHeld(*World);
        }

        // An open document may hold more than its file does yet
        for (const MSceneDocument* const Document : Open)
        {
            if (Document->GetAssetId() == Held[Index])
            {
                AddHeld(Document->GetWorld());
            }
        }
    }
    if (Held.Contains(AssetId))
    {
        const TResult<FString> File = Prefabs->GetFile(Placed);
        ENGINE_RETURN_IF_ERROR(File);
        return MakeError("'{}' holds '{}': a {} cannot contain itself.", FPath::GetBaseFileName(*File), GetName(), Noun);
    }
    return {};
}

FString MSceneDocument::GetReference() const
{
    if (IsUntitled())
    {
        return FString();
    }
    const FString Scene = FPath::Normalize(FPath::Combine(FPath::GetDirectory(SceneFile), GetName()));
    const FString Content = FString::Format("{}/", FPath::Normalize(ContentDirectory));
    return Scene.StartsWith(Content) ? Scene.Mid(Content.Len()) : Scene;
}

int32 MSceneDocument::GetUnsavedCount()
{
    if (IsCounted())
    {
        return UnsavedIds.Num();
    }

    // An object is saved when it is as its file, or when neither is there
    for (const FEntityId Id : FindTouched())
    {
        const MEntity Object = FindObject(Id);
        const FString* const Before = Saved.Find(Id);
        const bool bSaved = Object.IsValid() ? Before != nullptr && *Before == FScene::WriteObject(Object, Types, Prefabs) : Before == nullptr;
        if (bSaved)
        {
            UnsavedIds.Remove(Id);
        }
        else
        {
            UnsavedIds.Add(Id);
        }
    }
    SetCounted();
    return UnsavedIds.Num();
}

TSet<FEntityId> MSceneDocument::FindTouched() const
{
    // What the history changed, unless a prefab changed too: any instance may differ in another way then
    TSet<FEntityId> Ids;
    const TOptional<TSet<FEntityId>> Changed = GetPrefabCount() == CountedPrefabs ? Transactions.FindChangedSince(CountedAt) : TOptional<TSet<FEntityId>>();
    if (Changed.IsSet())
    {
        for (const FEntityId Id : *Changed)
        {
            // The entity may be gone, or be in an instance now and not before
            Ids.Add(Id);
            if (const MEntity Object = GetObject(GetWorld().FindById(Id)); Object.IsValid())
            {
                Ids.Add(Object.GetId());
            }
        }
        return Ids;
    }

    // Everything there is and everything there was
    for (const MEntity Entity : FScene::GetObjectEntities(GetWorld()))
    {
        Ids.Add(Entity.GetId());
    }
    for (const auto& [Id, Text] : Saved)
    {
        Ids.Add(Id);
    }
    for (const FEntityId Id : UnsavedIds)
    {
        Ids.Add(Id);
    }
    return Ids;
}

bool MSceneDocument::IsCounted() const
{
    return CountedAt == Transactions.GetChangeCount() && CountedPrefabs == GetPrefabCount();
}

void MSceneDocument::SetCounted()
{
    CountedAt = Transactions.GetChangeCount();
    CountedPrefabs = GetPrefabCount();
}

uint64 MSceneDocument::GetPrefabCount() const
{
    return Prefabs != nullptr ? Prefabs->GetForgetCount() : 0;
}

bool MSceneDocument::IsUnsaved(MEntity Entity)
{
    (void)GetUnsavedCount();
    if (UnsavedIds.IsEmpty())
    {
        return false;
    }

    const MEntity Object = GetObject(Entity);
    return Object.IsValid() && UnsavedIds.Contains(Object.GetId());
}

MEntity MSceneDocument::GetObject(MEntity Entity)
{
    // An entity inside an instance is saved in its root's object
    const MEntity Object = MPrefabLibrary::IsSavedAsObject(Entity) ? Entity : MPrefabLibrary::FindInstanceRoot(Entity);
    return Object.IsValid() && Object.GetId().IsValid() ? Object : MEntity();
}

TArray<FString> MSceneDocument::GetUnsavedNames() const
{
    TArray<FString> Names;
    for (const MEntity Entity : FScene::GetObjectEntities(GetWorld()))
    {
        const FString* const Before = Saved.Find(Entity.GetId());
        if (Before == nullptr || *Before != FScene::WriteObject(Entity, Types, Prefabs))
        {
            Names.Add(FString(Entity.GetName()));
        }
    }

    // A deleted object's name is in its saved text
    for (const FEntityId Id : FindDeleted())
    {
        Names.Add(FString::Format("{} (deleted)", ReadObjectName(Saved.FindChecked(Id), Id.ToString())));
    }
    Names.Sort();
    return Names;
}

FSceneBackup MSceneDocument::WriteBackup()
{
    (void)GetUnsavedCount();
    FSceneBackup Backup;
    Backup.Asset = AssetId;
    Backup.Name = GetName();
    for (const MEntity Entity : FScene::GetObjectEntities(GetWorld()))
    {
        if (UnsavedIds.Contains(Entity.GetId()))
        {
            FSceneBackupObject Object;
            Object.Id = Entity.GetId().ToString();
            Object.Text = FScene::WriteObject(Entity, Types, Prefabs);
            Backup.Objects.Add(MoveTemp(Object));
        }
    }
    for (const FEntityId Id : FindDeleted())
    {
        FSceneBackupObject Deleted;
        Deleted.Id = Id.ToString();
        Backup.Objects.Add(MoveTemp(Deleted));
    }
    return Backup;
}

TResult<void> MSceneDocument::RestoreBackup(const FSceneBackup& Backup)
{
    // Read in a world of its own first, so a text that cannot be read changes nothing
    TArray<FString> Given;
    for (const FSceneBackupObject& Object : Backup.Objects)
    {
        if (!Object.Text.IsEmpty())
        {
            Given.Add(Object.Text);
        }
    }
    const TUniquePtr<MWorld> Scratch = MWorld::Create();
    ENGINE_RETURN_IF_ERROR(FScene::ReadObjects(*Scratch, Types, Given, Prefabs));

    Transactions.Begin("Restore Unsaved Work", EChangeSource::Editor);
    if (FScene::FindSettings(*Scratch).IsValid() && GetSettings().IsValid())
    {
        // A scene without a file made settings of its own
        const MEntity Settings = GetSettings();
        Transactions.Modify(Settings);
        GetWorld().DestroyEntity(Settings);
    }
    TArray<FString> Texts = RemoveForBackup(Backup);
    Texts.Append(Given);
    const TResult<TArray<MEntity>> Made = FScene::ReadObjects(GetWorld(), Types, Texts, Prefabs);
    if (Made.IsError())
    {
        (void)Transactions.Cancel();
        return Made.GetError();
    }
    for (const MEntity Entity : *Made)
    {
        (void)FWorldCommands::RecordCreated(Transactions, Entity, Prefabs);
    }
    Transactions.End();
    return {};
}

TArray<FString> MSceneDocument::RemoveForBackup(const FSceneBackup& Backup)
{
    TSet<FString> Ids;
    TArray<MEntity> Roots;
    TArray<MEntity> Family;
    for (const FSceneBackupObject& Object : Backup.Objects)
    {
        Ids.Add(Object.Id);
        const TOptional<FEntityId> Id = FEntityId::Parse(Object.Id);
        if (const MEntity Entity = Id.IsSet() ? GetWorld().FindById(*Id) : MEntity(); Entity.IsValid())
        {
            Roots.Add(Entity);
            FWorldCommands::AddHierarchy(Entity, Family);
        }
    }

    // What is under a removed object and is not in the backup comes back as it is
    TArray<FString> Texts;
    for (const MEntity Entity : Family)
    {
        if (MPrefabLibrary::IsSavedAsObject(Entity) && !Ids.Contains(Entity.GetId().ToString()))
        {
            Texts.Add(FScene::WriteObject(Entity, Types, Prefabs));
        }
    }
    for (const MEntity Root : Roots)
    {
        Transactions.Modify(Root);
    }
    for (const MEntity Root : Roots)
    {
        if (Root.IsValid())
        {
            GetWorld().DestroyEntity(Root);
        }
    }
    return Texts;
}

FSceneKey MSceneDocument::MakeKey(const MAssetRegistry& Assets) const
{
    FSceneKey Key;
    Key.World = GetWorld().GetSerial();
    Key.Changes = Transactions.GetChangeCount();
    Key.bChanging = Transactions.IsOpen();
    Key.Saves = SaveCount;
    Key.Reloads = GetPrefabCount();
    Key.Scans = Assets.GetScanCount();
    return Key;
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
            Saved.Add(Settings.GetId(), FScene::WriteObject(Settings, Types, Prefabs));
            CountedAt = UINT64_MAX;
        }
        return;
    }
    Settings = Transactions.GetWorld().CreateEntity("World Settings");
    Settings.SetId(FEntityId::New());
    (void)Types.AddSceneSettings(Settings);
    Saved.Add(Settings.GetId(), FScene::WriteObject(Settings, Types, Prefabs));
    CountedAt = UINT64_MAX;
}

FString MSceneDocument::GetPrefabFile(FStringView ContentDirectory, FStringView Reference)
{
    return GetSceneFile(ContentDirectory, Reference);
}

FString MSceneDocument::GetSceneFile(FStringView ContentDirectory, FStringView Reference)
{
    return FAssetFile::GetPath(FPath::GetDirectory(FPath::Combine(ContentDirectory, Reference)), FPath::GetFileName(Reference));
}

void MSceneDocument::ReadAssetId()
{
    const TResult<FAssetMeta> Meta = FAssetFile::LoadMeta(SceneFile);
    AssetId = Meta.IsOk() ? Meta->Id : FAssetId();
    EntitiesDirectory = AssetId.IsValid() ? FScene::GetEntitiesDirectory(FindContentRoot(SceneFile, AssetId), AssetId) : FString();
}

FString MSceneDocument::FindContentRoot(FStringView File, const FAssetId& Id) const
{
    // The content folder that holds File and the entity folder of Id; the project's when none does yet
    for (FString Folder = FPath::GetDirectory(File); !Folder.IsEmpty(); Folder = FPath::GetDirectory(Folder))
    {
        if (FFileSystem::IsDirectory(FScene::GetEntitiesDirectory(Folder, Id)))
        {
            return Folder;
        }
        if (FPath::GetDirectory(Folder) == Folder)
        {
            break;
        }
    }
    return ContentDirectory;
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

TMap<FEntityId, FString> MSceneDocument::WriteObjects() const
{
    TMap<FEntityId, FString> Texts;
    for (const MEntity Entity : FScene::GetObjectEntities(Transactions.GetWorld()))
    {
        Texts.Add(Entity.GetId(), FScene::WriteObject(Entity, Types, Prefabs));
    }
    return Texts;
}

MEntity MSceneDocument::FindObject(FStringView Id) const
{
    // A file named in capital letters has the same id, but a save writes the object under its own name
    const TOptional<FEntityId> Parsed = FEntityId::Parse(Id);
    return Parsed.IsSet() && Parsed->ToString() == Id ? FindObject(*Parsed) : MEntity();
}

MEntity MSceneDocument::FindObject(FEntityId Id) const
{
    const MEntity Entity = GetWorld().FindById(Id);
    return Entity.IsValid() && MPrefabLibrary::IsSavedAsObject(Entity) ? Entity : MEntity();
}

TArray<FEntityId> MSceneDocument::FindDeleted() const
{
    TArray<FEntityId> Deleted;
    for (const auto& [Id, Text] : Saved)
    {
        if (!FindObject(Id).IsValid())
        {
            Deleted.Add(Id);
        }
    }
    return Deleted;
}

TResult<int32> MSceneDocument::WriteChanges()
{
    // Only the objects that differ from their files are made into text again
    (void)GetUnsavedCount();

    // Each file is replaced at once, so a failure leaves whole files; which ones is found out by comparing all
    CountedAt = UINT64_MAX;
    ++SaveCount;
    int32 Changed = 0;
    for (const MEntity Entity : FScene::GetObjectEntities(GetWorld()))
    {
        if (!UnsavedIds.Contains(Entity.GetId()))
        {
            continue;
        }
        if (Changed == 0)
        {
            // Fails when the document's file names no id, as there is no folder then
            ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(EntitiesDirectory));
        }
        const FString Text = FScene::WriteObject(Entity, Types, Prefabs);
        const FString Id = Entity.GetId().ToString();
        const FString File = GetObjectFile(Id);
        ENGINE_RETURN_IF_ERROR(FFileSystem::WriteTextFile(File, Text));
        Saved.Add(Entity.GetId(), Text);
        OnDisk.Add(Id, Text);
        Stamps.Add(Id, FFileSystem::GetChangeStamp(File).Get(0));
        ++Changed;
    }
    for (const FEntityId DeletedId : FindDeleted())
    {
        const FString Id = DeletedId.ToString();
        const FString File = GetObjectFile(Id);
        if (FFileSystem::Exists(File))
        {
            ENGINE_RETURN_IF_ERROR(FFileSystem::DeleteFile(File));
        }
        Saved.Remove(DeletedId);
        OnDisk.Remove(Id);
        Stamps.Remove(Id);
        ++Changed;
    }
    UnsavedIds.Clear();
    SetCounted();
    return Changed;
}

TMap<FString, FString> MSceneDocument::ReadDisk() const
{
    TMap<FString, FString> Disk;
    const TResult<TArray<FString>> Found = FScene::FindEntityFiles(EntitiesDirectory);
    const TArray<FString> Files = Found.IsOk() ? *Found : TArray<FString>();
    const TArray<TOptional<uint64>> Now = FFileSystem::GetChangeStamps(Files, Jobs);
    TArray<FString> Changed;
    for (int32 Index = 0; Index < Files.Num(); ++Index)
    {
        const FString Id = FPath::GetBaseFileName(Files[Index]);
        if (IsAsKnown(Id, Now[Index]))
        {
            Disk.Add(Id, OnDisk.FindChecked(Id));
        }
        else
        {
            Changed.Add(Files[Index]);
        }
    }
    const TArray<TResult<FString>> Texts = FFileSystem::ReadTextFiles(Changed, Jobs);
    for (int32 Index = 0; Index < Changed.Num(); ++Index)
    {
        Disk.Add(FPath::GetBaseFileName(Changed[Index]), MakeDiskText(Texts[Index]));
    }
    return Disk;
}

bool MSceneDocument::IsAsKnown(FStringView Id, const TOptional<uint64>& Stamp) const
{
    const uint64* const Known = Stamps.Find(FString(Id));
    return Known != nullptr && Stamp == *Known;
}

FString MSceneDocument::MakeDiskText(const TResult<FString>& Text)
{
    return Text.IsOk() ? Text->Replace("\r\n", "\n") : FString();
}

FString MSceneDocument::ReadObjectName(FStringView Text, FStringView Id)
{
    FSceneDocumentObjectName Header;
    (void)FPropertyText::Read(FReflection::GetStruct<FSceneDocumentObjectName>(), &Header, Text, "Object");
    return Header.Name.IsEmpty() ? FString(Id) : Header.Name;
}

FString MSceneDocument::GetObjectFile(FStringView Id) const
{
    return FPath::Combine(EntitiesDirectory, FString::Format("{}.{}", Id, FScene::EntityExtension));
}
