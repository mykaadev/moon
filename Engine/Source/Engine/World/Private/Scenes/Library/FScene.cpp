#include "Scenes/Library/FScene.h"

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Scenes/Library/FSceneText.h"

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

FString FScene::GetObjectsDirectory(FStringView SceneFile)
{
    return FPath::Combine(FPath::GetDirectory(SceneFile), "Objects");
}

FString FScene::GetObjectFile(FStringView SceneFile, FEntityId Id)
{
    return FPath::Combine(GetObjectsDirectory(SceneFile), FString::Format("{}.{}", Id.ToString(), ObjectExtension));
}

bool FScene::IsObjectFile(FStringView Path)
{
    const FString Directory = FPath::GetDirectory(Path);
    if (!FPath::GetExtension(Path).Equals(ObjectExtension, ECaseSensitivity::Insensitive) || FPath::GetFileName(Directory) != "Objects")
    {
        return false;
    }
    const auto IsSceneOrPrefab = [](const FString& Sibling)
    {
        const FString Extension = FPath::GetExtension(Sibling);
        return Extension.Equals(FileExtension, ECaseSensitivity::Insensitive) || Extension.Equals(MPrefabLibrary::FileExtension, ECaseSensitivity::Insensitive);
    };
    const TResult<TArray<FString>> Siblings = FFileSystem::ListFiles(FPath::GetDirectory(Directory));
    return Siblings.IsOk() && Siblings->ContainsByPredicate(IsSceneOrPrefab);
}

FString FScene::MakeSceneFileText()
{
    return FString::Format("[Scene]\nFormat = {}\n", FileFormat);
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

    // An instance read without its prefab has nothing to compare with, also when the prefab is back since
    const FString Header = FSceneText::WriteHeader(Entity, Link->Prefab.ToString());
    const FUnreadObjectComponent* const Unread = Entity.FindComponent<FUnreadObjectComponent>();
    if (Unread != nullptr && Unread->bPrefabMissing)
    {
        return Header + FSceneText::WriteUnreadInstance(Entity, *Unread, Types);
    }

    // An instance's root: the prefab in the header, what differs from the prefab's root, then what it changed on its other entities
    return Header + FSceneText::WriteComponents(Entity, Prefabs->FindPath(Link->Prefab, ""), Types, "Components") + FSceneText::WriteOverrides(Entity, Link->Prefab, Types, *Prefabs)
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
        ENGINE_RETURN_IF_ERROR(Copy);
        Made.Add(*Copy);
    }

    // Then the values: each entity gets exactly its source's, with references among the copies pointing at the copies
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

TResult<TArray<FString>> FScene::ListObjectFiles(FStringView SceneFile)
{
    const FString Directory = GetObjectsDirectory(SceneFile);
    if (!FFileSystem::IsDirectory(Directory))
    {
        return TArray<FString>();
    }
    TResult<TArray<FString>> Files = FFileSystem::ListFiles(Directory);
    ENGINE_RETURN_IF_ERROR(Files);
    Files->RemoveAll([](const FString& File)
    {
        return !FPath::GetExtension(File).Equals(ObjectExtension, ECaseSensitivity::Insensitive);
    });
    Files->Sort();
    return Files;
}

TResult<TArray<FString>> FScene::ReadObjectFiles(FStringView SceneFile)
{
    if (!FFileSystem::IsFile(SceneFile))
    {
        return MakeError("There is no scene file '{}'.", SceneFile);
    }
    const TResult<TArray<FString>> Files = ListObjectFiles(SceneFile);
    ENGINE_RETURN_IF_ERROR(Files);
    TArray<FString> Texts;
    for (const FString& File : *Files)
    {
        TResult<FString> Text = FFileSystem::ReadTextFile(File);
        ENGINE_RETURN_IF_ERROR(Text);
        Texts.Add(MoveTemp(*Text));
    }
    return Texts;
}

TResult<int32> FScene::Load(MWorld& World, const MComponentRegistry& Types, FStringView SceneFile, MPrefabLibrary* Prefabs)
{
    const TResult<TArray<FString>> Texts = ReadObjectFiles(SceneFile);
    ENGINE_RETURN_IF_ERROR(Texts);
    const TResult<TArray<MEntity>> Entities = ReadObjects(World, Types, *Texts, Prefabs);
    if (Entities.IsError())
    {
        return MakeError("The scene '{}' cannot load: {}", FPath::GetBaseFileName(SceneFile), Entities.GetError().Message);
    }
    return Entities->Num();
}
