#include "World/Scene.h"
#include "World/Prefab.h"

#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"
#include "Reflection/PropertyText.h"
#include "World/ComponentRegistry.h"
#include "World/Components.h"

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

    /** The prefab the entity was made from, or empty */
    MPROPERTY()
    FString Prefab{};

    /** The id of the prefab's object it was made from, or empty */
    MPROPERTY()
    FString Source{};
};

FEntity FScene::FindSettings(MWorld& World)
{
    FEntity Found;
    World.Each<FSceneSettingsComponent>(
        [&Found](FEntity Entity, FSceneSettingsComponent&)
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

FString FScene::GetComponentKey(const FStructInfo& Struct)
{
    FStringView Key = Struct.Name;
    if (Key.Len() > 1 && Key[0] == 'F')
    {
        Key = Key.Mid(1);
    }
    if (Key.EndsWith("Component") && Key.Len() > 9)
    {
        Key = Key.LeftChop(9);
    }
    return FString(Key);
}

FString FScene::WriteObject(FEntity Entity, const MComponentRegistry& Types, MPrefabLibrary* Prefabs)
{
    // The header, then a table for each registered component but the name, in registration order
    const FEntity Parent = Entity.GetParent();
    const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>();
    const FSceneObjectHeader Header{
        .Id = Entity.GetId().ToString(),
        .Name = FString(Entity.GetName()),
        .Format = FileFormat,
        .Parent = Parent.IsValid() && Parent.GetId().IsValid() ? Parent.GetId().ToString() : FString(),
        .Folder = FString(Entity.GetFolder()),
        .bActive = Entity.IsActiveSelf(),
        .Prefab = Link != nullptr ? Link->Prefab.ToString() : FString(),
        .Source = Link != nullptr ? Link->Source.ToString() : FString(),
    };
    FString Text = FString::Format("[Object]\n{}", FPropertyText::Write(FReflection::GetStruct<FSceneObjectHeader>(), &Header));

    // A prefab's entity writes only what differs from the prefab's object
    const FEntity Base = Link != nullptr && Prefabs != nullptr ? Prefabs->FindSource(Link->Prefab, Link->Source) : FEntity();
    for (const FComponentType& Type : Types.GetTypes())
    {
        const void* const Component = Type.Find(Entity);
        if (Component == nullptr || Type.Struct == &FReflection::GetStruct<FNameComponent>())
        {
            continue;
        }
        const void* const BaseComponent = Base.IsValid() ? Type.Find(Base) : nullptr;
        if (BaseComponent != nullptr)
        {
            const FString Differences = FPropertyText::WriteDifferences(*Type.Struct, Component, BaseComponent);
            if (!Differences.IsEmpty())
            {
                Text.Append(FString::Format("\n[Components.{}]\n{}", GetComponentKey(*Type.Struct), Differences));
            }
            continue;
        }
        Text.Append(FString::Format("\n[Components.{}]\n{}", GetComponentKey(*Type.Struct), FPropertyText::Write(*Type.Struct, Component)));
    }
    return Text;
}

TResult<TArray<FEntity>> FScene::ReadObjects(MWorld& World, const MComponentRegistry& Types, TArrayView<const FString> Objects, MPrefabLibrary* Prefabs)
{
    // First the entities with their components, then the parents, which may come later
    TArray<FEntity> Entities;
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

        const FEntity Entity = World.CreateEntity(Header.Name);
        Entity.SetId(Id.GetValue());
        Entity.SetFolder(Header.Folder);
        Entity.SetActive(Header.bActive);

        // An entity made from a prefab starts as a copy of the prefab's object, then takes its own values
        const TOptional<FAssetId> Prefab = FAssetId::Parse(Header.Prefab);
        const TOptional<FEntityId> Source = FEntityId::Parse(Header.Source);
        if (Prefab.IsSet() && Source.IsSet())
        {
            Entity.Add<FPrefabLinkComponent>({.Prefab = Prefab.GetValue(), .Source = Source.GetValue()});
            const FEntity Base = Prefabs != nullptr ? Prefabs->FindSource(Prefab.GetValue(), Source.GetValue()) : FEntity();
            if (Prefabs != nullptr && !Base.IsValid())
            {
                FLog::Warning(LogScene, "'{}' was made from a prefab, {}, that cannot be found. It keeps only its own values.", Header.Name, Header.Prefab);
            }
            for (const FComponentType& Type : Types.GetTypes())
            {
                const void* const From = Base.IsValid() ? Type.Find(Base) : nullptr;
                if (From == nullptr || Type.Struct == &FReflection::GetStruct<FNameComponent>())
                {
                    continue;
                }
                Type.Add(Entity);
                void* const To = Type.Find(Entity);
                for (const FPropertyInfo& Property : Type.Struct->Properties)
                {
                    FReflection::Copy(Property, To, From);
                }
            }
        }
        const TResult<TArray<FString>> Keys = FPropertyText::GetTableNames(Object, "Components");
        for (const FString& Key : Keys.IsOk() ? *Keys : TArray<FString>())
        {
            const FComponentType* Found = nullptr;
            for (const FComponentType& Type : Types.GetTypes())
            {
                Found = Found == nullptr && (GetComponentKey(*Type.Struct) == Key || Type.Struct->Name == Key) ? &Type : Found;
            }
            if (Found == nullptr)
            {
                FLog::Warning(LogScene, "'{}' has a component '{}' that no registered type is named. It is skipped.", Header.Name, Key);
                continue;
            }
            if (Found->Find(Entity) == nullptr)
            {
                Found->Add(Entity);
            }
            if (const TResult<void> Read = FPropertyText::Read(*Found->Struct, Found->Find(Entity), Object, FString::Format("Components.{}", Key)); Read.IsError())
            {
                return MakeError("'{}' cannot read its {}: {}", Header.Name, Key, Read.GetError().Message);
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
        const FEntity Parent = ParentId.IsSet() ? World.FindById(ParentId.GetValue()) : FEntity();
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
    const TResult<TArray<FEntity>> Entities = ReadObjects(World, Types, *Texts, Prefabs);
    if (Entities.IsError())
    {
        return MakeError("The scene '{}' cannot load: {}", FPath::GetBaseFileName(SceneFile), Entities.GetError().Message);
    }
    return Entities->Num();
}
