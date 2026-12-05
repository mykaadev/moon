#include "Commands/Library/FPrefabCommands.h"

#include "Commands/Library/FAssetCommands.h"
#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/Library/FAssetTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Reflection/Library/FPropertyText.h"
#include "Transactions/MTransactions.h"
#include "Components/MComponentRegistry.h"
#include "Components/Data/Components.h"
#include "Scenes/Library/FScene.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Commands/Library/FWorldCommands.h"

// The command functions, which share the context
class FPrefabCommandRunner final
{
public: // Functions
    explicit FPrefabCommandRunner(MCommands* InCommands, const FPrefabCommandContext& InContext)
        : Commands(InCommands), Context(InContext)
    {
    }

    /** True while the world may change */
    [[nodiscard]] bool CanEdit() const { return !Context.CanEdit || Context.CanEdit(); }

    /** The world */
    [[nodiscard]] MWorld& GetWorld() const { return Commands->GetTransactions().GetWorld(); }

    /** The undo history */
    [[nodiscard]] MTransactions& GetTransactions() const { return Commands->GetTransactions(); }

    /** The entity that the input Input names */
    [[nodiscard]] TResult<MEntity> GetEntity(const MCommandArguments& Arguments, FStringView Input = "entity") const
    {
        const FString* const Reference = Arguments.Find(Input);
        if (Reference == nullptr)
        {
            return MakeError("Name the entity with --{}.", Input);
        }
        return FWorldCommands::FindEntity(GetWorld(), *Reference);
    }

    /** Root, then every authored entity under it */
    [[nodiscard]] TArray<MEntity> GetHierarchy(MEntity Root) const
    {
        TArray<MEntity> Entities{Root};
        for (const MEntity Entity : GetWorld().GetAuthoredEntities())
        {
            for (MEntity Parent = Entity.GetParent(); Parent.IsValid() && Entity != Root; Parent = Parent.GetParent())
            {
                if (Parent == Root)
                {
                    Entities.Add(Entity);
                    break;
                }
            }
        }
        return Entities;
    }

    /** True for the transform, which an instance's root keeps as its own */
    [[nodiscard]] static bool IsTransform(const FComponentType& Type) { return Type.Struct == &FReflection::GetStruct<FTransformComponent>(); }

    /** The ids of Prefab's entities in its own world, and those of the same entities in the instance whose root has the id RootId, in the same order */
    void GetIds(FAssetId Prefab, FEntityId RootId, TArray<FString>& PrefabIds, TArray<FString>& InstanceIds) const
    {
        for (const FString& Path : Context.Prefabs->GetPaths(Prefab))
        {
            PrefabIds.Add(Context.Prefabs->FindPath(Prefab, Path).GetId().ToString());
            InstanceIds.Add(MPrefabLibrary::GetInstanceId(RootId, Path).ToString());
        }
    }

    /**
     * Copies each component of From into To, as text, so that an entity reference to an id in
     * FromIds names the id at the same place in ToIds; a root keeps its own transform. A
     * component that To lacks is added when bAddMissing
     */
    void CopyComponents(MEntity From, MEntity To, bool bKeepTransform, bool bAddMissing, const TArray<FString>& FromIds, const TArray<FString>& ToIds) const
    {
        for (const FComponentPart& Source : Context.Types->GetParts(From))
        {
            const FComponentType& Type = *Source.Type;
            if (Type.Struct == &FReflection::GetStruct<FNameComponent>() || (bKeepTransform && IsTransform(Type)))
            {
                continue;
            }
            const TOptional<FComponentPart> Own = bAddMissing ? Context.Types->FindOrAddPart(To, Source.Key) : Context.Types->FindPart(To, Source.Key);
            if (!Own.IsSet())
            {
                continue;
            }
            for (const FPropertyInfo& Property : Type.Struct->Properties)
            {
                FReflection::ResetToDefault(*Type.Struct, Property, Own->Object);
            }
            FString Text = FPropertyText::Write(*Type.Struct, Source.Object);
            for (int32 Index = 0; Index < FromIds.Num(); ++Index)
            {
                Text = Text.Replace(FromIds[Index], ToIds[Index]);
            }
            (void)FPropertyText::Read(*Type.Struct, Own->Object, Text);
        }
        To.MarkChanged();
        MComponentRegistry::Validate(To);
    }

    /** What the instance whose root is Root holds differently from its prefab */
    [[nodiscard]] TArray<FPrefabOverride> ListOverrides(MEntity Root) const
    {
        TArray<FPrefabOverride> Overrides;
        const FPrefabLinkComponent* const RootLink = Root.Find<FPrefabLinkComponent>();
        if (RootLink == nullptr)
        {
            return Overrides;
        }

        // The prefab's references between its entities name the instance's entities, so they compare equal
        TArray<FString> PrefabIds;
        TArray<FString> InstanceIds;
        GetIds(RootLink->Prefab, Root.GetId(), PrefabIds, InstanceIds);
        const auto ToInstance = [&PrefabIds, &InstanceIds](FString Text)
        {
            for (int32 Index = 0; Index < PrefabIds.Num(); ++Index)
            {
                Text = Text.Replace(PrefabIds[Index], InstanceIds[Index]);
            }
            return Text;
        };
        for (const MEntity Member : MPrefabLibrary::GetInstanceEntities(Root))
        {
            const FString& Path = Member.Get<FPrefabLinkComponent>().Path;
            const MEntity Base = Context.Prefabs->FindPath(RootLink->Prefab, Path);
            if (!Base.IsValid())
            {
                continue;
            }
            const bool bRoot = Member == Root;
            if (!bRoot && Member.GetName() != Base.GetName())
            {
                Overrides.Add({.Entity = Member, .Path = "Name", .PrefabValue = FString(Base.GetName()), .InstanceValue = FString(Member.GetName())});
            }
            if (!bRoot && Member.IsActiveSelf() != Base.IsActiveSelf())
            {
                Overrides.Add({.Entity = Member, .Path = "Active", .PrefabValue = Base.IsActiveSelf() ? "true" : "false", .InstanceValue = Member.IsActiveSelf() ? "true" : "false"});
            }
            for (const FComponentPart& Part : Context.Types->GetParts(Member))
            {
                const FComponentType& Type = *Part.Type;
                const void* const Component = Part.Object;
                if (Type.Struct == &FReflection::GetStruct<FNameComponent>() || Type.Struct == &FReflection::GetStruct<FPrefabLinkComponent>() || (bRoot && IsTransform(Type)))
                {
                    continue;
                }
                const FString& Key = Part.Key;
                const TOptional<FComponentPart> BasePart = Context.Types->FindPart(Base, Key);
                const void* const BaseComponent = BasePart.IsSet() ? BasePart->Object : nullptr;
                if (BaseComponent == nullptr)
                {
                    Overrides.Add({.Entity = Member, .Path = Key, .InstanceValue = "added"});
                    continue;
                }
                for (const FPropertyInfo& Property : Type.Struct->Properties)
                {
                    if (Property.bTransient)
                    {
                        continue;
                    }
                    const FString Own = FPropertyText::WriteValue(Property, Property.GetAddress(const_cast<void*>(Component)));
                    const FString Prefab = ToInstance(FPropertyText::WriteValue(Property, Property.GetAddress(const_cast<void*>(BaseComponent))));
                    if (Own != Prefab)
                    {
                        Overrides.Add({.Entity = Member, .Path = FString::Format("{}.{}", Key, Property.Name), .PrefabValue = Prefab, .InstanceValue = Own});
                    }
                }
            }
        }
        return Overrides;
    }

    /** An entity of an instance, with what it changed against its prefab, so it can take the prefab's new values and keep its own */
    struct FFollower
    {
        /** The entity */
        MEntity Entity;

        /** Its link to the prefab */
        FPrefabLinkComponent Link;

        /** The keys of its parts that the prefab's entity has too */
        TArray<FString> Keys;

        /** Its differences from the prefab, one text for each of Keys */
        TArray<FString> Differences;
    };

    /** What each entity of World's instances changed against its prefab as it is now; the instance whose root is Exclude is left out. A prefab that holds another changes with it */
    [[nodiscard]] TArray<FFollower> CaptureFollowers(MWorld& World, FEntityId Exclude) const
    {
        TArray<FFollower> Followers;
        World.Each<FPrefabLinkComponent>(
            [this, Exclude, &Followers](MEntity Other, const FPrefabLinkComponent& Link)
            {
                const MEntity Base = Link.Root != Exclude ? Context.Prefabs->FindPath(Link.Prefab, Link.Path) : MEntity();
                if (!Base.IsValid())
                {
                    return;
                }
                FFollower Follower{.Entity = Other, .Link = Link, .Keys = {}, .Differences = {}};
                for (const FComponentPart& Own : Context.Types->GetParts(Other))
                {
                    if (const TOptional<FComponentPart> BasePart = Context.Types->FindPart(Base, Own.Key))
                    {
                        Follower.Keys.Add(Own.Key);
                        Follower.Differences.Add(FPropertyText::WriteDifferences(*Own.Type->Struct, Own.Object, BasePart->Object));
                    }
                }
                Followers.Add(MoveTemp(Follower));
            });
        return Followers;
    }

    /** Gives each follower its prefab's values as the prefab's files now have them, then its own changes again */
    void RestoreFollowers(MWorld& World, const TArray<FFollower>& Followers) const
    {
        for (const FFollower& Follower : Followers)
        {
            const MEntity Base = Context.Prefabs->FindPath(Follower.Link.Prefab, Follower.Link.Path);
            if (!Base.IsValid() || !Follower.Entity.IsValid())
            {
                continue;
            }
            TArray<FString> FollowerPrefabIds;
            TArray<FString> FollowerIds;
            GetIds(Follower.Link.Prefab, Follower.Link.Root, FollowerPrefabIds, FollowerIds);
            CopyComponents(Base, Follower.Entity, Follower.Link.Path.IsEmpty(), false, FollowerPrefabIds, FollowerIds);
            for (int32 Index = 0; Index < Follower.Keys.Num(); ++Index)
            {
                const TOptional<FComponentPart> Own = Context.Types->FindPart(Follower.Entity, Follower.Keys[Index]);
                if (Own.IsSet() && !Follower.Differences[Index].IsEmpty())
                {
                    (void)FPropertyText::Read(*Own->Type->Struct, Own->Object, Follower.Differences[Index]);
                }
            }
            Follower.Entity.MarkChanged();
            MComponentRegistry::Validate(Follower.Entity);
        }
        World.RefreshTransforms();
    }

    /** prefab.create */
    [[nodiscard]] TResult<FCommandResult> Create(const MCommandArguments& Arguments) const
    {
        const TResult<MEntity> Root = GetEntity(Arguments);
        if (Root.IsError())
        {
            return Root.GetError();
        }
        const FString* const GivenName = Arguments.Find("name");
        const FString Name = GivenName != nullptr ? *GivenName : FString(Root->GetName());
        if (Name.IsEmpty() || Name.Contains("/") || Name.Contains("\\") || Name.Contains(":"))
        {
            return MakeError("'{}' cannot name a prefab: give a name without slashes or colons.", Name);
        }
        const FString* const GivenFolder = Arguments.Find("folder");
        const FString Folder = GivenFolder != nullptr ? FPath::Normalize(*GivenFolder) : FString("Prefabs");
        if (Folder.Contains("..") || Folder.Contains(":") || Folder.StartsWith("/"))
        {
            return MakeError("'{}' is not a folder in Content.", Folder);
        }

        // The root and everything under it. Instances among them nest in the new prefab; an instance's root as the root makes a variant of its prefab
        if (!MPrefabLibrary::IsSavedAsObject(*Root) && MPrefabLibrary::FindInstanceRoot(*Root).IsValid())
        {
            return MakeError("'{}' is inside the instance '{}': make the prefab from the instance's root, or unpack the instance first with prefab.unpack.", Root->GetName(), MPrefabLibrary::FindInstanceRoot(*Root).GetName());
        }
        const TArray<MEntity> Entities = GetHierarchy(*Root);
        for (const MEntity Entity : Entities)
        {
            if (!Entity.GetId().IsValid())
            {
                return MakeError("'{}' has no id: it was made by the game while it plays.", Entity.GetName());
            }
        }
        const FString File = FPath::Combine(FPath::Combine(FPath::Combine(Context.Assets->GetContentDirectory(), Folder), Name), FString::Format("{}.{}", Name, MPrefabLibrary::FileExtension));
        if (FFileSystem::Exists(FPath::GetDirectory(File)))
        {
            return MakeError("Content/{}/{} exists already: choose another name.", Folder, Name);
        }

        // Copies with new ids in a world of their own: the root without a parent or a folder, at the origin
        TArray<MEntity> Objects;
        for (const MEntity Entity : Entities)
        {
            if (MPrefabLibrary::IsSavedAsObject(Entity))
            {
                Objects.Add(Entity);
            }
        }
        const TUniquePtr<MWorld> Scratch = MWorld::Create();
        TMap<FEntityId, FEntityId> CopyIds;
        const TResult<TArray<MEntity>> Copies = FScene::CopyObjects(Objects, *Scratch, *Context.Types, Context.Prefabs, &CopyIds);
        if (Copies.IsError())
        {
            return Copies.GetError();
        }
        (*Copies)[0].Edit<FNameComponent>().Name = Name;
        (*Copies)[0].SetFolder("");
        if (FTransformComponent* const Transform = (*Copies)[0].FindToEdit<FTransformComponent>())
        {
            Transform->Local.Location = FVector::Zero();
        }

        // The prefab's files, and its .meta with a new id
        if (const TResult<void> Made = FFileSystem::CreateDirectories(FScene::GetObjectsDirectory(File)); Made.IsError())
        {
            return Made.GetError();
        }
        if (const TResult<void> Written = FFileSystem::WriteTextFile(File, MPrefabLibrary::MakePrefabFileText()); Written.IsError())
        {
            return Written.GetError();
        }
        for (const MEntity Copy : FScene::GetObjectEntities(*Scratch))
        {
            if (const TResult<void> Written = FFileSystem::WriteTextFile(FScene::GetObjectFile(File, Copy.GetId()), FScene::WriteObject(Copy, *Context.Types, Context.Prefabs)); Written.IsError())
            {
                return Written.GetError();
            }
        }
        FAssetMeta Meta;
        Meta.Id = FAssetId::New();
        Meta.Type = EAssetType::Prefab;
        if (const TResult<void> Saved = FAssetMetaFile::Save(Meta, FAssetMetaFile::GetMetaPath(File)); Saved.IsError())
        {
            return Saved.GetError();
        }
        if (Context.OnChanged)
        {
            Context.OnChanged();
        }

        // The entities become the first instance: an instance of the new prefab takes their place, with the root's id, name, folder and place
        const FString RootName(Root->GetName());
        const FString RootFolder(Root->GetFolder());
        const MEntity Parent = Root->GetParent();
        const FEntityId RootId = Root->GetId();
        const TOptional<FTransform> Place = Root->Has<FTransformComponent>() ? TOptional<FTransform>(Root->Get<FTransformComponent>().Local) : TOptional<FTransform>();
        for (const MEntity Entity : Entities)
        {
            GetTransactions().Modify(Entity);
        }
        // Each old entity's id in the instance, through its copy's place in the prefab
        TMap<FEntityId, FEntityId> InstanceIds;
        for (const auto& [OldId, CopyId] : CopyIds)
        {
            const FEntityId NewId = MPrefabLibrary::GetInstanceId(RootId, MPrefabLibrary::MakePath(Scratch->FindById(CopyId), (*Copies)[0].GetId()));
            if (NewId != OldId)
            {
                InstanceIds.Add(OldId, NewId);
            }
        }
        Root->Destroy();
        const TResult<MEntity> Instance = Context.Prefabs->Instantiate(GetWorld(), Meta.Id, Parent, RootId);
        if (Instance.IsError())
        {
            return MakeError("Made the prefab {}/{}, but cannot place it: {}", Folder, Name, Instance.GetError().Message);
        }
        for (const MEntity Member : MPrefabLibrary::GetInstanceEntities(*Instance))
        {
            GetTransactions().Created(Member);
        }
        Instance->Edit<FNameComponent>().Name = RootName;
        Instance->SetFolder(RootFolder);

        // References elsewhere in the scene to the old entities point at the instance's
        for (const MEntity Other : GetWorld().GetAuthoredEntities())
        {
            if (Context.Types->HasReferencesTo(Other, InstanceIds))
            {
                GetTransactions().Modify(Other);
                Context.Types->RemapReferences(Other, InstanceIds);
            }
        }
        if (FTransformComponent* const Transform = Instance->FindToEdit<FTransformComponent>(); Transform != nullptr && Place.IsSet())
        {
            Transform->Local = Place.GetValue();
            Transform->bTeleport = true;
        }
        GetWorld().RefreshTransforms();
        if (Context.Select)
        {
            Context.Select(*Instance);
        }
        return FCommandResult{.Message = FString::Format("Made the prefab {}/{} with {} {}; '{}' is its first instance.", Folder, Name, Entities.Num(), Entities.Num() == 1 ? "entity" : "entities", RootName), .Entity = *Instance};
    }

    /** prefab.place */
    [[nodiscard]] TResult<FCommandResult> Place(const MCommandArguments& Arguments) const
    {
        const TResult<FAssetEntry> Entry = FAssetCommands::FindAsset(*Arguments.Find("prefab"), *Context.Assets);
        if (Entry.IsError())
        {
            return Entry.GetError();
        }
        if (Entry->Type != EAssetType::Prefab && Entry->Type != EAssetType::Scene)
        {
            return MakeError("{} is neither a prefab nor a scene.", FAssetCommands::GetContentPath(*Entry, *Context.Assets));
        }
        MEntity Parent;
        if (Arguments.Find("parent") != nullptr)
        {
            const TResult<MEntity> Found = GetEntity(Arguments, "parent");
            if (Found.IsError())
            {
                return Found.GetError();
            }
            Parent = *Found;
        }

        // The location: given as [X, Y, Z], or where the tool puts new things
        FVector Location = Context.GetNewLocation ? Context.GetNewLocation() : FVector::Zero();
        if (const FString* const Text = Arguments.Find("location"))
        {
            const TArray<FString> Parts = Text->Replace("[", "").Replace("]", "").Split(",", true);
            TOptional<double> Numbers[3];
            for (int32 Index = 0; Index < 3 && Index < Parts.Num(); ++Index)
            {
                Numbers[Index] = Parts[Index].View().TrimStartAndEnd().ToDouble();
            }
            if (Parts.Num() != 3 || !Numbers[0].IsSet() || !Numbers[1].IsSet() || !Numbers[2].IsSet())
            {
                return MakeError("--location takes [X, Y, Z], such as [100, 0, 0].");
            }
            Location = FVector{static_cast<float>(Numbers[0].GetValue()), static_cast<float>(Numbers[1].GetValue()), static_cast<float>(Numbers[2].GetValue())};
        }

        const TResult<MEntity> Root = Context.Prefabs->Instantiate(GetWorld(), Entry->Id, Parent);
        if (Root.IsError())
        {
            return Root.GetError();
        }
        for (const MEntity Entity : MPrefabLibrary::GetInstanceEntities(*Root))
        {
            GetTransactions().Created(Entity);
        }
        // A name of its own, which its own name does not count against
        const FString Base(Root->GetName());
        Root->Edit<FNameComponent>().Name.Clear();
        Root->Edit<FNameComponent>().Name = FWorldCommands::MakeUniqueName(GetWorld(), Base);
        if (FTransformComponent* const Transform = Root->FindToEdit<FTransformComponent>())
        {
            Transform->Local.Location = Location;
            Transform->bTeleport = true;
        }
        GetWorld().RefreshTransforms();
        if (Context.Select)
        {
            Context.Select(*Root);
        }
        return FCommandResult{.Message = FString::Format("Placed '{}', an instance of {}.", Root->GetName(), FAssetCommands::GetContentPath(*Entry, *Context.Assets)), .Entity = *Root};
    }

    /** prefab.apply */
    [[nodiscard]] TResult<FCommandResult> Apply(const MCommandArguments& Arguments) const
    {
        const TResult<MEntity> Entity = GetEntity(Arguments);
        if (Entity.IsError())
        {
            return Entity.GetError();
        }
        const MEntity Root = MPrefabLibrary::FindInstanceRoot(*Entity);
        if (!Root.IsValid())
        {
            return MakeError("'{}' is not part of a prefab instance.", Entity->GetName());
        }
        const FAssetId Prefab = Root.Get<FPrefabLinkComponent>().Prefab;
        if (Context.Prefabs->IsScene(Prefab))
        {
            return MakeError("'{}' is an instance of a scene: open that scene to change it.", Root.GetName());
        }
        const TResult<FString> File = Context.Prefabs->GetFile(Prefab);
        if (File.IsError())
        {
            return File.GetError();
        }
        MWorld* const PrefabWorld = Context.Prefabs->GetWorld(Prefab);
        if (PrefabWorld == nullptr)
        {
            return MakeError("{}", Context.Prefabs->GetProblem(Prefab).GetValue());
        }

        const TArray<FFollower> Followers = CaptureFollowers(GetWorld(), Root.GetId());

        // One property of the entity goes into the prefab's entity at the same place
        if (const FString* const Path = Arguments.Find("path"))
        {
            const MEntity Target = Context.Prefabs->FindPath(Prefab, Entity->Get<FPrefabLinkComponent>().Path);
            if (Target.IsValid() && (*Path == "Name" || *Path == "Active"))
            {
                if (*Path == "Name")
                {
                    Target.Edit<FNameComponent>().Name = FString(Entity->GetName());
                }
                else
                {
                    Target.SetActive(Entity->IsActiveSelf());
                }
            }
            else
            {
                const TResult<FPropertyTarget> Own = FWorldCommands::FindProperty(*Context.Types, *Entity, *Path);
                const TResult<FPropertyTarget> Into = Target.IsValid() ? FWorldCommands::FindProperty(*Context.Types, Target, *Path) : TResult<FPropertyTarget>(MakeError("The prefab has no {}.", *Path));
                if (Own.IsError())
                {
                    return Own.GetError();
                }
                if (Into.IsError())
                {
                    return MakeError("The prefab has no {}.", *Path);
                }
                FReflection::Copy(*Own->Property, Into->Object, Own->Object);
                Target.MarkChanged();
            }
            for (const MEntity Object : FScene::GetObjectEntities(*PrefabWorld))
            {
                if (const TResult<void> Saved = FFileSystem::WriteTextFile(FScene::GetObjectFile(*File, Object.GetId()), FScene::WriteObject(Object, *Context.Types, Context.Prefabs)); Saved.IsError())
                {
                    return Saved.GetError();
                }
            }
            Context.Prefabs->Forget();
            RestoreFollowers(GetWorld(), Followers);
            return FCommandResult{.Message = FString::Format("Applied {} of '{}' to its prefab; {} other {} follow it where they did not change it.", *Path, Entity->GetName(), Followers.Num(), Followers.Num() == 1 ? "entity" : "entities"), .Entity = *Entity};
        }

        // The instance's values go into the prefab's world, with references between its entities following; the root keeps its own place
        TArray<FString> PrefabIds;
        TArray<FString> InstanceIds;
        GetIds(Prefab, Root.GetId(), PrefabIds, InstanceIds);
        for (const MEntity Member : MPrefabLibrary::GetInstanceEntities(Root))
        {
            const MEntity Target = Context.Prefabs->FindPath(Prefab, Member.Get<FPrefabLinkComponent>().Path);
            if (!Target.IsValid())
            {
                continue;
            }
            CopyComponents(Member, Target, Member == Root, true, InstanceIds, PrefabIds);
            if (Member != Root)
            {
                Target.Edit<FNameComponent>().Name = FString(Member.GetName());
                Target.SetActive(Member.IsActiveSelf());
            }
        }

        // Then the prefab's files, from its world; a nested instance writes only what this prefab changes on it
        int32 Written = 0;
        for (const MEntity Object : FScene::GetObjectEntities(*PrefabWorld))
        {
            if (const TResult<void> Saved = FFileSystem::WriteTextFile(FScene::GetObjectFile(*File, Object.GetId()), FScene::WriteObject(Object, *Context.Types, Context.Prefabs)); Saved.IsError())
            {
                return Saved.GetError();
            }
            ++Written;
        }
        Context.Prefabs->Forget();

        RestoreFollowers(GetWorld(), Followers);
        return FCommandResult{.Message = FString::Format("Applied '{}' to its prefab ({} {} written); {} other {} follow it where they did not change a value.", Root.GetName(), Written, Written == 1 ? "object" : "objects", Followers.Num(), Followers.Num() == 1 ? "entity" : "entities"), .Entity = Root};
    }

    /** prefab.revert */
    [[nodiscard]] TResult<FCommandResult> Revert(const MCommandArguments& Arguments) const
    {
        const TResult<MEntity> Entity = GetEntity(Arguments);
        if (Entity.IsError())
        {
            return Entity.GetError();
        }
        const FPrefabLinkComponent* const Link = Entity->Find<FPrefabLinkComponent>();
        if (Link == nullptr)
        {
            return MakeError("'{}' is not part of a prefab instance.", Entity->GetName());
        }
        const MEntity Base = Context.Prefabs->FindPath(Link->Prefab, Link->Path);
        if (!Base.IsValid())
        {
            return MakeError("The prefab of '{}' cannot be found.", Entity->GetName());
        }
        GetTransactions().Modify(*Entity);

        // One property, or every component but a root's place, with the name and the switch of an entity inside the instance
        if (const FString* const Path = Arguments.Find("path"); Path != nullptr && (*Path == "Name" || *Path == "Active"))
        {
            if (*Path == "Name")
            {
                Entity->Edit<FNameComponent>().Name = FString(Base.GetName());
            }
            else
            {
                Entity->SetActive(Base.IsActiveSelf());
            }
            return FCommandResult{.Message = FString::Format("Reverted {} of '{}' to the prefab's value.", *Path, Entity->GetName()), .Entity = *Entity};
        }
        if (const FString* const Path = Arguments.Find("path"))
        {
            const TResult<FPropertyTarget> Own = FWorldCommands::FindProperty(*Context.Types, *Entity, *Path);
            const TResult<FPropertyTarget> Prefab = FWorldCommands::FindProperty(*Context.Types, Base, *Path);
            if (Own.IsError())
            {
                return Own.GetError();
            }
            if (Prefab.IsError())
            {
                return MakeError("The prefab has no {}.", *Path);
            }
            FReflection::Copy(*Own->Property, Own->Object, Prefab->Object);
            Entity->MarkChanged();
            GetWorld().RefreshTransforms();
            return FCommandResult{.Message = FString::Format("Reverted {} of '{}' to the prefab's value.", *Path, Entity->GetName()), .Entity = *Entity};
        }
        TArray<FString> PrefabIds;
        TArray<FString> InstanceIds;
        GetIds(Link->Prefab, Link->Root, PrefabIds, InstanceIds);
        const bool bRoot = Link->Path.IsEmpty();
        CopyComponents(Base, *Entity, bRoot, false, PrefabIds, InstanceIds);
        if (!bRoot)
        {
            Entity->Edit<FNameComponent>().Name = FString(Base.GetName());
            Entity->SetActive(Base.IsActiveSelf());
        }
        GetWorld().RefreshTransforms();
        return FCommandResult{.Message = FString::Format("Reverted '{}' to its prefab's values.", Entity->GetName()), .Entity = *Entity};
    }

    /** prefab.unpack */
    [[nodiscard]] TResult<FCommandResult> Unpack(const MCommandArguments& Arguments) const
    {
        const TResult<MEntity> Entity = GetEntity(Arguments);
        if (Entity.IsError())
        {
            return Entity.GetError();
        }
        const MEntity Root = MPrefabLibrary::FindInstanceRoot(*Entity);
        if (!Root.IsValid())
        {
            return MakeError("'{}' is not part of a prefab instance.", Entity->GetName());
        }

        // One level: an entity of an instance nested in the prefab stays part of that instance; the rest become plain entities
        const FAssetId Prefab = Root.Get<FPrefabLinkComponent>().Prefab;
        const TArray<MEntity> Members = MPrefabLibrary::GetInstanceEntities(Root);
        TArray<TOptional<FPrefabLinkComponent>> Links;
        for (const MEntity Member : Members)
        {
            const MEntity Inner = Context.Prefabs->FindPath(Prefab, Member.Get<FPrefabLinkComponent>().Path);
            const FPrefabLinkComponent* const InnerLink = Inner.IsValid() ? Inner.Find<FPrefabLinkComponent>() : nullptr;
            if (InnerLink == nullptr)
            {
                Links.Add({});
                continue;
            }
            const FString NestedRoot = Context.Prefabs->GetPathOf(Prefab, Inner.GetWorld()->FindById(InnerLink->Root));
            Links.Add(FPrefabLinkComponent{.Prefab = InnerLink->Prefab, .Path = InnerLink->Path, .Root = MPrefabLibrary::GetInstanceId(Root.GetId(), NestedRoot)});
        }
        int32 Plain = 0;
        for (int32 Index = 0; Index < Members.Num(); ++Index)
        {
            GetTransactions().Modify(Members[Index]);
            if (Links[Index].IsSet())
            {
                Members[Index].Edit<FPrefabLinkComponent>() = Links[Index].GetValue();
                continue;
            }
            Members[Index].Remove<FPrefabLinkComponent>();
            ++Plain;
        }
        const int32 Nested = Members.Num() - Plain;
        return FCommandResult{.Message = Nested == 0 ? FString::Format("Unpacked '{}': its {} {} no longer follow the prefab.", Root.GetName(), Plain, Plain == 1 ? "entity" : "entities")
                                                     : FString::Format("Unpacked '{}': {} {} no longer follow the prefab; {} stay part of the instances it held.", Root.GetName(), Plain, Plain == 1 ? "entity" : "entities", Nested),
            .Entity = Root};
    }

private: // Variables
    /** The registry, whose transactions the commands use */
    MCommands* Commands = nullptr;

    /** What the tool gave */
    FPrefabCommandContext Context;
};

void FPrefabCommands::Register(MCommands& Commands, const FPrefabCommandContext& Context)
{
    const TSharedPtr<FPrefabCommandRunner> Runner = MakeShared<FPrefabCommandRunner>(&Commands, Context);
    const TFunction<bool()> CanEdit = [Runner]()
    {
        return Runner->CanEdit();
    };
    const FCommandInput Entity{.Name = "entity", .Type = "entity", .bRequired = true, .Description = "The entity's name, or # and its number"};
    Commands.Register({
        .Id = "prefab.create",
        .Title = "Make Prefab",
        .Category = "Prefab",
        .Description = "Makes a prefab from an entity and the entities under it, in Content/Prefabs; they become its first instance. Instances under it nest in the prefab, and an instance's root makes a variant of its prefab.",
        .Inputs = {Entity, {.Name = "name", .Type = "FString", .Description = "The prefab's name; left out, the entity's"}, {.Name = "folder", .Type = "folder in Content", .Description = "Left out, Prefabs"}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->Create(Arguments);
        },
    });
    Commands.Register({
        .Id = "prefab.place",
        .Title = "Place Prefab",
        .Category = "Prefab",
        .Description = "Places an instance of a prefab, or of a scene: its entities, which follow it, under a new root named after the scene.",
        .Inputs = {{.Name = "prefab", .Type = "asset id or path", .bRequired = true, .Description = "A prefab or a scene, such as Prefabs/Rock or Scenes/Arena"}, {.Name = "location", .Type = "FVector"}, {.Name = "parent", .Type = "entity"}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->Place(Arguments);
        },
    });
    Commands.Register({
        .Id = "prefab.apply",
        .Title = "Apply Overrides to Prefab",
        .Category = "Prefab",
        .Description = "Writes an instance's values into its prefab, or one property of an entity with --path; every other instance follows them where it did not change a value itself. The prefab's files change, which undo does not take back.",
        .Inputs = {Entity, {.Name = "path", .Type = "property path", .Description = "Such as Sprite.Tint; left out, every value of the instance"}},
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->Apply(Arguments);
        },
    });
    Commands.Register({
        .Id = "prefab.revert",
        .Title = "Revert to Prefab",
        .Category = "Prefab",
        .Description = "Takes an entity of an instance back to its prefab's values: every value but a root's place, or one property with --path.",
        .Inputs = {Entity, {.Name = "path", .Type = "property path", .Description = "Such as Sprite.Tint; left out, every value"}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->Revert(Arguments);
        },
    });
    Commands.Register({
        .Id = "prefab.unpack",
        .Title = "Unpack Prefab",
        .Category = "Prefab",
        .Description = "Makes an instance's entities plain entities, which no longer follow the prefab; the instances it held stay instances.",
        .Inputs = {Entity},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const MCommandArguments& Arguments)
        {
            return Runner->Unpack(Arguments);
        },
    });
}

TResult<int32> FPrefabCommands::FollowPrefabs(MWorld& World, const MComponentRegistry& Types, MPrefabLibrary& Prefabs, const TFunction<TResult<int32>()>& ChangePrefabs)
{
    const FPrefabCommandRunner Runner(nullptr, {.Prefabs = &Prefabs, .Types = &Types});
    const auto Followers = Runner.CaptureFollowers(World, FEntityId());
    const TResult<int32> Changed = ChangePrefabs();
    Prefabs.Forget();
    Runner.RestoreFollowers(World, Followers);
    return Changed;
}

TArray<FPrefabOverride> FPrefabCommands::ListOverrides(MEntity Root, const MComponentRegistry& Types, MPrefabLibrary& Prefabs)
{
    const FPrefabCommandRunner Runner(nullptr, {.Prefabs = &Prefabs, .Types = &Types});
    return Runner.ListOverrides(Root);
}

void FPrefabCommands::Unregister(MCommands& Commands)
{
    for (const FStringView Id : {"prefab.create", "prefab.place", "prefab.apply", "prefab.revert", "prefab.unpack"})
    {
        Commands.Unregister(Id);
    }
}
