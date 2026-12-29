#include "World/Scenes/Libraries/LSceneLibrary.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CUnreadObjectComponent.h"
#include "World/Prefabs/Objects/MPrefabValues.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneTextLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

FEntity LSceneLibrary::FindSettings(MWorld& World)
{
    FEntity Found;
    const auto KeepFirst = [&Found](FEntity Entity, const CSceneSettingsComponent&)
    {
        Found = Found.IsValid() ? Found : Entity;
    };
    World.Each<CSceneSettingsComponent>(KeepFirst);
    return Found;
}

FVector LSceneLibrary::GetGravity(MWorld& World)
{
    const CSceneSettingsComponent* const Scene = FindSettings(World).FindComponent<CSceneSettingsComponent>();
    return Scene != nullptr ? Scene->Gravity : CSceneSettingsComponent().Gravity;
}

bool LSceneLibrary::HoldsObjects(FName Type)
{
    return Type == FWorldAssetTypes::Scene || Type == FWorldAssetTypes::Prefab;
}

FString LSceneLibrary::MakeSceneFileText()
{
    return FString::Format("[Scene]\nFormat = {}\n", FileFormat);
}

FString LSceneLibrary::GetEntitiesDirectory(FStringView ContentRoot, const FAssetId& Id)
{
    return LPathLibrary::Combine(LPathLibrary::Combine(ContentRoot, Id.ToString()), EntitiesFolder);
}

FString LSceneLibrary::GetEntitiesDirectory(const MAssetRegistry& Assets, const FAssetEntry& Entry)
{
    return GetEntitiesDirectory(Assets.GetContentRoot(Entry), Entry.Id);
}

FString LSceneLibrary::GetEntityFile(FStringView Directory, FEntityId Id)
{
    return LPathLibrary::Combine(Directory, FString::Format("{}.{}", Id.ToString(), EntityExtension));
}

bool LSceneLibrary::IsEntityFile(FStringView Path)
{
    return LPathLibrary::GetExtension(Path).Equals(EntityExtension, ECaseSensitivity::Insensitive);
}

FAssetId LSceneLibrary::GetOwner(FStringView Path)
{
    // Content/<scene id>/__Entities__/<entity id>.entity
    const FString Entities = LPathLibrary::GetDirectory(LPathLibrary::Normalize(Path));
    if (!IsEntityFile(Path) || LPathLibrary::GetFileName(Entities) != EntitiesFolder)
    {
        return FAssetId();
    }
    return FAssetId::Parse(LPathLibrary::GetFileName(LPathLibrary::GetDirectory(Entities))).Get(FAssetId());
}

FString LSceneLibrary::Tidy(FStringView Object)
{
    FString Text = FString(Object).Replace("\r\n", "\n");
    while (Text.EndsWith("\n") || Text.EndsWith(" "))
    {
        Text = Text.LeftChop(1);
    }
    return Text.IsEmpty() ? Text : Text + "\n";
}

FString LSceneLibrary::GetObjectId(FStringView Object)
{
    // The id is the first Id line after [Object]
    return LSceneTextLibrary::FindQuoted(Object, "\nId = \"");
}

TResult<FAssetId> LSceneLibrary::CreateFile(FStringView Path, FName Type, FStringView ContentRoot, TArrayView<const FString> Objects, FAssetId Id)
{
    FAssetMeta Meta;
    Meta.Id = Id.IsValid() ? Id : FAssetId::New();
    Meta.Type = FString(Type.GetText());
    const FString Head = Type == FWorldAssetTypes::Prefab ? SPrefabLibrarySubsystem::MakePrefabFileText() : MakeSceneFileText();
    ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::CreateDirectories(LPathLibrary::GetDirectory(Path)));
    ENGINE_RETURN_IF_ERROR(WriteObjects(GetEntitiesDirectory(ContentRoot, Meta.Id), Objects));
    ENGINE_RETURN_IF_ERROR(LAssetFileLibrary::Save(Path, Meta, Head));
    return Meta.Id;
}

TResult<void> LSceneLibrary::WriteObjects(FStringView Directory, TArrayView<const FString> Objects)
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
        const FString File = LPathLibrary::Normalize(GetEntityFile(Directory, *Id));
        ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::WriteTextFile(File, Tidy(Object)));
        Written.Add(File);
    }
    const TResult<TArray<FString>> Files = FindEntityFiles(Directory);
    ENGINE_RETURN_IF_ERROR(Files);
    for (const FString& File : *Files)
    {
        if (!Written.Contains(LPathLibrary::Normalize(File)))
        {
            ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::DeleteFile(File));
        }
    }
    return {};
}

FString LSceneLibrary::WriteEntity(FEntity Entity, const MComponentRegistry& Types)
{
    return LSceneTextLibrary::WriteHeader(Entity, "") + LSceneTextLibrary::WriteComponents(Entity, FEntity(), Types, "Components");
}

FString LSceneLibrary::WriteObject(FEntity Entity, const MComponentRegistry& Types, SPrefabLibrarySubsystem* Prefabs)
{
    const CPrefabLinkComponent* const Link = Entity.FindComponent<CPrefabLinkComponent>();
    if (Link == nullptr || !Link->Path.IsEmpty() || Prefabs == nullptr)
    {
        return WriteEntity(Entity, Types);
    }

    // An instance read without its prefab has nothing to compare with
    const FString Header = LSceneTextLibrary::WriteHeader(Entity, Link->Prefab.ToString());
    const CUnreadObjectComponent* const Unread = Entity.FindComponent<CUnreadObjectComponent>();
    if (Unread != nullptr && Unread->bPrefabMissing)
    {
        return Header + LSceneTextLibrary::WriteUnreadInstance(Entity, *Unread, Types);
    }

    // An instance root: the prefab in the header, then its differences from the prefab
    MPrefabValues Values(*Prefabs, Types);
    return Header + LSceneTextLibrary::WriteComponents(Entity, Values.Find(*Link), Types, "Components") + LSceneTextLibrary::WriteOverrides(Entity, Types, *Prefabs, Values)
        + (Unread != nullptr ? LSceneTextLibrary::WriteUnreadOverrides(Entity, *Unread) : FString());
}

TArray<FEntity> LSceneLibrary::GetObjectEntities(MWorld& World)
{
    TArray<FEntity> Entities;
    for (const FEntity Entity : World.GetAuthoredEntities())
    {
        if (SPrefabLibrarySubsystem::IsSavedAsObject(Entity))
        {
            Entities.Add(Entity);
        }
    }
    return Entities;
}

TResult<TArray<FEntity>> LSceneLibrary::CopyObjects(TArrayView<const FEntity> AllSources, MWorld& Into, const MComponentRegistry& Types, SPrefabLibrarySubsystem* Prefabs, TMap<FEntityId, FEntityId>* OutIds)
{
    // Generated entities are left out: what made them makes them again
    TArray<FEntity> Sources;
    for (const FEntity Source : AllSources)
    {
        if (!Source.HasComponent<CGeneratedComponent>())
        {
            Sources.Add(Source);
        }
    }

    // First each copy with its new id: an instance's root makes its whole instance
    TMap<FEntityId, FEntityId> Ids;
    TArray<FEntity> Made;
    TArray<TArray<FEntity>> Members;
    for (const FEntity Source : Sources)
    {
        const TResult<FEntity> Copy = MakeCopy(Source, Into, Prefabs, Ids, Members.Emplace());
        if (Copy.IsError())
        {
            // The caller knows none of the copies made so far, so they go again
            for (const FEntity Entity : Made)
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
        for (const FEntity Member : Members[Index])
        {
            const FEntityId* const NewId = Ids.Find(Member.GetId());
            const FEntity Target = NewId != nullptr ? Into.FindById(*NewId) : Made[Index];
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

TResult<FEntity> LSceneLibrary::MakeCopy(FEntity Source, MWorld& Into, SPrefabLibrarySubsystem* Prefabs, TMap<FEntityId, FEntityId>& Ids, TArray<FEntity>& OutMembers)
{
    // An instance's root makes its whole instance, each entity with the id its path gives
    const FEntityId NewId = FEntityId::New();
    const CPrefabLinkComponent* const Link = Source.FindComponent<CPrefabLinkComponent>();
    if (Link != nullptr && Link->Path.IsEmpty() && Prefabs != nullptr)
    {
        const TResult<FEntity> Instance = Prefabs->Instantiate(Into, Link->Prefab, FEntity(), NewId);
        ENGINE_RETURN_IF_ERROR(Instance);
        OutMembers = Prefabs->FindInstanceEntities(Source);
        for (const FEntity Member : OutMembers)
        {
            Ids.Add(Member.GetId(), SPrefabLibrarySubsystem::GetInstanceId(NewId, Member.GetComponent<CPrefabLinkComponent>().Path));
        }
        if (const CUnreadObjectComponent* const Unread = Source.FindComponent<CUnreadObjectComponent>(); Unread != nullptr && !Unread->Object.IsEmpty())
        {
            Instance->FindOrAddComponent<CUnreadObjectComponent>().Object = Unread->Object;
        }
        return *Instance;
    }
    const FEntity Copy = Into.CreateEntity(Source.GetName());
    Copy.SetId(NewId);
    if (Source.GetId().IsValid())
    {
        Ids.Add(Source.GetId(), NewId);
    }
    OutMembers = {Source};
    return Copy;
}

void LSceneLibrary::CopyEntity(FEntity From, FEntity To, const MComponentRegistry& Types, const TMap<FEntityId, FEntityId>& Ids)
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

void LSceneLibrary::LinkParents(TArrayView<const FEntity> Sources, TArrayView<const FEntity> Copies, MWorld& World, const TMap<FEntityId, FEntityId>& Ids)
{
    for (int32 Index = 0; Index < Copies.Num(); ++Index)
    {
        const FEntity Parent = Sources[Index].GetParent();
        const FEntityId* const NewParent = Parent.IsValid() ? Ids.Find(Parent.GetId()) : nullptr;
        if (NewParent != nullptr)
        {
            (void)Copies[Index].SetParent(World.FindById(*NewParent));
        }
    }
}

TResult<TArray<FEntity>> LSceneLibrary::ReadObjectsAsNew(MWorld& World, const MComponentRegistry& Types, TArrayView<const FString> Objects, SPrefabLibrarySubsystem* Prefabs)
{
    // The objects are read without their parents in a world of their own
    TArray<FString> Parents;
    const TUniquePtr<MWorld> Scratch = MWorld::Create();
    const TResult<TArray<FEntity>> Read = ReadEntities(*Scratch, Types, Objects, Prefabs, Parents);
    ENGINE_RETURN_IF_ERROR(Read);

    // Copied in with new ids; a parent among the objects is the copy, any other one already in World
    TMap<FEntityId, FEntityId> Ids;
    const TResult<TArray<FEntity>> Copies = CopyObjects(*Read, World, Types, Prefabs, &Ids);
    ENGINE_RETURN_IF_ERROR(Copies);
    for (int32 Index = 0; Index < Copies->Num(); ++Index)
    {
        const TOptional<FEntityId> ParentId = FEntityId::Parse(Parents[Index]);
        if (!ParentId.IsSet())
        {
            continue;
        }
        const FEntityId* const Copied = Ids.Find(ParentId.GetValue());
        const FEntity Parent = World.FindById(Copied != nullptr ? *Copied : ParentId.GetValue());
        if (Parent.IsValid())
        {
            (void)(*Copies)[Index].SetParent(Parent);
        }
    }
    World.RefreshTransforms();
    return Copies;
}

TResult<TArray<FEntity>> LSceneLibrary::ReadObjects(MWorld& World, const MComponentRegistry& Types, TArrayView<const FString> Objects, SPrefabLibrarySubsystem* Prefabs)
{
    // First the entities with their components, then the parents, which may come later
    TArray<FString> Parents;
    const TResult<TArray<FEntity>> Entities = ReadEntities(World, Types, Objects, Prefabs, Parents);
    ENGINE_RETURN_IF_ERROR(Entities);
    for (int32 Index = 0; Index < Entities->Num(); ++Index)
    {
        if (Parents[Index].IsEmpty())
        {
            continue;
        }
        const FEntity Entity = (*Entities)[Index];
        const TOptional<FEntityId> ParentId = FEntityId::Parse(Parents[Index]);
        const FEntity Parent = ParentId.IsSet() ? World.FindById(ParentId.GetValue()) : FEntity();
        if (!Parent.IsValid() || !Entity.SetParent(Parent))
        {
            LLogLibrary::Warning(LogScene, "'{}' names a parent, {}, that is not in the scene. It stays without one here; saving the scene keeps the parent's id.", Entity.GetName(), Parents[Index]);
            if (!Parent.IsValid())
            {
                Entity.FindOrAddComponent<CUnreadObjectComponent>().Parent = ParentId.Get(FEntityId());
            }
        }
    }
    World.RefreshTransforms();
    return Entities;
}

TResult<TArray<FEntity>> LSceneLibrary::ReadEntities(MWorld& World, const MComponentRegistry& Types, TArrayView<const FString> Objects, SPrefabLibrarySubsystem* Prefabs, TArray<FString>& OutParents)
{
    if (Prefabs != nullptr)
    {
        Prefabs->ReadAhead(Objects);
    }
    TArray<FEntity> Entities;
    for (const FString& Object : Objects)
    {
        FString Parent;
        const TResult<FEntity> Entity = LSceneTextLibrary::ReadObject(World, Types, Object, Prefabs, Parent);
        ENGINE_RETURN_IF_ERROR(Entity);
        Entities.Add(*Entity);
        OutParents.Add(MoveTemp(Parent));
    }
    return Entities;
}

TResult<TArray<FString>> LSceneLibrary::FindEntityFiles(FStringView Directory)
{
    // A scene without entities has no folder
    if (!LFileSystemLibrary::IsDirectory(Directory))
    {
        return TArray<FString>();
    }
    TResult<TArray<FString>> Files = LFileSystemLibrary::ListFiles(Directory);
    ENGINE_RETURN_IF_ERROR(Files);
    Files->RemoveAll([](const FString& File)
    {
        return !IsEntityFile(File);
    });
    return Files;
}

TResult<TArray<FString>> LSceneLibrary::ReadObjectTexts(FStringView Directory, MJobSystem* Jobs)
{
    const TResult<TArray<FString>> Files = FindEntityFiles(Directory);
    ENGINE_RETURN_IF_ERROR(Files);
    TArray<FString> Objects;
    for (TResult<FString>& Text : LFileSystemLibrary::ReadTextFiles(*Files, Jobs))
    {
        ENGINE_RETURN_IF_ERROR(Text);
        Objects.Add(Text.StealValue());
    }
    return Objects;
}

TResult<int32> LSceneLibrary::Load(MWorld& World, const MComponentRegistry& Types, FStringView Directory, SPrefabLibrarySubsystem* Prefabs, MJobSystem* Jobs)
{
    const TResult<TArray<FString>> Texts = ReadObjectTexts(Directory, Jobs);
    ENGINE_RETURN_IF_ERROR(Texts);
    const TResult<TArray<FEntity>> Entities = ReadObjects(World, Types, *Texts, Prefabs);
    if (Entities.IsError())
    {
        return MakeError("The scene cannot load: {}", Entities.GetError().Message);
    }
    return Entities->Num();
}
