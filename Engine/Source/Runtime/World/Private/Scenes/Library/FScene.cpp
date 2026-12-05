#include "Scenes/Library/FScene.h"
#include "Prefabs/MPrefabLibrary.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Reflection/Library/FPropertyText.h"
#include "Components/MComponentRegistry.h"
#include "Components/Data/Components.h"

static constexpr FLogCategory LogScene{"Scene"};

// The [Object] table of an object file
struct FSceneObjectHeader final
{
    /** The entity's lasting id */
    MPROPERTY()
    FString Id{};

    /** The entity's name */
    MPROPERTY()
    FString Name{};

    /** The version of the format the file was written in */
    MPROPERTY()
    int32 Format = 0;

    /** The parent's id, or empty */
    MPROPERTY()
    FString Parent{};

    /** The Outliner folder, or empty */
    MPROPERTY()
    FString Folder{};

    /** False for an entity that is switched off */
    MPROPERTY()
    bool bActive = true;

    /** For an instance's root, the prefab or the scene it is an instance of; else empty */
    MPROPERTY()
    FString Prefab{};
};

// What an instance changed on one of its entities besides components, in its Overrides table
struct FSceneOverrideHeader final
{
    /** The entity's name */
    MPROPERTY()
    FString Name{};

    /** False for an entity that is switched off */
    MPROPERTY()
    bool bActive = true;
};

// Writing and reading the parts of object files that scenes and prefabs share
class FSceneText final
{
public: // Functions
    FSceneText() = delete;

    /** The tables of Entity's components under Prefix, such as "Components": with a Base, only what differs from it, and none for a component that differs in nothing. Components come in registration order, then behaviors in the entity's order, which loading keeps */
    [[nodiscard]] static FString WriteComponents(MEntity Entity, MEntity Base, const MComponentRegistry& Types, FStringView Prefix)
    {
        FString Text;
        for (const FComponentPart& Part : Types.GetParts(Entity))
        {
            if (Part.Type->Struct == &FReflection::GetStruct<FNameComponent>())
            {
                continue;
            }
            const TOptional<FComponentPart> BasePart = Base.IsValid() ? Types.FindPart(Base, Part.Key) : TOptional<FComponentPart>();
            const FString Table = FString::Format("{}.{}", Prefix, Part.Key);
            if (!BasePart.IsSet())
            {
                Text.Append(FString::Format("\n[{}]\n{}", Table, FPropertyText::Write(*Part.Type->Struct, Part.Object, false, Table)));
                continue;
            }
            const FString Differences = FPropertyText::WriteDifferences(*Part.Type->Struct, Part.Object, BasePart->Object, Table);
            if (!Differences.IsEmpty())
            {
                Text.Append(FString::Format("\n[{}]\n{}", Table, Differences));
            }
        }
        return Text;
    }

    /** Reads the component tables under Prefix of Object into Entity, adding the components it does not have */
    [[nodiscard]] static TResult<void> ReadComponents(MEntity Entity, const MComponentRegistry& Types, FStringView Object, FStringView Prefix)
    {
        const TResult<TArray<FString>> Keys = FPropertyText::GetTableNames(Object, Prefix);
        for (const FString& Key : Keys.IsOk() ? *Keys : TArray<FString>())
        {
            const TOptional<FComponentPart> Part = Types.FindOrAddPart(Entity, Key);
            if (!Part.IsSet())
            {
                FLog::Warning(LogScene, "'{}' has a component '{}' that no registered type is named. It is skipped.", Entity.GetName(), Key);
                continue;
            }
            TArray<FString> Unknown;
            if (const TResult<void> Read = FPropertyText::Read(*Part->Type->Struct, Part->Object, Object, FString::Format("{}.{}", Prefix, Key), &Unknown); Read.IsError())
            {
                return MakeError("'{}' cannot read its {}: {}", Entity.GetName(), Key, Read.GetError().Message);
            }
            for (const FString& UnknownKey : Unknown)
            {
                FLog::Warning(LogScene, "'{}' has '{}.{}', which {} does not have. The value is ignored; check its spelling.", Entity.GetName(), Key, UnknownKey, Part->Type->Struct->DisplayName);
            }
        }
        Entity.MarkChanged();
        MComponentRegistry::Validate(Entity);
        return {};
    }

    /** Reads the Overrides tables of Object into the entities of the instance whose root is Root */
    [[nodiscard]] static TResult<void> ReadOverrides(MEntity Root, const MComponentRegistry& Types, FStringView Object)
    {
        const TResult<TArray<FString>> Paths = FPropertyText::GetTableNames(Object, "Overrides");
        for (const FString& Path : Paths.IsOk() ? *Paths : TArray<FString>())
        {
            const MEntity Entity = Root.GetWorld()->FindById(MPrefabLibrary::GetInstanceId(Root.GetId(), Path));
            const FPrefabLinkComponent* const Link = Entity.IsValid() ? Entity.Find<FPrefabLinkComponent>() : nullptr;
            if (Link == nullptr || Link->Root != Root.GetId())
            {
                FLog::Warning(LogScene, "'{}' changes an entity, {}, that its prefab no longer has. The change is dropped.", Root.GetName(), Path);
                continue;
            }
            const FString Table = FString::Format("Overrides.{}", Path);
            FSceneOverrideHeader Header{.Name = FString(Entity.GetName()), .bActive = Entity.IsActiveSelf()};
            if (const TResult<void> Read = FPropertyText::Read(FReflection::GetStruct<FSceneOverrideHeader>(), &Header, Object, Table); Read.IsError())
            {
                return MakeError("'{}' cannot read what it changes on {}: {}", Root.GetName(), Path, Read.GetError().Message);
            }
            Entity.Edit<FNameComponent>().Name = Header.Name;
            Entity.SetActive(Header.bActive);
            if (const TResult<void> Read = ReadComponents(Entity, Types, Object, FString::Format("{}.Components", Table)); Read.IsError())
            {
                return Read.GetError();
            }
        }
        return {};
    }
};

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
    if (Siblings.IsError())
    {
        return false;
    }
    for (const FString& Sibling : *Siblings)
    {
        if (FPath::GetExtension(Sibling).Equals(FileExtension, ECaseSensitivity::Insensitive) || FPath::GetExtension(Sibling).Equals("prefab", ECaseSensitivity::Insensitive))
        {
            return true;
        }
    }
    return false;
}

FString FScene::MakeSceneFileText()
{
    return FString::Format("[Scene]\nFormat = {}\n", FileFormat);
}

FString FScene::WriteEntity(MEntity Entity, const MComponentRegistry& Types)
{
    // The header, then a table for each registered component but the name, in registration order
    const MEntity Parent = Entity.GetParent();
    const FSceneObjectHeader Header{
        .Id = Entity.GetId().ToString(),
        .Name = FString(Entity.GetName()),
        .Format = FileFormat,
        .Parent = Parent.IsValid() && Parent.GetId().IsValid() ? Parent.GetId().ToString() : FString(),
        .Folder = FString(Entity.GetFolder()),
        .bActive = Entity.IsActiveSelf(),
        .Prefab = FString(),
    };
    return FString::Format("[Object]\n{}{}", FPropertyText::Write(FReflection::GetStruct<FSceneObjectHeader>(), &Header, false, "Object"), FSceneText::WriteComponents(Entity, MEntity(), Types, "Components"));
}

FString FScene::WriteObject(MEntity Entity, const MComponentRegistry& Types, MPrefabLibrary* Prefabs)
{
    const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>();
    if (Link == nullptr || !Link->Path.IsEmpty() || Prefabs == nullptr)
    {
        return WriteEntity(Entity, Types);
    }

    // An instance's root: the prefab in the header, then what differs from the prefab's root
    const MEntity Parent = Entity.GetParent();
    const FSceneObjectHeader Header{
        .Id = Entity.GetId().ToString(),
        .Name = FString(Entity.GetName()),
        .Format = FileFormat,
        .Parent = Parent.IsValid() && Parent.GetId().IsValid() ? Parent.GetId().ToString() : FString(),
        .Folder = FString(Entity.GetFolder()),
        .bActive = Entity.IsActiveSelf(),
        .Prefab = Link->Prefab.ToString(),
    };
    FString Text = FString::Format("[Object]\n{}{}", FPropertyText::Write(FReflection::GetStruct<FSceneObjectHeader>(), &Header, false, "Object"), FSceneText::WriteComponents(Entity, Prefabs->FindPath(Link->Prefab, ""), Types, "Components"));

    // Then what the instance changed on its other entities, by their path in the prefab
    for (const MEntity Member : MPrefabLibrary::GetInstanceEntities(Entity))
    {
        const FString& Path = Member.Get<FPrefabLinkComponent>().Path;
        const MEntity Base = Path.IsEmpty() ? MEntity() : Prefabs->FindPath(Link->Prefab, Path);
        if (!Base.IsValid())
        {
            continue;
        }
        const FSceneOverrideHeader Own{.Name = FString(Member.GetName()), .bActive = Member.IsActiveSelf()};
        const FSceneOverrideHeader Before{.Name = FString(Base.GetName()), .bActive = Base.IsActiveSelf()};
        const FString Changed = FPropertyText::WriteDifferences(FReflection::GetStruct<FSceneOverrideHeader>(), &Own, &Before, FString::Format("Overrides.{}", Path));
        if (!Changed.IsEmpty())
        {
            Text.Append(FString::Format("\n[Overrides.{}]\n{}", Path, Changed));
        }
        Text.Append(FSceneText::WriteComponents(Member, Base, Types, FString::Format("Overrides.{}.Components", Path)));
    }
    return Text;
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
        const FEntityId NewId = FEntityId::New();
        const FPrefabLinkComponent* const Link = Source.Find<FPrefabLinkComponent>();
        if (Link != nullptr && Link->Path.IsEmpty() && Prefabs != nullptr)
        {
            const TResult<MEntity> Instance = Prefabs->Instantiate(Into, Link->Prefab, MEntity(), NewId);
            if (Instance.IsError())
            {
                return Instance.GetError();
            }
            Members.Add(MPrefabLibrary::GetInstanceEntities(Source));
            for (const MEntity Member : Members.Last())
            {
                Ids.Add(Member.GetId(), MPrefabLibrary::GetInstanceId(NewId, Member.Get<FPrefabLinkComponent>().Path));
            }
            Made.Add(*Instance);
            continue;
        }
        const MEntity Copy = Into.CreateEntity(Source.GetName());
        Copy.SetId(NewId);
        if (Source.GetId().IsValid())
        {
            Ids.Add(Source.GetId(), NewId);
        }
        Members.Add({Source});
        Made.Add(Copy);
    }

    // Then the values: each entity gets exactly its source's parts, with references among the copies pointing at the copies
    for (int32 Index = 0; Index < Made.Num(); ++Index)
    {
        Made[Index].SetFolder(Sources[Index].GetFolder());
        for (const MEntity Member : Members[Index])
        {
            const FEntityId* const NewId = Ids.Find(Member.GetId());
            const MEntity Target = NewId != nullptr ? Into.FindById(*NewId) : Made[Index];
            if (!Target.IsValid())
            {
                continue;
            }
            TArray<FString> Keys;
            for (const FComponentPart& Part : Types.GetParts(Member))
            {
                Keys.Add(Part.Key);
            }
            Types.SetParts(Target, Keys);
            Types.CopyParts(Member, Target, Ids);
            Target.Edit<FNameComponent>().Name = FString(Member.GetName());
            Target.SetActive(Member.IsActiveSelf());
            MComponentRegistry::Validate(Target);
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

TResult<TArray<MEntity>> FScene::ReadObjectsAsNew(MWorld& World, const MComponentRegistry& Types, TArrayView<const FString> Objects, MPrefabLibrary* Prefabs)
{
    // Each object's parent is kept aside, and the objects are read without one in a world of their own
    TArray<FString> Texts;
    TArray<TOptional<FEntityId>> Parents;
    for (const FString& Object : Objects)
    {
        FSceneObjectHeader Header;
        (void)FPropertyText::Read(FReflection::GetStruct<FSceneObjectHeader>(), &Header, Object, "Object");
        Parents.Add(FEntityId::Parse(Header.Parent));
        TArray<FString> Lines;
        bool bInHeader = false;
        for (const FString& Line : Object.Split("\n", false))
        {
            bInHeader = Line.StartsWith("[") ? Line.TrimStartAndEnd() == "[Object]" : bInHeader;
            if (!bInHeader || !Line.StartsWith("Parent = "))
            {
                Lines.Add(Line);
            }
        }
        Texts.Add(FString::Join(Lines, "\n"));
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
        FSceneObjectHeader Header;
        if (const TResult<void> Read = FPropertyText::Read(FReflection::GetStruct<FSceneObjectHeader>(), &Header, Object, "Object"); Read.IsError())
        {
            return MakeError("An object cannot be read: {}", Read.GetError().Message);
        }
        const TOptional<FEntityId> Id = FEntityId::Parse(Header.Id);
        if (!Id.IsSet())
        {
            return MakeError("The object '{}' has no valid Id.", Header.Name);
        }
        if (Header.Format > FileFormat)
        {
            return MakeError("The object '{}' was written in format {}, newer than this engine's {}.", Header.Name, Header.Format, FileFormat);
        }
        if (World.FindById(Id.GetValue()).IsValid())
        {
            return MakeError("Two objects have the id {}.", Header.Id);
        }

        // An instance's object makes the whole instance from its prefab, then takes its own values; without the prefab, only its own values are left
        MEntity Entity;
        bool bInstance = false;
        if (const TOptional<FAssetId> Prefab = FAssetId::Parse(Header.Prefab); Prefab.IsSet())
        {
            const TResult<MEntity> Made = Prefabs != nullptr ? Prefabs->Instantiate(World, Prefab.GetValue(), MEntity(), Id.GetValue()) : TResult<MEntity>(MakeError("no prefabs were given"));
            if (Made.IsOk())
            {
                Entity = *Made;
                Entity.Edit<FNameComponent>().Name = Header.Name;
                bInstance = true;
            }
            else
            {
                if (Prefabs != nullptr)
                {
                    FLog::Warning(LogScene, "'{}' is an instance of {}, which cannot be made: {} It keeps only its own values.", Header.Name, Header.Prefab, Made.GetError().Message);
                }
                Entity = World.CreateEntity(Header.Name);
                Entity.SetId(Id.GetValue());
                Entity.Add<FPrefabLinkComponent>({.Prefab = Prefab.GetValue(), .Path = FString(), .Root = Id.GetValue()});
            }
        }
        else
        {
            Entity = World.CreateEntity(Header.Name);
            Entity.SetId(Id.GetValue());
        }
        Entity.SetFolder(Header.Folder);
        Entity.SetActive(Header.bActive);
        if (const TResult<void> Read = FSceneText::ReadComponents(Entity, Types, Object, "Components"); Read.IsError())
        {
            return Read.GetError();
        }
        if (bInstance)
        {
            if (const TResult<void> Read = FSceneText::ReadOverrides(Entity, Types, Object); Read.IsError())
            {
                return Read.GetError();
            }
        }
        Entities.Add(Entity);
        Parents.Add(Header.Parent);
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
