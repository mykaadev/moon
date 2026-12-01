#include "PrefabCommands.h"

#include "AssetCommands.h"
#include "AssetMeta.h"
#include "AssetRegistry.h"
#include "AssetType.h"
#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"
#include "Reflection/PropertyText.h"
#include "Transactions.h"
#include "World/ComponentRegistry.h"
#include "World/Components.h"
#include "World/Scene.h"
#include "World/Prefab.h"
#include "WorldCommands.h"

// The command functions, which share the context
class FPrefabCommandRunner final
{
public: // Functions
    explicit FPrefabCommandRunner(MCommands& InCommands, const FPrefabCommandContext& InContext)
        : Commands(InCommands), Context(InContext)
    {
    }

    /** True while the world may change */
    [[nodiscard]] bool CanEdit() const { return !Context.CanEdit || Context.CanEdit(); }

    /** The world */
    [[nodiscard]] MWorld& GetWorld() const { return Commands.GetTransactions().GetWorld(); }

    /** The undo history */
    [[nodiscard]] MTransactions& GetTransactions() const { return Commands.GetTransactions(); }

    /** The entity that the input Input names */
    [[nodiscard]] TResult<FEntity> GetEntity(const FCommandArguments& Arguments, FStringView Input = "entity") const
    {
        const FString* const Reference = Arguments.Find(Input);
        if (Reference == nullptr)
        {
            return MakeError("Name the entity with --{}.", Input);
        }
        return FWorldCommands::FindEntity(GetWorld(), *Reference);
    }

    /** Root, then every authored entity under it */
    [[nodiscard]] TArray<FEntity> GetHierarchy(FEntity Root) const
    {
        TArray<FEntity> Entities{Root};
        for (const FEntity Entity : GetWorld().GetAuthoredEntities())
        {
            for (FEntity Parent = Entity.GetParent(); Parent.IsValid() && Entity != Root; Parent = Parent.GetParent())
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

    /** The registered component types, with whether each is the transform, which an instance's root keeps as its own */
    [[nodiscard]] static bool IsTransform(const FComponentType& Type) { return Type.Struct == &FReflection::GetStruct<FTransformComponent>(); }

    /** Copies every property of each component of From that To also has, or adds; a root keeps its own transform */
    void CopyComponents(FEntity From, FEntity To, bool bKeepTransform, bool bAddMissing) const
    {
        for (const FComponentType& Type : Context.Types->GetTypes())
        {
            const void* const Source = Type.Find(From);
            if (Source == nullptr || Type.Struct == &FReflection::GetStruct<FNameComponent>() || (bKeepTransform && IsTransform(Type)))
            {
                continue;
            }
            if (Type.Find(To) == nullptr)
            {
                if (!bAddMissing)
                {
                    continue;
                }
                Type.Add(To);
            }
            void* const Target = Type.Find(To);
            for (const FPropertyInfo& Property : Type.Struct->Properties)
            {
                FReflection::Copy(Property, Target, Source);
            }
        }
    }

    /** prefab.create */
    [[nodiscard]] TResult<FCommandResult> Create(const FCommandArguments& Arguments) const
    {
        const TResult<FEntity> Root = GetEntity(Arguments);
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

        // The entities: the root and everything under it, none of them part of a prefab yet
        const TArray<FEntity> Entities = GetHierarchy(*Root);
        for (const FEntity Entity : Entities)
        {
            if (Entity.Has<FPrefabLinkComponent>())
            {
                return MakeError("'{}' is part of a prefab instance already: unpack it first with prefab.unpack.", Entity.GetName());
            }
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
        TArray<FString> Texts;
        TArray<FEntityId> NewIds;
        for (const FEntity Entity : Entities)
        {
            Texts.Add(FScene::WriteObject(Entity, *Context.Types));
            NewIds.Add(FEntityId::New());
        }
        TArray<FString> RootLines;
        for (const FString& Line : Texts[0].Split("\n"))
        {
            if (!Line.StartsWith("Parent = ") && !Line.StartsWith("Folder = "))
            {
                RootLines.Add(Line);
            }
        }
        Texts[0] = FString::Join(RootLines, "\n");
        for (int32 Index = 0; Index < Entities.Num(); ++Index)
        {
            for (FString& Text : Texts)
            {
                Text = Text.Replace(Entities[Index].GetId().ToString(), NewIds[Index].ToString());
            }
        }
        const TUniquePtr<MWorld> Scratch = MWorld::Create();
        const TResult<TArray<FEntity>> Copies = FScene::ReadObjects(*Scratch, *Context.Types, Texts);
        if (Copies.IsError())
        {
            return Copies.GetError();
        }
        (*Copies)[0].Get<FNameComponent>().Name = Name;
        if (FTransformComponent* const Transform = (*Copies)[0].Find<FTransformComponent>())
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
        for (const FEntity Copy : *Copies)
        {
            if (const TResult<void> Written = FFileSystem::WriteTextFile(FScene::GetObjectFile(File, Copy.GetId()), FScene::WriteObject(Copy, *Context.Types)); Written.IsError())
            {
                return Written.GetError();
            }
        }
        FAssetMeta Meta;
        Meta.Id = FAssetId::New();
        Meta.Type = EAssetType::Prefab;
        if (const TResult<void> Saved = Meta.Save(FAssetMeta::GetMetaPath(File)); Saved.IsError())
        {
            return Saved.GetError();
        }
        if (Context.OnChanged)
        {
            Context.OnChanged();
        }

        // The entities become the first instance
        for (int32 Index = 0; Index < Entities.Num(); ++Index)
        {
            GetTransactions().Modify(Entities[Index]);
            Entities[Index].Add<FPrefabLinkComponent>({.Prefab = Meta.Id, .Source = NewIds[Index]});
        }
        return FCommandResult{.Message = FString::Format("Made the prefab {}/{} with {} {}; '{}' is its first instance.", Folder, Name, Entities.Num(), Entities.Num() == 1 ? "entity" : "entities", Root->GetName()), .Entity = *Root};
    }

    /** prefab.place */
    [[nodiscard]] TResult<FCommandResult> Place(const FCommandArguments& Arguments) const
    {
        const TResult<FAssetEntry> Entry = FAssetCommands::FindAsset(*Arguments.Find("prefab"), *Context.Assets);
        if (Entry.IsError())
        {
            return Entry.GetError();
        }
        if (Entry->Type != EAssetType::Prefab)
        {
            return MakeError("{} is not a prefab.", FAssetCommands::GetContentPath(*Entry, *Context.Assets));
        }
        FEntity Parent;
        if (Arguments.Find("parent") != nullptr)
        {
            const TResult<FEntity> Found = GetEntity(Arguments, "parent");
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

        const TResult<FEntity> Root = Context.Prefabs->Instantiate(GetWorld(), Entry->Id, Parent);
        if (Root.IsError())
        {
            return Root.GetError();
        }
        for (const FEntity Entity : MPrefabLibrary::GetInstanceEntities(*Root))
        {
            GetTransactions().Created(Entity);
        }
        const FString Base(Root->GetName());
        Root->Get<FNameComponent>().Name.Clear();
        Root->Get<FNameComponent>().Name = FWorldCommands::MakeUniqueName(GetWorld(), Base);
        if (FTransformComponent* const Transform = Root->Find<FTransformComponent>())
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
    [[nodiscard]] TResult<FCommandResult> Apply(const FCommandArguments& Arguments) const
    {
        const TResult<FEntity> Entity = GetEntity(Arguments);
        if (Entity.IsError())
        {
            return Entity.GetError();
        }
        const FEntity Root = MPrefabLibrary::FindInstanceRoot(*Entity);
        if (!Root.IsValid())
        {
            return MakeError("'{}' is not part of a prefab instance.", Entity->GetName());
        }
        const FAssetId Prefab = Root.Get<FPrefabLinkComponent>().Prefab;
        const TResult<FString> File = Context.Prefabs->GetFile(Prefab);
        if (File.IsError())
        {
            return File.GetError();
        }

        // What each other instance changed, against the prefab as it is now
        struct FFollower
        {
            FEntity Entity;
            FEntity Base;
            TArray<FString> Differences;
        };
        TArray<FFollower> Followers;
        GetWorld().Each<FPrefabLinkComponent>(
            [this, Prefab, Root, &Followers](FEntity Other, FPrefabLinkComponent& Link)
            {
                const FEntity Base = Link.Prefab == Prefab ? Context.Prefabs->FindSource(Prefab, Link.Source) : FEntity();
                if (!Base.IsValid() || MPrefabLibrary::FindInstanceRoot(Other) == Root)
                {
                    return;
                }
                FFollower Follower{.Entity = Other, .Base = Base, .Differences = {}};
                for (const FComponentType& Type : Context.Types->GetTypes())
                {
                    const void* const Own = Type.Find(Other);
                    const void* const BaseComponent = Type.Find(Base);
                    Follower.Differences.Add(Own != nullptr && BaseComponent != nullptr ? FPropertyText::WriteDifferences(*Type.Struct, Own, BaseComponent) : FString());
                }
                Followers.Add(MoveTemp(Follower));
            });

        // The instance's values go into the prefab's objects and files; the root keeps its own place
        int32 Written = 0;
        for (const FEntity Member : MPrefabLibrary::GetInstanceEntities(Root))
        {
            const FEntity Base = Context.Prefabs->FindSource(Prefab, Member.Get<FPrefabLinkComponent>().Source);
            if (!Base.IsValid())
            {
                continue;
            }
            CopyComponents(Member, Base, Member == Root, true);
            if (const TResult<void> Saved = FFileSystem::WriteTextFile(FScene::GetObjectFile(*File, Base.GetId()), FScene::WriteObject(Base, *Context.Types)); Saved.IsError())
            {
                return Saved.GetError();
            }
            ++Written;
        }

        // The other instances take the prefab's new values, then their own changes again
        for (const FFollower& Follower : Followers)
        {
            const TArray<FComponentType>& Types = Context.Types->GetTypes();
            for (int32 Index = 0; Index < Types.Num(); ++Index)
            {
                void* const Own = Types[Index].Find(Follower.Entity);
                const void* const BaseComponent = Types[Index].Find(Follower.Base);
                if (Own == nullptr || BaseComponent == nullptr || Types[Index].Struct == &FReflection::GetStruct<FNameComponent>())
                {
                    continue;
                }
                for (const FPropertyInfo& Property : Types[Index].Struct->Properties)
                {
                    FReflection::Copy(Property, Own, BaseComponent);
                }
                if (!Follower.Differences[Index].IsEmpty())
                {
                    (void)FPropertyText::Read(*Types[Index].Struct, Own, Follower.Differences[Index]);
                }
            }
        }
        GetWorld().RefreshTransforms();
        return FCommandResult{.Message = FString::Format("Applied '{}' to its prefab ({} {} written); {} other {} follow it where they did not change a value.", Root.GetName(), Written, Written == 1 ? "object" : "objects", Followers.Num(), Followers.Num() == 1 ? "entity" : "entities"), .Entity = Root};
    }

    /** prefab.revert */
    [[nodiscard]] TResult<FCommandResult> Revert(const FCommandArguments& Arguments) const
    {
        const TResult<FEntity> Entity = GetEntity(Arguments);
        if (Entity.IsError())
        {
            return Entity.GetError();
        }
        const FPrefabLinkComponent* const Link = Entity->Find<FPrefabLinkComponent>();
        const FEntity Base = Link != nullptr ? Context.Prefabs->FindSource(Link->Prefab, Link->Source) : FEntity();
        if (Link == nullptr)
        {
            return MakeError("'{}' is not part of a prefab instance.", Entity->GetName());
        }
        if (!Base.IsValid())
        {
            return MakeError("The prefab of '{}' cannot be found.", Entity->GetName());
        }
        GetTransactions().Modify(*Entity);

        // One property, or every component but a root's place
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
            GetWorld().RefreshTransforms();
            return FCommandResult{.Message = FString::Format("Reverted {} of '{}' to the prefab's value.", *Path, Entity->GetName()), .Entity = *Entity};
        }
        CopyComponents(Base, *Entity, MPrefabLibrary::FindInstanceRoot(*Entity) == *Entity, false);
        GetWorld().RefreshTransforms();
        return FCommandResult{.Message = FString::Format("Reverted '{}' to its prefab's values.", Entity->GetName()), .Entity = *Entity};
    }

    /** prefab.unpack */
    [[nodiscard]] TResult<FCommandResult> Unpack(const FCommandArguments& Arguments) const
    {
        const TResult<FEntity> Entity = GetEntity(Arguments);
        if (Entity.IsError())
        {
            return Entity.GetError();
        }
        const FEntity Root = MPrefabLibrary::FindInstanceRoot(*Entity);
        if (!Root.IsValid())
        {
            return MakeError("'{}' is not part of a prefab instance.", Entity->GetName());
        }
        const TArray<FEntity> Members = MPrefabLibrary::GetInstanceEntities(Root);
        for (const FEntity Member : Members)
        {
            GetTransactions().Modify(Member);
            Member.Remove<FPrefabLinkComponent>();
        }
        return FCommandResult{.Message = FString::Format("Unpacked '{}': its {} {} no longer follow the prefab.", Root.GetName(), Members.Num(), Members.Num() == 1 ? "entity" : "entities"), .Entity = Root};
    }

private: // Variables
    /** The registry, whose transactions the commands use */
    MCommands& Commands;

    /** What the tool gave */
    FPrefabCommandContext Context;
};

void FPrefabCommands::Register(MCommands& Commands, const FPrefabCommandContext& Context)
{
    const TSharedPtr<FPrefabCommandRunner> Runner = MakeShared<FPrefabCommandRunner>(Commands, Context);
    const TFunction<bool()> CanEdit = [Runner]()
    {
        return Runner->CanEdit();
    };
    const FCommandInput Entity{.Name = "entity", .Type = "entity", .bRequired = true, .Description = "The entity's name, or # and its number"};
    Commands.Register({
        .Id = "prefab.create",
        .Title = "Make Prefab",
        .Category = "Prefab",
        .Description = "Makes a prefab from an entity and the entities under it, in Content/Prefabs; they become its first instance.",
        .Inputs = {Entity, {.Name = "name", .Type = "FString", .Description = "The prefab's name; left out, the entity's"}, {.Name = "folder", .Type = "folder in Content", .Description = "Left out, Prefabs"}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const FCommandArguments& Arguments)
        {
            return Runner->Create(Arguments);
        },
    });
    Commands.Register({
        .Id = "prefab.place",
        .Title = "Place Prefab",
        .Category = "Prefab",
        .Description = "Places an instance of a prefab: a copy of its entities, with new ids, that follows the prefab.",
        .Inputs = {{.Name = "prefab", .Type = "asset id or path", .bRequired = true, .Description = "Such as Prefabs/Rock/Rock.prefab, or Prefabs/Rock"}, {.Name = "location", .Type = "FVector"}, {.Name = "parent", .Type = "entity"}},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const FCommandArguments& Arguments)
        {
            return Runner->Place(Arguments);
        },
    });
    Commands.Register({
        .Id = "prefab.apply",
        .Title = "Apply Overrides to Prefab",
        .Category = "Prefab",
        .Description = "Writes an instance's values into its prefab; every other instance follows them where it did not change a value itself. The prefab's files change, which undo does not take back.",
        .Inputs = {Entity},
        .CanRun = CanEdit,
        .Run = [Runner](const FCommandArguments& Arguments)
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
        .Run = [Runner](const FCommandArguments& Arguments)
        {
            return Runner->Revert(Arguments);
        },
    });
    Commands.Register({
        .Id = "prefab.unpack",
        .Title = "Unpack Prefab",
        .Category = "Prefab",
        .Description = "Makes an instance's entities plain entities, which no longer follow the prefab.",
        .Inputs = {Entity},
        .bUndoable = true,
        .CanRun = CanEdit,
        .Run = [Runner](const FCommandArguments& Arguments)
        {
            return Runner->Unpack(Arguments);
        },
    });
}

void FPrefabCommands::Unregister(MCommands& Commands)
{
    for (const FStringView Id : {"prefab.create", "prefab.place", "prefab.apply", "prefab.revert", "prefab.unpack"})
    {
        Commands.Unregister(Id);
    }
}
