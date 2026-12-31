#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Scenes/Libraries/LSceneTextLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

void SPrefabLibrarySubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::BeforeRender;
    Types.RegisterSubsystem<SPrefabLibrarySubsystem>(MoveTemp(Type));
}

void SPrefabLibrarySubsystem::Initialize(MSession& Session)
{
    Assets = &Session.GetSubsystem<const MAssetRegistry>();
    Types = &Session.GetSubsystem<const MComponentRegistry>();
    Jobs = Session.FindSubsystem<MJobSystem>();
}

FString SPrefabLibrarySubsystem::MakePrefabFileText()
{
    return FString::Format("[Prefab]\nFormat = {}\n", FileFormat);
}

TResult<FString> SPrefabLibrarySubsystem::GetFile(FAssetId Prefab) const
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

TResult<FString> SPrefabLibrarySubsystem::GetEntitiesDirectory(FAssetId Prefab) const
{
    ENGINE_RETURN_IF_ERROR(GetFile(Prefab));
    return LSceneLibrary::GetEntitiesDirectory(*Assets, *Assets->FindAsset(Prefab));
}

bool SPrefabLibrarySubsystem::IsScene(FAssetId Prefab) const
{
    const FAssetEntry* const Entry = Assets->FindAsset(Prefab);
    return Entry != nullptr && Entry->Type == FWorldAssetTypes::Scene;
}

FString SPrefabLibrarySubsystem::MakePath(FEntity Entity, FEntityId PrefabRoot)
{
    // The root is empty; an entity of a nested instance is that instance's root, then its path there
    if (Entity.GetId() == PrefabRoot)
    {
        return FString();
    }
    const CPrefabLinkComponent* const Link = Entity.FindComponent<CPrefabLinkComponent>();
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

FEntityId SPrefabLibrarySubsystem::GetInstanceId(FEntityId RootId, FStringView Path)
{
    return Path.IsEmpty() ? RootId : FEntityId::Derive(RootId, Path);
}

void SPrefabLibrarySubsystem::ReadAhead(TArrayView<const FString> Objects)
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
            const FAssetId Prefab = LSceneTextLibrary::GetPrefab(Text);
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
                if (TResult<TArray<FString>> Read = LSceneLibrary::ReadObjectTexts(*Folder, Jobs); Read.IsOk())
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

TResult<void> SPrefabLibrarySubsystem::Read(FAssetId Prefab, FLoadedPrefab& Into)
{
    const TResult<FString> File = GetFile(Prefab);
    ENGINE_RETURN_IF_ERROR(File);
    const TResult<FString> EntityFolder = GetEntitiesDirectory(Prefab);
    ENGINE_RETURN_IF_ERROR(EntityFolder);
    TArray<FString>* const Known = Ahead.Find(Prefab);
    const TResult<TArray<FString>> Texts = Known != nullptr ? TResult<TArray<FString>>(MoveTemp(*Known)) : LSceneLibrary::ReadObjectTexts(*EntityFolder, Jobs);
    ENGINE_RETURN_IF_ERROR(Texts);
    Ahead.Remove(Prefab);

    // The objects, with the instances among them made through this library
    Loading.Add(Prefab);
    const TResult<TArray<FEntity>> Entities = LSceneLibrary::ReadObjects(*Into.World, *Types, *Texts, this);
    Loading.Remove(Prefab);
    if (Entities.IsError())
    {
        return MakeError("'{}' cannot be read: {}", LPathLibrary::GetBaseFileName(*File), Entities.GetError().Message);
    }

    // A prefab has one root. A scene gets a new one, named after it, and leaves its settings behind
    Into.bScene = IsScene(Prefab);
    const FString Name = LPathLibrary::GetBaseFileName(*File);
    const TResult<FEntity> Root = Into.bScene ? TResult<FEntity>(MakeSceneRoot(*Into.World, Name, *Entities)) : FindPrefabRoot(Name, *Entities);
    ENGINE_RETURN_IF_ERROR(Root);
    for (const FEntity Entity : Into.World->GetAuthoredEntities())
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

FEntity SPrefabLibrarySubsystem::MakeSceneRoot(MWorld& World, FStringView Name, TArrayView<const FEntity> Entities)
{
    if (const FEntity Settings = LSceneLibrary::FindSettings(World); Settings.IsValid())
    {
        Settings.Destroy();
    }
    const FEntity Root = World.CreateEntity(Name);
    Root.SetId(FEntityId::New());
    Root.AddComponent<CTransformComponent>();
    for (const FEntity Entity : Entities)
    {
        if (Entity.IsValid() && !Entity.GetParent().IsValid())
        {
            Entity.SetFolder("");
            (void)Entity.SetParent(Root);
        }
    }
    return Root;
}

TResult<FEntity> SPrefabLibrarySubsystem::FindPrefabRoot(FStringView Name, TArrayView<const FEntity> Entities)
{
    FEntity Root;
    for (const FEntity Entity : Entities)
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

SPrefabLibrarySubsystem::FLoadedPrefab* SPrefabLibrarySubsystem::Load(FAssetId Prefab)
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

SPrefabLibrarySubsystem::FLoadedPrefab* SPrefabLibrarySubsystem::FindLastRead(FAssetId Prefab)
{
    FLoadedPrefab* const Found = Load(Prefab);
    return Found != nullptr ? Found : LastRead.Find(Prefab);
}

TOptional<FString> SPrefabLibrarySubsystem::GetProblem(FAssetId Prefab)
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

void SPrefabLibrarySubsystem::Forget()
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

void SPrefabLibrarySubsystem::OnFrame([[maybe_unused]] float DeltaTime)
{
    for (const FFileChange& Change : Assets->GetChangedFiles())
    {
        if (LSceneLibrary::IsEntityFile(Change.Path) || LAssetFileLibrary::IsAssetPath(Change.Path))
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

FEntity SPrefabLibrarySubsystem::FindPath(FAssetId Prefab, FStringView Path)
{
    const FLoadedPrefab* const Found = FindLastRead(Prefab);
    return Found != nullptr ? FindMember(Found->Members, Path) : FEntity();
}

FEntity SPrefabLibrarySubsystem::FindMember(TArrayView<const FPrefabMember> Members, FStringView Path)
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
    return Low < Members.Num() && Members[Low].Path == Wanted ? Members[Low].Entity : FEntity();
}

TArray<FString> SPrefabLibrarySubsystem::GetPaths(FAssetId Prefab)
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

TMap<FEntityId, FEntityId> SPrefabLibrarySubsystem::GetInstanceIds(FAssetId Prefab, FEntityId RootId)
{
    const FLoadedPrefab* const Found = FindLastRead(Prefab);
    return Found != nullptr ? MakeInstanceIds(Found->Members, RootId) : TMap<FEntityId, FEntityId>();
}

TMap<FEntityId, FEntityId> SPrefabLibrarySubsystem::MakeInstanceIds(TArrayView<const FPrefabMember> Members, FEntityId RootId)
{
    TMap<FEntityId, FEntityId> Ids;
    Ids.Reserve(Members.Num());
    for (const FPrefabMember& Member : Members)
    {
        Ids.Add(Member.Entity.GetId(), GetInstanceId(RootId, Member.Path));
    }
    return Ids;
}

bool SPrefabLibrarySubsystem::HasInnerReferences(FAssetId Prefab)
{
    FLoadedPrefab* const Found = FindLastRead(Prefab);
    return Found != nullptr && HasInnerReferences(*Found);
}

bool SPrefabLibrarySubsystem::HasInnerReferences(FLoadedPrefab& Prefab) const
{
    if (!Prefab.bInnerReferences.IsSet())
    {
        const TMap<FEntityId, FEntityId> Ids = MakeInstanceIds(Prefab.Members, FEntityId::New());
        Prefab.bInnerReferences = Prefab.Members.ContainsByPredicate([this, &Ids](const FPrefabMember& Member)
        {
            return Types->HasReferencesTo(Member.Entity, Ids);
        });
    }
    return Prefab.bInnerReferences.GetValue();
}

void SPrefabLibrarySubsystem::PlanCopies(FLoadedPrefab& Prefab) const
{
    for (const FPrefabMember& Member : Prefab.Members)
    {
        const FEntity Parent = Member.Entity.GetParent();
        FPrefabCopy& Copy = Prefab.Copies.Emplace();
        Copy.Source = Member.Entity;
        Copy.Parent = Prefab.Members.IndexOfByPredicate([Parent](const FPrefabMember& Each) { return Each.Entity == Parent; });
        Copy.Name = FString(Member.Entity.GetName());
        Copy.Folder = FString(Member.Entity.GetFolder());
        Copy.bActive = Member.Entity.IsActiveSelf();
        Copy.PartTypes = Types->GetPartTypes(Member.Entity);
    }
}

MWorld* SPrefabLibrarySubsystem::GetWorld(FAssetId Prefab)
{
    FLoadedPrefab* const Found = Load(Prefab);
    if (Found == nullptr)
    {
        return nullptr;
    }

    // Whoever takes the world may change it
    Found->Copies.Clear();
    Found->bInnerReferences.Reset();
    return Found->World.Get();
}

FString SPrefabLibrarySubsystem::GetPathOf(FAssetId Prefab, FEntity Entity)
{
    const FEntity Root = FindPath(Prefab, "");
    return Root.IsValid() && Entity.IsValid() ? MakePath(Entity, Root.GetId()) : FString();
}

TResult<FEntity> SPrefabLibrarySubsystem::Instantiate(MWorld& World, FAssetId Prefab, FEntity Parent, FEntityId RootId)
{
    FLoadedPrefab* Found = Load(Prefab);
    if (Found == nullptr && !Loading.IsEmpty() && !Loading.Contains(Prefab))
    {
        // Nested in a prefab being read: keep the last-read version or the outer prefab loses entities
        Found = LastRead.Find(Prefab);
        if (Found != nullptr)
        {
            LLogLibrary::Warning(LSceneLibrary::LogScene, "{} Prefabs that hold it keep the version read last.", GetProblem(Prefab).GetValue());
        }
    }
    if (Found == nullptr)
    {
        return MakeError("{}", GetProblem(Prefab).GetValue());
    }
    const FEntityId Id = RootId.IsValid() ? RootId : FEntityId::New();
    if (RootId.IsValid() && World.FindById(Id).IsValid())
    {
        return MakeError("An entity already has the id {}.", Id.ToString());
    }

    if (Found->Copies.IsEmpty())
    {
        PlanCopies(*Found);
    }

    // References between the entities follow to the instance, for the few prefabs that have some
    const bool bReferences = HasInnerReferences(*Found);
    const TMap<FEntityId, FEntityId> Ids = bReferences ? MakeInstanceIds(Found->Members, Id) : TMap<FEntityId, FEntityId>();

    // Each entity knows its prefab, place and instance, and is copied with its values
    TArray<FEntity> Made;
    Made.Reserve(Found->Copies.Num());
    for (int32 Index = 0; Index < Found->Copies.Num(); ++Index)
    {
        const FPrefabCopy& Copy = Found->Copies[Index];
        const FEntity Entity = World.CreateEntity(Copy.Name);
        CPrefabLinkComponent Link;
        Link.Prefab = Prefab;
        Link.Path = Found->Members[Index].Path;
        Link.Root = Id;
        Entity.SetId(GetInstanceId(Id, Link.Path));
        Entity.AddComponent(MoveTemp(Link));
        MComponentRegistry::AddCopies(Copy.PartTypes, Copy.Source, Entity, bReferences ? &Ids : nullptr);
        if (!Copy.Folder.IsEmpty())
        {
            Entity.SetFolder(Copy.Folder);
        }
        if (!Copy.bActive)
        {
            Entity.SetActive(false);
        }
        Made.Add(Entity);
    }
    for (int32 Index = 0; Index < Made.Num(); ++Index)
    {
        if (Found->Copies[Index].Parent != IndexNone)
        {
            (void)Made[Index].SetParent(Made[Found->Copies[Index].Parent]);
        }
    }

    // The root, first by its empty path, goes under Parent
    const FEntity Root = Made[0];
    if (Parent.IsValid())
    {
        (void)Root.SetParent(Parent);
    }
    return Root;
}

FEntity SPrefabLibrarySubsystem::FindInstanceRoot(FEntity Entity)
{
    const CPrefabLinkComponent* const Link = Entity.FindComponent<CPrefabLinkComponent>();
    return Link != nullptr ? Entity.GetWorld()->FindById(Link->Root) : FEntity();
}

TArray<FEntity> SPrefabLibrarySubsystem::FindInstanceEntities(FEntity Root)
{
    TArray<FEntity> Entities;
    const CPrefabLinkComponent* const Link = Root.FindComponent<CPrefabLinkComponent>();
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
        const FEntity Entity = Root.GetWorld()->FindById(GetInstanceId(Link->Root, Member.Path));
        if (Entity.IsValid() && Entity != Root && FindInstanceRoot(Entity) == Root)
        {
            Entities.Add(Entity);
        }
    }
    return Entities;
}

TArray<FEntity> SPrefabLibrarySubsystem::GetInstanceEntities(FEntity Root)
{
    // The root, then the other entities of its instance, by path
    TArray<FEntity> Entities;
    const CPrefabLinkComponent* const Link = Root.FindComponent<CPrefabLinkComponent>();
    if (Link == nullptr)
    {
        return Entities;
    }
    const FEntityId RootId = Root.GetId();
    const auto AddMember = [&Entities, RootId](FEntity Entity, const CPrefabLinkComponent& EntityLink)
    {
        if (EntityLink.Root == RootId)
        {
            Entities.Add(Entity);
        }
    };
    Root.GetWorld()->Each<CPrefabLinkComponent>(AddMember);
    Entities.Sort([](FEntity A, FEntity B)
    {
        return A.GetComponent<CPrefabLinkComponent>().Path < B.GetComponent<CPrefabLinkComponent>().Path;
    });
    return Entities;
}

bool SPrefabLibrarySubsystem::IsSavedAsObject(FEntity Entity)
{
    const CPrefabLinkComponent* const Link = Entity.FindComponent<CPrefabLinkComponent>();
    return Entity.GetId().IsValid() && (Link == nullptr || Link->Path.IsEmpty());
}
