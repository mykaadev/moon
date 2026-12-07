#include "Scenes/Library/FScene.h"

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Scenes/Library/FSceneText.h"

static constexpr FLogCategory LogScene{"Scene"};

MEntity FScene::FindSettings(MWorld& World)
{
    MEntity Found;
    World.Each<FSceneSettingsComponent>(
        [&Found](MEntity Entity, const FSceneSettingsComponent&)
        {
            Found = Found.IsValid() ? Found : Entity;
        });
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
    const TResult<TArray<FString>> Siblings = FFileSystem::ListFiles(FPath::GetDirectory(Directory));
    return Siblings.IsOk() && Siblings->ContainsByPredicate([](const FString& Sibling)
               {
                                      const FString Extension = FPath::GetExtension(Sibling);
                                      return Extension.Equals(FileExtension, ECaseSensitivity::Insensitive) || Extension.Equals(MPrefabLibrary::FileExtension, ECaseSensitivity::Insensitive); });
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
    const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>();
    if (Link == nullptr || !Link->Path.IsEmpty() || Prefabs == nullptr)
    {
        return WriteEntity(Entity, Types);
    }

    // An instance's root: the prefab in the header, what differs from the prefab's root, then what it changed on its other entities
    return FSceneText::WriteHeader(Entity, Link->Prefab.ToString()) + FSceneText::WriteComponents(Entity, Prefabs->FindPath(Link->Prefab, ""), Types, "Components") + FSceneText::WriteOverrides(Entity, Link->Prefab, Types, *Prefabs);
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
        if (!Source.Has<FGeneratedComponent>())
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
            return Copy.GetError();
        }
        Made.Add(*Copy);
    }

    // Then the values: each entity gets exactly its source's parts, with references among the copies pointing at the copies
    for (int32 Index = 0; Index < Made.Num(); ++Index)
    {
        Made[Index].SetFolder(Sources[Index].GetFolder());
        for (const MEntity Member : Members[Index])
        {
            const FEntityId* const NewId = Ids.Find(Member.GetId());
            const MEntity Target = NewId != nullptr ? Into.FindById(*NewId) : Made[Index];
            if (Target.IsValid())
            {
                CopyValues(Member, Target, Types, Ids);
            }
        }
    }

    // Last the parents among the copies
    for (int32 Index = 0; Index < Made.Num(); ++Index)
    {
        const MEntity Parent = Sources[Index].GetParent();
        const FEntityId* const NewParent = Parent.IsValid() ? Ids.Find(Parent.GetId()) : nullptr;
        if (NewParent != nullptr)
        {
            (void)Made[Index].SetParent(Into.FindById(*NewParent));
        }
    }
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
    const FPrefabLinkComponent* const Link = Source.Find<FPrefabLinkComponent>();
    if (Link != nullptr && Link->Path.IsEmpty() && Prefabs != nullptr)
    {
        const TResult<MEntity> Instance = Prefabs->Instantiate(Into, Link->Prefab, MEntity(), NewId);
        if (Instance.IsError())
        {
            return Instance.GetError();
        }
        OutMembers = MPrefabLibrary::GetInstanceEntities(Source);
        for (const MEntity Member : OutMembers)
        {
            Ids.Add(Member.GetId(), MPrefabLibrary::GetInstanceId(NewId, Member.Get<FPrefabLinkComponent>().Path));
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

void FScene::CopyValues(MEntity From, MEntity To, const MComponentRegistry& Types, const TMap<FEntityId, FEntityId>& Ids)
{
    TArray<FString> Keys;
    for (const FComponentPart& Part : Types.GetParts(From))
    {
        Keys.Add(Part.Key);
    }
    Types.SetParts(To, Keys);
    Types.CopyParts(From, To, Ids);
    To.Edit<FNameComponent>().Name = FString(From.GetName());
    To.SetActive(From.IsActiveSelf());
    MComponentRegistry::Validate(To);
}

TResult<TArray<MEntity>> FScene::ReadObjectsAsNew(MWorld& World, const MComponentRegistry& Types, TArrayView<const FString> Objects, MPrefabLibrary* Prefabs)
{
    // Each object's parent is kept aside, and the objects are read without one in a world of their own
    TArray<FString> Texts;
    TArray<TOptional<FEntityId>> Parents;
    for (const FString& Object : Objects)
    {
        Parents.Add(FSceneText::ReadParent(Object));
        Texts.Add(FSceneText::RemoveParent(Object));
    }
    const TUniquePtr<MWorld> Scratch = MWorld::Create();
    const TResult<TArray<MEntity>> Read = ReadObjects(*Scratch, Types, Texts, Prefabs);
    if (Read.IsError())
    {
        return Read.GetError();
    }

    // Copied in with new ids; a parent among the objects is the copy, any other one already in World
    TMap<FEntityId, FEntityId> Ids;
    const TResult<TArray<MEntity>> Copies = CopyObjects(*Read, World, Types, Prefabs, &Ids);
    if (Copies.IsError())
    {
        return Copies.GetError();
    }
    for (int32 Index = 0; Index < Copies->Num(); ++Index)
    {
        if (!Parents[Index].IsSet())
        {
            continue;
        }
        const FEntityId* const Copied = Ids.Find(Parents[Index].GetValue());
        const MEntity Parent = World.FindById(Copied != nullptr ? *Copied : Parents[Index].GetValue());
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
    TArray<MEntity> Entities;
    TArray<FString> Parents;
    for (const FString& Object : Objects)
    {
        FString Parent;
        const TResult<MEntity> Entity = FSceneText::ReadObject(World, Types, Object, Prefabs, Parent);
        if (Entity.IsError())
        {
            return Entity.GetError();
        }
        Entities.Add(*Entity);
        Parents.Add(MoveTemp(Parent));
    }
    for (int32 Index = 0; Index < Entities.Num(); ++Index)
    {
        if (Parents[Index].IsEmpty())
        {
            continue;
        }
        const TOptional<FEntityId> ParentId = FEntityId::Parse(Parents[Index]);
        const MEntity Parent = ParentId.IsSet() ? World.FindById(ParentId.GetValue()) : MEntity();
        if (!Parent.IsValid() || !Entities[Index].SetParent(Parent))
        {
            FLog::Warning(LogScene, "'{}' names a parent, {}, that is not in the scene. It stays without one.", Entities[Index].GetName(), Parents[Index]);
        }
    }
    World.RefreshTransforms();
    return Entities;
}

TResult<TArray<FString>> FScene::ReadObjectFiles(FStringView SceneFile)
{
    if (!FFileSystem::IsFile(SceneFile))
    {
        return MakeError("There is no scene file '{}'.", SceneFile);
    }
    TArray<FString> Texts;
    const FString Directory = GetObjectsDirectory(SceneFile);
    if (!FFileSystem::IsDirectory(Directory))
    {
        return Texts;
    }
    TResult<TArray<FString>> Files = FFileSystem::ListFiles(Directory);
    if (Files.IsError())
    {
        return Files.GetError();
    }
    Files->Sort();
    for (const FString& File : *Files)
    {
        if (!FPath::GetExtension(File).Equals(ObjectExtension, ECaseSensitivity::Insensitive))
        {
            continue;
        }
        TResult<FString> Text = FFileSystem::ReadTextFile(File);
        if (Text.IsError())
        {
            return Text.GetError();
        }
        Texts.Add(MoveTemp(*Text));
    }
    return Texts;
}

TResult<int32> FScene::Load(MWorld& World, const MComponentRegistry& Types, FStringView SceneFile, MPrefabLibrary* Prefabs)
{
    const TResult<TArray<FString>> Texts = ReadObjectFiles(SceneFile);
    if (Texts.IsError())
    {
        return Texts.GetError();
    }
    const TResult<TArray<MEntity>> Entities = ReadObjects(World, Types, *Texts, Prefabs);
    if (Entities.IsError())
    {
        return MakeError("The scene '{}' cannot load: {}", FPath::GetBaseFileName(SceneFile), Entities.GetError().Message);
    }
    return Entities->Num();
}
