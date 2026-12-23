#include "Scenes/Library/FScene.h"

#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Prefabs/MPrefabValues.h"
#include "Scenes/Library/FSceneText.h"
#include "World/FWorldAssetTypes.h"

MEntity FScene::FindSettings(MWorld& World)
{
    MEntity Found;
    const auto KeepFirst = [&Found](MEntity Entity, const FSceneSettingsComponent&)
    {
        Found = Found.IsValid() ? Found : Entity;
    };
    World.Each<FSceneSettingsComponent>(KeepFirst);
    return Found;
}

bool FScene::HoldsObjects(FName Type)
{
    return Type == FWorldAssetTypes::Scene || Type == FWorldAssetTypes::Prefab;
}

FString FScene::MakeSceneFileText()
{
    return FString::Format("[Scene]\nFormat = {}\n", FileFormat);
}

FString FScene::GetEntitiesDirectory(FStringView ContentRoot, const FAssetId& Id)
{
    return FPath::Combine(FPath::Combine(ContentRoot, Id.ToString()), EntitiesFolder);
}

FString FScene::GetEntitiesDirectory(const MAssetRegistry& Assets, const FAssetEntry& Entry)
{
    return GetEntitiesDirectory(Assets.GetContentRoot(Entry), Entry.Id);
}

FString FScene::GetEntityFile(FStringView Directory, FEntityId Id)
{
    return FPath::Combine(Directory, FString::Format("{}.{}", Id.ToString(), EntityExtension));
}

bool FScene::IsEntityFile(FStringView Path)
{
    return FPath::GetExtension(Path).Equals(EntityExtension, ECaseSensitivity::Insensitive);
}

FAssetId FScene::GetOwner(FStringView Path)
{
    // Content/<scene id>/__Entities__/<entity id>.entity
    const FString Entities = FPath::GetDirectory(FPath::Normalize(Path));
    if (!IsEntityFile(Path) || FPath::GetFileName(Entities) != EntitiesFolder)
    {
        return FAssetId();
    }
    return FAssetId::Parse(FPath::GetFileName(FPath::GetDirectory(Entities))).Get(FAssetId());
}

FString FScene::Tidy(FStringView Object)
{
    FString Text = FString(Object).Replace("\r\n", "\n");
    while (Text.EndsWith("\n") || Text.EndsWith(" "))
    {
        Text = Text.LeftChop(1);
    }
    return Text.IsEmpty() ? Text : Text + "\n";
}

FString FScene::GetObjectId(FStringView Object)
{
    // The id is the first Id line after [Object]
    const int32 Found = Object.Find("\nId = \"");
    if (Found == IndexNone)
    {
        return FString();
    }
    const int32 Start = Found + 7;
    const int32 End = Object.Find("\"", ECaseSensitivity::Sensitive, Start);
    return End == IndexNone ? FString() : FString(Object.Mid(Start, End - Start));
}

TResult<FAssetId> FScene::CreateFile(FStringView Path, FName Type, FStringView ContentRoot, TArrayView<const FString> Objects, FAssetId Id)
{
    FAssetMeta Meta;
    Meta.Id = Id.IsValid() ? Id : FAssetId::New();
    Meta.Type = FString(Type.GetText());
    const FString Head = Type == FWorldAssetTypes::Prefab ? MPrefabLibrary::MakePrefabFileText() : MakeSceneFileText();
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(FPath::GetDirectory(Path)));
    ENGINE_RETURN_IF_ERROR(WriteObjects(GetEntitiesDirectory(ContentRoot, Meta.Id), Objects));
    ENGINE_RETURN_IF_ERROR(FAssetFile::Save(Path, Meta, Head));
    return Meta.Id;
}

TResult<void> FScene::WriteObjects(FStringView Directory, TArrayView<const FString> Objects)
{
    // Each object in the file of its id; a file whose object is gone goes too
    TSet<FString> Written;
    for (const FString& Object : Objects)
    {
        const TOptional<FEntityId> Id = FEntityId::Parse(GetObjectId(Object));
        if (!Id.IsSet())
        {
            return MakeError("An object to save names no id: {}", Object.View().Left(80));
        }
        const FString File = FPath::Normalize(GetEntityFile(Directory, *Id));
        ENGINE_RETURN_IF_ERROR(FFileSystem::WriteTextFile(File, Tidy(Object)));
        Written.Add(File);
    }
    const TResult<TArray<FString>> Files = FindEntityFiles(Directory);
    ENGINE_RETURN_IF_ERROR(Files);
    for (const FString& File : *Files)
    {
        if (!Written.Contains(FPath::Normalize(File)))
        {
            ENGINE_RETURN_IF_ERROR(FFileSystem::DeleteFile(File));
        }
    }
    return {};
}

FString FScene::WriteEntity(MEntity Entity, const MComponentRegistry& Types)
{
    return FSceneText::WriteHeader(Entity, "") + FSceneText::WriteComponents(Entity, MEntity(), Types, "Components");
}

FString FScene::WriteObject(MEntity Entity, const MComponentRegistry& Types, MPrefabLibrary* Prefabs)
{
    const FPrefabLinkComponent* const Link = Entity.FindComponent<FPrefabLinkComponent>();
    if (Link == nullptr || !Link->Path.IsEmpty() || Prefabs == nullptr)
    {
        return WriteEntity(Entity, Types);
    }

    // An instance read without its prefab has nothing to compare with
    const FString Header = FSceneText::WriteHeader(Entity, Link->Prefab.ToString());
    const FUnreadObjectComponent* const Unread = Entity.FindComponent<FUnreadObjectComponent>();
    if (Unread != nullptr && Unread->bPrefabMissing)
    {
        return Header + FSceneText::WriteUnreadInstance(Entity, *Unread, Types);
    }

    // An instance root: the prefab in the header, then its differences from the prefab
    MPrefabValues Values(*Prefabs, Types);
    return Header + FSceneText::WriteComponents(Entity, Values.Find(*Link), Types, "Components") + FSceneText::WriteOverrides(Entity, Types, *Prefabs, Values)
        + (Unread != nullptr ? FSceneText::WriteUnreadOverrides(Entity, *Unread) : FString());
}

TArray<MEntity> FScene::GetObjectEntities(MWorld& World)
{
    TArray<MEntity> Entities;
    for (const MEntity Entity : World.GetAuthoredEntities())
    {
        if (MPrefabLibrary::IsSavedAsObject(Entity))
        {
            Entities.Add(Entity);
        }
    }
    return Entities;
}

TResult<TArray<MEntity>> FScene::CopyObjects(TArrayView<const MEntity> AllSources, MWorld& Into, const MComponentRegistry& Types, MPrefabLibrary* Prefabs, TMap<FEntityId, FEntityId>* OutIds)
{
    // Generated entities are left out: what made them makes them again
    TArray<MEntity> Sources;
    for (const MEntity Source : AllSources)
    {
        if (!Source.HasComponent<FGeneratedComponent>())
        {
            Sources.Add(Source);
        }
    }

    // First each copy with its new id: an instance's root makes its whole instance
    TMap<FEntityId, FEntityId> Ids;
    TArray<MEntity> Made;
    TArray<TArray<MEntity>> Members;
    for (const MEntity Source : Sources)
    {
        const TResult<MEntity> Copy = MakeCopy(Source, Into, Prefabs, Ids, Members.Emplace());
        if (Copy.IsError())
        {
            // The caller knows none of the copies made so far, so they go again
            for (const MEntity Entity : Made)
            {
                Entity.Destroy();
            }
            return Copy.GetError();
        }
        Made.Add(*Copy);
    }

    // Then the values: each entity gets its source's, references pointing at copies
    for (int32 Index = 0; Index < Made.Num(); ++Index)
    {
        for (const MEntity Member : Members[Index])
        {
            const FEntityId* const NewId = Ids.Find(Member.GetId());
            const MEntity Target = NewId != nullptr ? Into.FindById(*NewId) : Made[Index];
            if (Target.IsValid())
            {
                CopyEntity(Member, Target, Types, Ids);
            }
        }
    }
    LinkParents(Sources, Made, Into, Ids);
    Into.RefreshTransforms();
    if (OutIds != nullptr)
    {
        *OutIds = MoveTemp(Ids);
    }
    return Made;
}

TResult<MEntity> FScene::MakeCopy(MEntity Source, MWorld& Into, MPrefabLibrary* Prefabs, TMap<FEntityId, FEntityId>& Ids, TArray<MEntity>& OutMembers)
{
    // An instance's root makes its whole instance, each entity with the id its path gives
    const FEntityId NewId = FEntityId::New();
    const FPrefabLinkComponent* const Link = Source.FindComponent<FPrefabLinkComponent>();
    if (Link != nullptr && Link->Path.IsEmpty() && Prefabs != nullptr)
    {
        const TResult<MEntity> Instance = Prefabs->Instantiate(Into, Link->Prefab, MEntity(), NewId);
        ENGINE_RETURN_IF_ERROR(Instance);
        OutMembers = MPrefabLibrary::GetInstanceEntities(Source);
        for (const MEntity Member : OutMembers)
        {
            Ids.Add(Member.GetId(), MPrefabLibrary::GetInstanceId(NewId, Member.GetComponent<FPrefabLinkComponent>().Path));
        }
        if (const FUnreadObjectComponent* const Unread = Source.FindComponent<FUnreadObjectComponent>(); Unread != nullptr && !Unread->Object.IsEmpty())
        {
            Instance->FindOrAddComponent<FUnreadObjectComponent>().Object = Unread->Object;
        }
        return *Instance;
    }
    const MEntity Copy = Into.CreateEntity(Source.GetName());
    Copy.SetId(NewId);
    if (Source.GetId().IsValid())
    {
        Ids.Add(Source.GetId(), NewId);
    }
    OutMembers = {Source};
    return Copy;
}

void FScene::CopyEntity(MEntity From, MEntity To, const MComponentRegistry& Types, const TMap<FEntityId, FEntityId>& Ids)
{
    TArray<FString> Keys;
    for (const FComponentPart& Part : Types.GetParts(From))
    {
        Keys.Add(Part.Key);
    }
    Types.SetParts(To, Keys);
    Types.CopyParts(From, To, Ids);
    To.SetName(From.GetName());
    To.SetFolder(From.GetFolder());
    To.SetActive(From.IsActiveSelf());
    MComponentRegistry::ValidateBehaviors(To);
}

void FScene::LinkParents(TArrayView<const MEntity> Sources, TArrayView<const MEntity> Copies, MWorld& World, const TMap<FEntityId, FEntityId>& Ids)
{
    for (int32 Index = 0; Index < Copies.Num(); ++Index)
    {
        const MEntity Parent = Sources[Index].GetParent();
        const FEntityId* const NewParent = Parent.IsValid() ? Ids.Find(Parent.GetId()) : nullptr;
        if (NewParent != nullptr)
        {
            (void)Copies[Index].SetParent(World.FindById(*NewParent));
        }
    }
}

TResult<TArray<MEntity>> FScene::ReadObjectsAsNew(MWorld& World, const MComponentRegistry& Types, TArrayView<const FString> Objects, MPrefabLibrary* Prefabs)
{
    // The objects are read without their parents in a world of their own
    TArray<FString> Parents;
    const TUniquePtr<MWorld> Scratch = MWorld::Create();
    const TResult<TArray<MEntity>> Read = ReadEntities(*Scratch, Types, Objects, Prefabs, Parents);
    ENGINE_RETURN_IF_ERROR(Read);

    // Copied in with new ids; a parent among the objects is the copy, any other one already in World
    TMap<FEntityId, FEntityId> Ids;
    const TResult<TArray<MEntity>> Copies = CopyObjects(*Read, World, Types, Prefabs, &Ids);
    ENGINE_RETURN_IF_ERROR(Copies);
    for (int32 Index = 0; Index < Copies->Num(); ++Index)
    {
        const TOptional<FEntityId> ParentId = FEntityId::Parse(Parents[Index]);
        if (!ParentId.IsSet())
        {
            continue;
        }
        const FEntityId* const Copied = Ids.Find(ParentId.GetValue());
        const MEntity Parent = World.FindById(Copied != nullptr ? *Copied : ParentId.GetValue());
        if (Parent.IsValid())
        {
            (void)(*Copies)[Index].SetParent(Parent);
        }
    }
    World.RefreshTransforms();
    return Copies;
}

TResult<TArray<MEntity>> FScene::ReadObjects(MWorld& World, const MComponentRegistry& Types, TArrayView<const FString> Objects, MPrefabLibrary* Prefabs)
{
    // First the entities with their components, then the parents, which may come later
    TArray<FString> Parents;
    const TResult<TArray<MEntity>> Entities = ReadEntities(World, Types, Objects, Prefabs, Parents);
    ENGINE_RETURN_IF_ERROR(Entities);
    for (int32 Index = 0; Index < Entities->Num(); ++Index)
    {
        if (Parents[Index].IsEmpty())
        {
            continue;
        }
        const MEntity Entity = (*Entities)[Index];
        const TOptional<FEntityId> ParentId = FEntityId::Parse(Parents[Index]);
        const MEntity Parent = ParentId.IsSet() ? World.FindById(ParentId.GetValue()) : MEntity();
        if (!Parent.IsValid() || !Entity.SetParent(Parent))
        {
            FLog::Warning(LogScene, "'{}' names a parent, {}, that is not in the scene. It stays without one here; saving the scene keeps the parent's id.", Entity.GetName(), Parents[Index]);
            if (!Parent.IsValid())
            {
                Entity.FindOrAddComponent<FUnreadObjectComponent>().Parent = ParentId.Get(FEntityId());
            }
        }
    }
    World.RefreshTransforms();
    return Entities;
}

TResult<TArray<MEntity>> FScene::ReadEntities(MWorld& World, const MComponentRegistry& Types, TArrayView<const FString> Objects, MPrefabLibrary* Prefabs, TArray<FString>& OutParents)
{
    TArray<MEntity> Entities;
    for (const FString& Object : Objects)
    {
        FString Parent;
        const TResult<MEntity> Entity = FSceneText::ReadObject(World, Types, Object, Prefabs, Parent);
        ENGINE_RETURN_IF_ERROR(Entity);
        Entities.Add(*Entity);
        OutParents.Add(MoveTemp(Parent));
    }
    return Entities;
}

TResult<TArray<FString>> FScene::FindEntityFiles(FStringView Directory)
{
    // A scene without entities has no folder
    if (!FFileSystem::IsDirectory(Directory))
    {
        return TArray<FString>();
    }
    TResult<TArray<FString>> Files = FFileSystem::ListFiles(Directory);
    ENGINE_RETURN_IF_ERROR(Files);
    Files->RemoveAll([](const FString& File)
    {
        return !IsEntityFile(File);
    });
    return Files;
}

TResult<TArray<FString>> FScene::ReadObjectTexts(FStringView Directory, MJobSystem* Jobs)
{
    const TResult<TArray<FString>> Files = FindEntityFiles(Directory);
    ENGINE_RETURN_IF_ERROR(Files);
    TArray<FString> Objects;
    for (TResult<FString>& Text : FFileSystem::ReadTextFiles(*Files, Jobs))
    {
        ENGINE_RETURN_IF_ERROR(Text);
        Objects.Add(Text.StealValue());
    }
    return Objects;
}

TResult<int32> FScene::Load(MWorld& World, const MComponentRegistry& Types, FStringView Directory, MPrefabLibrary* Prefabs, MJobSystem* Jobs)
{
    const TResult<TArray<FString>> Texts = ReadObjectTexts(Directory, Jobs);
    ENGINE_RETURN_IF_ERROR(Texts);
    const TResult<TArray<MEntity>> Entities = ReadObjects(World, Types, *Texts, Prefabs);
    if (Entities.IsError())
    {
        return MakeError("The scene cannot load: {}", Entities.GetError().Message);
    }
    return Entities->Num();
}
