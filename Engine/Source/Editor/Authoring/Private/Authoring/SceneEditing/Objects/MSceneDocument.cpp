#include "Authoring/SceneEditing/Objects/MSceneDocument.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Types/FSceneDocumentObjectName.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CUnreadObjectComponent.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

/** The most objects that a refused save names */
static constexpr int32 MaxListedConflicts = 6;

MSceneDocument::MSceneDocument(MTransactions& InTransactions, const MComponentRegistry& InTypes,
    FStringView InContentDirectory, SPrefabLibrarySubsystem* InPrefabs, MJobSystem* InJobs)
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
    if (SceneFile.IsEmpty() || !LSceneLibrary::IsEntityFile(Path) || !LPathLibrary::IsSame(LPathLibrary::GetDirectory(Path), EntitiesDirectory))
    {
        return false;
    }
    const FString Id = LPathLibrary::GetBaseFileName(Path);
    const FString* const Known = OnDisk.Find(Id);
    if (!LFileSystemLibrary::IsFile(Path))
    {
        return Known != nullptr;
    }
    return Known == nullptr || (!IsAsKnown(Id, LFileSystemLibrary::GetChangeStamp(Path)) && *Known != MakeDiskText(LFileSystemLibrary::ReadTextFile(Path)));
}

bool MSceneDocument::HasReturnedPrefab() const
{
    if (Prefabs == nullptr)
    {
        return false;
    }
    bool bReturned = false;
    GetWorld().Each<CUnreadObjectComponent, CPrefabLinkComponent>(
        [this, &bReturned](FEntity, const CUnreadObjectComponent& Unread, const CPrefabLinkComponent& Link)
    {
        bReturned = bReturned || (Unread.bPrefabMissing && !Prefabs->GetProblem(Link.Prefab).IsSet());
    });
    return bReturned;
}

TResult<int32> MSceneDocument::Open(FStringView InFile)
{
    // The file is copied first: it may be this document's own file, which Clear resets
    const FString File(InFile);
    const TResult<FAssetMeta> Meta = LAssetFileLibrary::LoadMeta(File);
    ENGINE_RETURN_IF_ERROR(Meta);
    const EDocumentType NewType = FName::FromRuntime(Meta->Type) == FWorldAssetTypes::Prefab ? EDocumentType::Prefab : EDocumentType::Scene;

    // Each file is read once, so what the document knows of the disk is what it opens
    const TResult<TArray<FString>> Files = LSceneLibrary::FindEntityFiles(LSceneLibrary::GetEntitiesDirectory(FindContentRoot(File, Meta->Id), Meta->Id));
    ENGINE_RETURN_IF_ERROR(Files);
    TArray<FString> Texts;
    TMap<FString, FString> Disk;
    const TArray<TOptional<uint64>> Found = LFileSystemLibrary::GetChangeStamps(*Files, Jobs);
    TArray<TResult<FString>> Read = LFileSystemLibrary::ReadTextFiles(*Files, Jobs);
    for (int32 Index = 0; Index < Read.Num(); ++Index)
    {
        ENGINE_RETURN_IF_ERROR(Read[Index]);
        Disk.Add(LPathLibrary::GetBaseFileName((*Files)[Index]), MakeDiskText(Read[Index]));
        Texts.Add(Read[Index].StealValue());
    }

    // The world empties first; a scene that fails to load stays empty and untitled
    Clear();
    const TResult<TArray<FEntity>> Entities = LSceneLibrary::ReadObjects(Transactions.GetWorld(), Types, Texts, Prefabs);
    if (Entities.IsError())
    {
        New();
        return MakeError("'{}' cannot open: {}", LPathLibrary::GetBaseFileName(File), Entities.GetError().Message);
    }
    Type = NewType;
    SceneFile = File;
    ReadAssetId();
    Saved = WriteObjects();
    OnDisk = MoveTemp(Disk);
    for (int32 Index = 0; Index < Files->Num(); ++Index)
    {
        Stamps.Add(LPathLibrary::GetBaseFileName((*Files)[Index]), Found[Index].Get(0));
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
    else if (!IsUntitled() && !LFileSystemLibrary::IsFile(SceneFile))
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
    if (!LFileSystemLibrary::IsFile(SceneFile))
    {
        Names.Add(FString::Format("{} (deleted)", LPathLibrary::GetFileName(SceneFile)));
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
        const FEntity Mine = FindObject(Id);
        if (Mine.IsValid() && LSceneLibrary::WriteObject(Mine, Types, Prefabs) == Text)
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
    Names.SetNum(LMathLibrary::Min(Names.Num(), MaxListedConflicts));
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
    if (LFileSystemLibrary::Exists(File))
    {
        return MakeError("'{}' exists already; choose another name.", Reference);
    }
    ENGINE_RETURN_IF_ERROR(LSceneLibrary::CreateFile(File, FWorldAssetTypes::Scene, ContentDirectory, TArrayView<const FString>()));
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
    ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(SceneFile)));
    ENGINE_RETURN_IF_ERROR(LAssetFileLibrary::Save(SceneFile, Meta, IsPrefab() ? SPrefabLibrarySubsystem::MakePrefabFileText() : LSceneLibrary::MakeSceneFileText()));
    ReadAssetId();
    Saved = TMap<FEntityId, FString>();
    CountedAt = UINT64_MAX;
    return {};
}

FString MSceneDocument::GetName() const
{
    return IsUntitled() ? FString("Untitled") : LPathLibrary::GetBaseFileName(SceneFile);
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
        World.Each<CPrefabLinkComponent>([&Held](FEntity, const CPrefabLinkComponent& Link)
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
        return MakeError("'{}' holds '{}': a {} cannot contain itself.", LPathLibrary::GetBaseFileName(*File), GetName(), Noun);
    }
    return {};
}

FString MSceneDocument::GetReference() const
{
    if (IsUntitled())
    {
        return FString();
    }
    const FString Scene = LPathLibrary::Normalize(LPathLibrary::Combine(LPathLibrary::GetDirectory(SceneFile), GetName()));
    const FString Content = FString::Format("{}/", LPathLibrary::Normalize(ContentDirectory));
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
        const FEntity Object = FindObject(Id);
        const FString* const Before = Saved.Find(Id);
        const bool bSaved = Object.IsValid() ? Before != nullptr && *Before == LSceneLibrary::WriteObject(Object, Types, Prefabs) : Before == nullptr;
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
            if (const FEntity Object = GetObject(GetWorld().FindById(Id)); Object.IsValid())
            {
                Ids.Add(Object.GetId());
            }
        }
        return Ids;
    }

    // Everything there is and everything there was
    for (const FEntity Entity : LSceneLibrary::GetObjectEntities(GetWorld()))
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

bool MSceneDocument::IsUnsaved(FEntity Entity)
{
    (void)GetUnsavedCount();
    if (UnsavedIds.IsEmpty())
    {
        return false;
    }

    const FEntity Object = GetObject(Entity);
    return Object.IsValid() && UnsavedIds.Contains(Object.GetId());
}

FEntity MSceneDocument::GetObject(FEntity Entity)
{
    // An entity inside an instance is saved in its root's object
    const FEntity Object = SPrefabLibrarySubsystem::IsSavedAsObject(Entity) ? Entity : SPrefabLibrarySubsystem::FindInstanceRoot(Entity);
    return Object.IsValid() && Object.GetId().IsValid() ? Object : FEntity();
}

TArray<FString> MSceneDocument::GetUnsavedNames() const
{
    TArray<FString> Names;
    for (const FEntity Entity : LSceneLibrary::GetObjectEntities(GetWorld()))
    {
        const FString* const Before = Saved.Find(Entity.GetId());
        if (Before == nullptr || *Before != LSceneLibrary::WriteObject(Entity, Types, Prefabs))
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
    for (const FEntity Entity : LSceneLibrary::GetObjectEntities(GetWorld()))
    {
        if (UnsavedIds.Contains(Entity.GetId()))
        {
            FSceneBackupObject Object;
            Object.Id = Entity.GetId().ToString();
            Object.Text = LSceneLibrary::WriteObject(Entity, Types, Prefabs);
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
    ENGINE_RETURN_IF_ERROR(LSceneLibrary::ReadObjects(*Scratch, Types, Given, Prefabs));

    Transactions.Begin("Restore Unsaved Work", EChangeSource::Editor);
    if (LSceneLibrary::FindSettings(*Scratch).IsValid() && GetSettings().IsValid())
    {
        // A scene without a file made settings of its own
        const FEntity Settings = GetSettings();
        Transactions.Modify(Settings);
        GetWorld().DestroyEntity(Settings);
    }
    TArray<FString> Texts = RemoveForBackup(Backup);
    Texts.Append(Given);
    const TResult<TArray<FEntity>> Made = LSceneLibrary::ReadObjects(GetWorld(), Types, Texts, Prefabs);
    if (Made.IsError())
    {
        (void)Transactions.Cancel();
        return Made.GetError();
    }
    for (const FEntity Entity : *Made)
    {
        (void)LWorldCommandsLibrary::RecordCreated(Transactions, Entity, Prefabs);
    }
    Transactions.End();
    return {};
}

TArray<FString> MSceneDocument::RemoveForBackup(const FSceneBackup& Backup)
{
    TSet<FString> Ids;
    TArray<FEntity> Roots;
    TArray<FEntity> Family;
    for (const FSceneBackupObject& Object : Backup.Objects)
    {
        Ids.Add(Object.Id);
        const TOptional<FEntityId> Id = FEntityId::Parse(Object.Id);
        if (const FEntity Entity = Id.IsSet() ? GetWorld().FindById(*Id) : FEntity(); Entity.IsValid())
        {
            Roots.Add(Entity);
            LWorldCommandsLibrary::AddHierarchy(Entity, Family);
        }
    }

    // What is under a removed object and is not in the backup comes back as it is
    TArray<FString> Texts;
    for (const FEntity Entity : Family)
    {
        if (SPrefabLibrarySubsystem::IsSavedAsObject(Entity) && !Ids.Contains(Entity.GetId().ToString()))
        {
            Texts.Add(LSceneLibrary::WriteObject(Entity, Types, Prefabs));
        }
    }
    for (const FEntity Root : Roots)
    {
        Transactions.Modify(Root);
    }
    for (const FEntity Root : Roots)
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

FEntity MSceneDocument::GetSettings() const
{
    return LSceneLibrary::FindSettings(Transactions.GetWorld());
}

void MSceneDocument::EnsureSettings()
{
    if (IsPrefab())
    {
        return;
    }

    // Settings the scene was saved without take their defaults
    FEntity Settings = GetSettings();
    if (Settings.IsValid())
    {
        if (Types.AddSceneSettings(Settings))
        {
            Saved.Add(Settings.GetId(), LSceneLibrary::WriteObject(Settings, Types, Prefabs));
            CountedAt = UINT64_MAX;
        }
        return;
    }
    Settings = Transactions.GetWorld().CreateEntity("World Settings");
    Settings.SetId(FEntityId::New());
    (void)Types.AddSceneSettings(Settings);
    Saved.Add(Settings.GetId(), LSceneLibrary::WriteObject(Settings, Types, Prefabs));
    CountedAt = UINT64_MAX;
}

FString MSceneDocument::GetPrefabFile(FStringView ContentDirectory, FStringView Reference)
{
    return GetSceneFile(ContentDirectory, Reference);
}

FString MSceneDocument::GetSceneFile(FStringView ContentDirectory, FStringView Reference)
{
    return LAssetFileLibrary::GetPath(LPathLibrary::GetDirectory(LPathLibrary::Combine(ContentDirectory, Reference)), LPathLibrary::GetFileName(Reference));
}

void MSceneDocument::ReadAssetId()
{
    const TResult<FAssetMeta> Meta = LAssetFileLibrary::LoadMeta(SceneFile);
    AssetId = Meta.IsOk() ? Meta->Id : FAssetId();
    EntitiesDirectory = AssetId.IsValid() ? LSceneLibrary::GetEntitiesDirectory(FindContentRoot(SceneFile, AssetId), AssetId) : FString();
}

FString MSceneDocument::FindContentRoot(FStringView File, const FAssetId& Id) const
{
    // The content folder that holds File and the entity folder of Id; the project's when none does yet
    for (FString Folder = LPathLibrary::GetDirectory(File); !Folder.IsEmpty(); Folder = LPathLibrary::GetDirectory(Folder))
    {
        if (LFileSystemLibrary::IsDirectory(LSceneLibrary::GetEntitiesDirectory(Folder, Id)))
        {
            return Folder;
        }
        if (LPathLibrary::GetDirectory(Folder) == Folder)
        {
            break;
        }
    }
    return ContentDirectory;
}

TResult<void> MSceneDocument::ValidateName(FStringView Name)
{
    bool bValid = !Name.IsEmpty() && Name.Len() <= 64 && LCharLibrary::IsAlpha(Name[0]);
    for (const char Character : Name)
    {
        bValid = bValid && (LCharLibrary::IsAlphaNumeric(Character) || Character == '_' || Character == '-');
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
    for (const FEntity Entity : LSceneLibrary::GetObjectEntities(Transactions.GetWorld()))
    {
        Texts.Add(Entity.GetId(), LSceneLibrary::WriteObject(Entity, Types, Prefabs));
    }
    return Texts;
}

FEntity MSceneDocument::FindObject(FStringView Id) const
{
    // A file named in capital letters has the same id, but a save writes the object under its own name
    const TOptional<FEntityId> Parsed = FEntityId::Parse(Id);
    return Parsed.IsSet() && Parsed->ToString() == Id ? FindObject(*Parsed) : FEntity();
}

FEntity MSceneDocument::FindObject(FEntityId Id) const
{
    const FEntity Entity = GetWorld().FindById(Id);
    return Entity.IsValid() && SPrefabLibrarySubsystem::IsSavedAsObject(Entity) ? Entity : FEntity();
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
    for (const FEntity Entity : LSceneLibrary::GetObjectEntities(GetWorld()))
    {
        if (!UnsavedIds.Contains(Entity.GetId()))
        {
            continue;
        }
        if (Changed == 0)
        {
            // Fails when the document's file names no id, as there is no folder then
            ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::CreateDirectories(EntitiesDirectory));
        }
        const FString Text = LSceneLibrary::WriteObject(Entity, Types, Prefabs);
        const FString Id = Entity.GetId().ToString();
        const FString File = GetObjectFile(Id);
        ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::WriteTextFile(File, Text));
        Saved.Add(Entity.GetId(), Text);
        OnDisk.Add(Id, Text);
        Stamps.Add(Id, LFileSystemLibrary::GetChangeStamp(File).Get(0));
        ++Changed;
    }
    for (const FEntityId DeletedId : FindDeleted())
    {
        const FString Id = DeletedId.ToString();
        const FString File = GetObjectFile(Id);
        if (LFileSystemLibrary::Exists(File))
        {
            ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::DeleteFile(File));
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
    const TResult<TArray<FString>> Found = LSceneLibrary::FindEntityFiles(EntitiesDirectory);
    const TArray<FString> Files = Found.IsOk() ? *Found : TArray<FString>();
    const TArray<TOptional<uint64>> Now = LFileSystemLibrary::GetChangeStamps(Files, Jobs);
    TArray<FString> Changed;
    for (int32 Index = 0; Index < Files.Num(); ++Index)
    {
        const FString Id = LPathLibrary::GetBaseFileName(Files[Index]);
        if (IsAsKnown(Id, Now[Index]))
        {
            Disk.Add(Id, OnDisk.FindChecked(Id));
        }
        else
        {
            Changed.Add(Files[Index]);
        }
    }
    const TArray<TResult<FString>> Texts = LFileSystemLibrary::ReadTextFiles(Changed, Jobs);
    for (int32 Index = 0; Index < Changed.Num(); ++Index)
    {
        Disk.Add(LPathLibrary::GetBaseFileName(Changed[Index]), MakeDiskText(Texts[Index]));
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
    (void)LPropertyTextLibrary::Read(LReflectionLibrary::GetStruct<FSceneDocumentObjectName>(), &Header, Text, "Object");
    return Header.Name.IsEmpty() ? FString(Id) : Header.Name;
}

FString MSceneDocument::GetObjectFile(FStringView Id) const
{
    return LPathLibrary::Combine(EntitiesDirectory, FString::Format("{}.{}", Id, LSceneLibrary::EntityExtension));
}
