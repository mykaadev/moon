#include "Prefabs/MPrefabLibrary.h"

#include "Assets/Library/FAssetFile.h"
#include "Assets/MAssetRegistry.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "Scenes/Library/FScene.h"
#include "Scenes/Library/FSceneText.h"
#include "World/FWorldAssetTypes.h"
#include "World/MSession.h"

void MPrefabLibrary::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::BeforeRender;
    Types.RegisterSubsystem<MPrefabLibrary>(MoveTemp(Type));
}

void MPrefabLibrary::Initialize(MSession& Session)
{
    Assets = &Session.GetSubsystem<const MAssetRegistry>();
    Types = &Session.GetSubsystem<const MComponentRegistry>();
    Jobs = Session.FindSubsystem<MJobSystem>();
}

FString MPrefabLibrary::MakePrefabFileText()
{
    return FString::Format("[Prefab]\nFormat = {}\n", FileFormat);
}

TResult<FString> MPrefabLibrary::GetFile(FAssetId Prefab) const
{
    const FAssetEntry* const Entry = Assets->FindAsset(Prefab);
    if (Entry == nullptr)
    {
        return MakeError("No asset has the id {}.", Prefab.ToString());
    }
    if (Entry->Type != FWorldAssetTypes::Prefab && Entry->Type != FWorldAssetTypes::Scene)
    {
        return MakeError("'{}' is neither a prefab nor a scene.", Entry->File);
    }
    return Entry->File;
}

TResult<FString> MPrefabLibrary::GetEntitiesDirectory(FAssetId Prefab) const
{
    ENGINE_RETURN_IF_ERROR(GetFile(Prefab));
    return FScene::GetEntitiesDirectory(*Assets, *Assets->FindAsset(Prefab));
}

bool MPrefabLibrary::IsScene(FAssetId Prefab) const
{
    const FAssetEntry* const Entry = Assets->FindAsset(Prefab);
    return Entry != nullptr && Entry->Type == FWorldAssetTypes::Scene;
}

FString MPrefabLibrary::MakePath(MEntity Entity, FEntityId PrefabRoot)
{
    // The root is empty; an entity of a nested instance is that instance's root, then its path there
    if (Entity.GetId() == PrefabRoot)
    {
        return FString();
    }
    const FPrefabLinkComponent* const Link = Entity.FindComponent<FPrefabLinkComponent>();
    if (Link == nullptr)
    {
        return Entity.GetId().ToString();
    }
    if (Link->Root == PrefabRoot)
    {
        return Link->Path;
    }
    return Link->Path.IsEmpty() ? Link->Root.ToString() : FString::Format("{}_{}", Link->Root.ToString(), Link->Path);
}

FEntityId MPrefabLibrary::GetInstanceId(FEntityId RootId, FStringView Path)
{
    return Path.IsEmpty() ? RootId : FEntityId::Derive(RootId, Path);
}

void MPrefabLibrary::ReadAhead(TArrayView<const FString> Objects)
{
    if (Jobs == nullptr)
    {
        return;
    }

    // Each entity is a small file, so many small prefabs take as long as a large one unless they are read together
    TArray<FAssetId> Found;
    TSet<FAssetId> Seen;
    const auto FindNew = [this, &Found, &Seen](TArrayView<const FString> Texts)
    {
        for (const FString& Text : Texts)
        {
            const FAssetId Prefab = FSceneText::GetPrefab(Text);
            if (Prefab.IsValid() && !Seen.Contains(Prefab) && !Loaded.Contains(Prefab) && !Ahead.Contains(Prefab) && !Loading.Contains(Prefab))
            {
                Seen.Add(Prefab);
                Found.Add(Prefab);
            }
        }
    };
    FindNew(Objects);
    for (int32 First = 0; First < Found.Num();)
    {
        // The texts just read name the prefabs of the next round
        TArray<TArray<FString>> Texts;
        Texts.SetNum(Found.Num() - First);
        const auto ReadBatch = [this, First, &Found, &Texts](int32 Begin, int32 End, int32)
        {
            for (int32 Index = Begin; Index < End; ++Index)
            {
                const TResult<FString> Folder = GetEntitiesDirectory(Found[First + Index]);
                if (Folder.IsError())
                {
                    continue;
                }
                if (TResult<TArray<FString>> Read = FScene::ReadObjectTexts(*Folder, Jobs); Read.IsOk())
                {
                    Texts[Index] = Read.StealValue();
                }
            }
        };
        Jobs->WaitOwn(Jobs->Start(Texts.Num(), 1, ReadBatch));
        for (TArray<FString>& Read : Texts)
        {
            // A prefab without texts, or with a file that cannot be read, is left to Load, which says why
            FindNew(Read);
            if (!Read.IsEmpty())
            {
                Ahead.Add(Found[First], MoveTemp(Read));
            }
            ++First;
        }
    }
}

TResult<void> MPrefabLibrary::Read(FAssetId Prefab, FLoadedPrefab& Into)
{
    const TResult<FString> File = GetFile(Prefab);
    ENGINE_RETURN_IF_ERROR(File);
    const TResult<FString> EntityFolder = GetEntitiesDirectory(Prefab);
    ENGINE_RETURN_IF_ERROR(EntityFolder);
    TArray<FString>* const Known = Ahead.Find(Prefab);
    const TResult<TArray<FString>> Texts = Known != nullptr ? TResult<TArray<FString>>(MoveTemp(*Known)) : FScene::ReadObjectTexts(*EntityFolder, Jobs);
    ENGINE_RETURN_IF_ERROR(Texts);
    Ahead.Remove(Prefab);

    // The objects, with the instances among them made through this library
    Loading.Add(Prefab);
    const TResult<TArray<MEntity>> Entities = FScene::ReadObjects(*Into.World, *Types, *Texts, this);
    Loading.Remove(Prefab);
    if (Entities.IsError())
    {
        return MakeError("'{}' cannot be read: {}", FPath::GetBaseFileName(*File), Entities.GetError().Message);
    }

    // A prefab has one root. A scene gets a new one, named after it, and leaves its settings behind
    Into.bScene = IsScene(Prefab);
    const FString Name = FPath::GetBaseFileName(*File);
    const TResult<MEntity> Root = Into.bScene ? TResult<MEntity>(MakeSceneRoot(*Into.World, Name, *Entities)) : FindPrefabRoot(Name, *Entities);
    ENGINE_RETURN_IF_ERROR(Root);
    for (const MEntity Entity : Into.World->GetAuthoredEntities())
    {
        FPrefabMember Member;
        Member.Path = MakePath(Entity, Root->GetId());
        Member.Entity = Entity;
        Into.Members.Add(MoveTemp(Member));
    }
    Into.Members.Sort([](const FPrefabMember& A, const FPrefabMember& B)
    {
        return A.Path < B.Path;
    });
    Into.World->RefreshTransforms();
    return {};
}

MEntity MPrefabLibrary::MakeSceneRoot(MWorld& World, FStringView Name, TArrayView<const MEntity> Entities)
{
    if (const MEntity Settings = FScene::FindSettings(World); Settings.IsValid())
    {
        Settings.Destroy();
    }
    const MEntity Root = World.CreateEntity(Name);
    Root.SetId(FEntityId::New());
    Root.AddComponent<FTransformComponent>();
    for (const MEntity Entity : Entities)
    {
        if (Entity.IsValid() && !Entity.GetParent().IsValid())
        {
            Entity.SetFolder("");
            (void)Entity.SetParent(Root);
        }
    }
    return Root;
}

TResult<MEntity> MPrefabLibrary::FindPrefabRoot(FStringView Name, TArrayView<const MEntity> Entities)
{
    MEntity Root;
    for (const MEntity Entity : Entities)
    {
        if (Entity.GetParent().IsValid())
        {
            continue;
        }
        if (Root.IsValid())
        {
            return MakeError("'{}' has two roots, '{}' and '{}': a prefab has one.", Name, Root.GetName(), Entity.GetName());
        }
        Root = Entity;
    }
    if (!Root.IsValid())
    {
        return MakeError("'{}' has no objects.", Name);
    }
    return Root;
}

MPrefabLibrary::FLoadedPrefab* MPrefabLibrary::Load(FAssetId Prefab)
{
    if (FLoadedPrefab* const Found = Loaded.Find(Prefab))
    {
        return Found->Problem.IsEmpty() ? Found : nullptr;
    }
    if (!Prefab.IsValid() || Loading.Contains(Prefab))
    {
        return nullptr;
    }
    FLoadedPrefab Made;
    Made.World = MWorld::Create();
    if (const TResult<void> Done = Read(Prefab, Made); Done.IsError())
    {
        Made.Problem = Done.GetError().Message;
    }
    else
    {
        LastRead.Remove(Prefab);
    }
    FLoadedPrefab& Added = Loaded.Add(Prefab, MoveTemp(Made));
    return Added.Problem.IsEmpty() ? &Added : nullptr;
}

MPrefabLibrary::FLoadedPrefab* MPrefabLibrary::FindLastRead(FAssetId Prefab)
{
    FLoadedPrefab* const Found = Load(Prefab);
    return Found != nullptr ? Found : LastRead.Find(Prefab);
}

TOptional<FString> MPrefabLibrary::GetProblem(FAssetId Prefab)
{
    if (Loading.Contains(Prefab))
    {
        return FString::Format("The prefab {} holds an instance of itself.", Prefab.ToString());
    }
    if (Load(Prefab) != nullptr)
    {
        return {};
    }
    const FLoadedPrefab* const Found = Loaded.Find(Prefab);
    return Found != nullptr ? Found->Problem : FString::Format("No prefab has the id {}.", Prefab.ToString());
}

void MPrefabLibrary::Forget()
{
    for (auto& [Id, Prefab] : Loaded)
    {
        if (Prefab.Problem.IsEmpty())
        {
            LastRead.Add(Id, MoveTemp(Prefab));
        }
    }
    Loaded.Clear();
    Ahead.Clear();
    ++ForgetCount;
}

void MPrefabLibrary::OnFrame([[maybe_unused]] float DeltaTime)
{
    for (const FFileChange& Change : Assets->GetChangedFiles())
    {
        if (FScene::IsEntityFile(Change.Path) || FAssetFile::IsAssetPath(Change.Path))
        {
            if (OnFilesChanged)
            {
                OnFilesChanged();
            }
            else
            {
                Forget();
            }
            return;
        }
    }
}

MEntity MPrefabLibrary::FindPath(FAssetId Prefab, FStringView Path)
{
    const FLoadedPrefab* const Found = FindLastRead(Prefab);
    return Found != nullptr ? FindMember(Found->Members, Path) : MEntity();
}

MEntity MPrefabLibrary::FindMember(TArrayView<const FPrefabMember> Members, FStringView Path)
{
    // A binary search: the members are sorted by path
    const FString Wanted(Path);
    int32 Low = 0;
    int32 High = Members.Num();
    while (Low < High)
    {
        const int32 Middle = (Low + High) / 2;
        if (Members[Middle].Path < Wanted)
        {
            Low = Middle + 1;
        }
        else
        {
            High = Middle;
        }
    }
    return Low < Members.Num() && Members[Low].Path == Wanted ? Members[Low].Entity : MEntity();
}

TArray<FString> MPrefabLibrary::GetPaths(FAssetId Prefab)
{
    TArray<FString> Paths;
    if (const FLoadedPrefab* const Found = FindLastRead(Prefab))
    {
        for (const FPrefabMember& Member : Found->Members)
        {
            Paths.Add(Member.Path);
        }
    }
    return Paths;
}

TMap<FEntityId, FEntityId> MPrefabLibrary::GetInstanceIds(FAssetId Prefab, FEntityId RootId)
{
    const FLoadedPrefab* const Found = FindLastRead(Prefab);
    return Found != nullptr ? MakeInstanceIds(Found->Members, RootId) : TMap<FEntityId, FEntityId>();
}

TMap<FEntityId, FEntityId> MPrefabLibrary::MakeInstanceIds(TArrayView<const FPrefabMember> Members, FEntityId RootId)
{
    TMap<FEntityId, FEntityId> Ids;
    Ids.Reserve(Members.Num());
    for (const FPrefabMember& Member : Members)
    {
        Ids.Add(Member.Entity.GetId(), GetInstanceId(RootId, Member.Path));
    }
    return Ids;
}

bool MPrefabLibrary::HasInnerReferences(FAssetId Prefab)
{
    FLoadedPrefab* const Found = FindLastRead(Prefab);
    if (Found == nullptr)
    {
        return false;
    }
    if (!Found->bInnerReferences.IsSet())
    {
        // Looked for at the first question, since a game that only makes instances never asks
        const TMap<FEntityId, FEntityId> Ids = MakeInstanceIds(Found->Members, FEntityId::New());
        Found->bInnerReferences = Found->Members.ContainsByPredicate([this, &Ids](const FPrefabMember& Member)
        {
            return Types->HasReferencesTo(Member.Entity, Ids);
        });
    }
    return Found->bInnerReferences.GetValue();
}

MWorld* MPrefabLibrary::GetWorld(FAssetId Prefab)
{
    FLoadedPrefab* const Found = Load(Prefab);
    return Found != nullptr ? Found->World.Get() : nullptr;
}

FString MPrefabLibrary::GetPathOf(FAssetId Prefab, MEntity Entity)
{
    const MEntity Root = FindPath(Prefab, "");
    return Root.IsValid() && Entity.IsValid() ? MakePath(Entity, Root.GetId()) : FString();
}

TResult<MEntity> MPrefabLibrary::Instantiate(MWorld& World, FAssetId Prefab, MEntity Parent, FEntityId RootId)
{
    const FLoadedPrefab* Found = Load(Prefab);
    if (Found == nullptr && !Loading.IsEmpty() && !Loading.Contains(Prefab))
    {
        // Nested in a prefab being read: keep the last-read version or the outer prefab loses entities
        Found = LastRead.Find(Prefab);
        if (Found != nullptr)
        {
            FLog::Warning(FScene::LogScene, "{} Prefabs that hold it keep the version read last.", GetProblem(Prefab).GetValue());
        }
    }
    if (Found == nullptr)
    {
        return MakeError("{}", GetProblem(Prefab).GetValue());
    }
    const FEntityId Id = RootId.IsValid() ? RootId : FEntityId::New();
    if (World.FindById(Id).IsValid())
    {
        return MakeError("An entity already has the id {}.", Id.ToString());
    }

    // Each entity of the prefab gets its id in the instance; references between them follow
    const TMap<FEntityId, FEntityId> Ids = MakeInstanceIds(Found->Members, Id);

    // Each entity knows its prefab, place and instance, and is copied with its values
    TArray<MEntity> Sources;
    TArray<MEntity> Made;
    for (const FPrefabMember& Member : Found->Members)
    {
        const MEntity Entity = World.CreateEntity(Member.Entity.GetName());
        Entity.SetId(*Ids.Find(Member.Entity.GetId()));
        FPrefabLinkComponent Link;
        Link.Prefab = Prefab;
        Link.Path = Member.Path;
        Link.Root = Id;
        Entity.AddComponent(MoveTemp(Link));
        FScene::CopyEntity(Member.Entity, Entity, *Types, Ids);
        Sources.Add(Member.Entity);
        Made.Add(Entity);
    }
    FScene::LinkParents(Sources, Made, World, Ids);

    // The root, first by its empty path, goes under Parent
    const MEntity Root = Made[0];
    if (Parent.IsValid())
    {
        (void)Root.SetParent(Parent);
    }
    return Root;
}

MEntity MPrefabLibrary::FindInstanceRoot(MEntity Entity)
{
    const FPrefabLinkComponent* const Link = Entity.FindComponent<FPrefabLinkComponent>();
    return Link != nullptr ? Entity.GetWorld()->FindById(Link->Root) : MEntity();
}

TArray<MEntity> MPrefabLibrary::FindInstanceEntities(MEntity Root)
{
    TArray<MEntity> Entities;
    const FPrefabLinkComponent* const Link = Root.FindComponent<FPrefabLinkComponent>();
    if (Link == nullptr)
    {
        return Entities;
    }
    Entities.Add(Root);
    const FLoadedPrefab* const Found = FindLastRead(Link->Prefab);
    if (Found == nullptr)
    {
        return Entities;
    }

    // Each by its id, which its path gives. One that is not there, or is Root, is left out
    for (const FPrefabMember& Member : Found->Members)
    {
        const MEntity Entity = Root.GetWorld()->FindById(GetInstanceId(Link->Root, Member.Path));
        if (Entity.IsValid() && Entity != Root && FindInstanceRoot(Entity) == Root)
        {
            Entities.Add(Entity);
        }
    }
    return Entities;
}

TArray<MEntity> MPrefabLibrary::GetInstanceEntities(MEntity Root)
{
    // The root, then the other entities of its instance, by path
    TArray<MEntity> Entities;
    const FPrefabLinkComponent* const Link = Root.FindComponent<FPrefabLinkComponent>();
    if (Link == nullptr)
    {
        return Entities;
    }
    const FEntityId RootId = Root.GetId();
    const auto AddMember = [&Entities, RootId](MEntity Entity, const FPrefabLinkComponent& EntityLink)
    {
        if (EntityLink.Root == RootId)
        {
            Entities.Add(Entity);
        }
    };
    Root.GetWorld()->Each<FPrefabLinkComponent>(AddMember);
    Entities.Sort([](MEntity A, MEntity B)
    {
        return A.GetComponent<FPrefabLinkComponent>().Path < B.GetComponent<FPrefabLinkComponent>().Path;
    });
    return Entities;
}

bool MPrefabLibrary::IsSavedAsObject(MEntity Entity)
{
    const FPrefabLinkComponent* const Link = Entity.FindComponent<FPrefabLinkComponent>();
    return Entity.GetId().IsValid() && (Link == nullptr || Link->Path.IsEmpty());
}
