#include "Scenes/Library/FSceneText.h"

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Reflection/Library/FPropertyText.h"
#include "Scenes/Data/FSceneObjectHeader.h"
#include "Scenes/Library/FScene.h"

static constexpr FLogCategory LogScene{"Scene"};

FString FSceneText::WriteHeader(MEntity Entity, FStringView Prefab)
{
    const MEntity Parent = Entity.GetParent();
    const FSceneObjectHeader Header{
        .Id = Entity.GetId().ToString(),
        .Name = FString(Entity.GetName()),
        .Format = FScene::FileFormat,
        .Parent = Parent.IsValid() && Parent.GetId().IsValid() ? Parent.GetId().ToString() : FString(),
        .Folder = FString(Entity.GetFolder()),
        .bActive = Entity.IsActiveSelf(),
        .Prefab = FString(Prefab),
    };
    return FString::Format("[Object]\n{}", FPropertyText::Write(FReflection::GetStruct<FSceneObjectHeader>(), &Header, false, "Object"));
}

FString FSceneText::WriteComponents(MEntity Entity, MEntity Base, const MComponentRegistry& Types, FStringView Prefix)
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
        const FString Values = BasePart.IsSet() ? FPropertyText::WriteDifferences(*Part.Type->Struct, Part.Object, BasePart->Object, Table) : FPropertyText::Write(*Part.Type->Struct, Part.Object, false, Table);
        if (!BasePart.IsSet() || !Values.IsEmpty())
        {
            Text.Append(FString::Format("\n[{}]\n{}", Table, Values));
        }
    }
    return Text;
}

FString FSceneText::WriteOverrides(MEntity Root, FAssetId Prefab, const MComponentRegistry& Types, MPrefabLibrary& Prefabs)
{
    FString Text;
    for (const MEntity Member : MPrefabLibrary::GetInstanceEntities(Root))
    {
        const FString& Path = Member.Get<FPrefabLinkComponent>().Path;
        const MEntity Base = Path.IsEmpty() ? MEntity() : Prefabs.FindPath(Prefab, Path);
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
        Text.Append(WriteComponents(Member, Base, Types, FString::Format("Overrides.{}.Components", Path)));
    }
    return Text;
}

TResult<MEntity> FSceneText::ReadObject(MWorld& World, const MComponentRegistry& Types, FStringView Object, MPrefabLibrary* Prefabs, FString& OutParent)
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
    if (Header.Format > FScene::FileFormat)
    {
        return MakeError("The object '{}' was written in format {}, newer than this engine's {}.", Header.Name, Header.Format, FScene::FileFormat);
    }
    if (World.FindById(Id.GetValue()).IsValid())
    {
        return MakeError("Two objects have the id {}.", Header.Id);
    }
    bool bInstance = false;
    const MEntity Entity = MakeEntity(World, Header, Id.GetValue(), Prefabs, bInstance);
    Entity.SetFolder(Header.Folder);
    Entity.SetActive(Header.bActive);
    if (const TResult<void> Read = ReadComponents(Entity, Types, Object, "Components"); Read.IsError())
    {
        return Read.GetError();
    }
    if (bInstance)
    {
        if (const TResult<void> Read = ReadOverrides(Entity, Types, Object); Read.IsError())
        {
            return Read.GetError();
        }
    }
    OutParent = Header.Parent;
    return Entity;
}

MEntity FSceneText::MakeEntity(MWorld& World, const FSceneObjectHeader& Header, FEntityId Id, MPrefabLibrary* Prefabs, bool& bOutInstance)
{
    // An instance's object makes the whole instance from its prefab; without the prefab, only its own values are left
    bOutInstance = false;
    const TOptional<FAssetId> Prefab = FAssetId::Parse(Header.Prefab);
    if (Prefab.IsSet())
    {
        const TResult<MEntity> Made = Prefabs != nullptr ? Prefabs->Instantiate(World, Prefab.GetValue(), MEntity(), Id) : TResult<MEntity>(MakeError("no prefabs were given"));
        if (Made.IsOk())
        {
            Made->Edit<FNameComponent>().Name = Header.Name;
            bOutInstance = true;
            return *Made;
        }
        if (Prefabs != nullptr)
        {
            FLog::Warning(LogScene, "'{}' is an instance of {}, which cannot be made: {} It keeps only its own values.", Header.Name, Header.Prefab, Made.GetError().Message);
        }
    }
    const MEntity Entity = World.CreateEntity(Header.Name);
    Entity.SetId(Id);
    if (Prefab.IsSet())
    {
        Entity.Add<FPrefabLinkComponent>({.Prefab = Prefab.GetValue(), .Path = FString(), .Root = Id});
    }
    return Entity;
}

TResult<void> FSceneText::ReadComponents(MEntity Entity, const MComponentRegistry& Types, FStringView Object, FStringView Prefix)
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

TResult<void> FSceneText::ReadOverrides(MEntity Root, const MComponentRegistry& Types, FStringView Object)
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

FString FSceneText::RemoveParent(FStringView Object)
{
    TArray<FString> Lines;
    bool bInHeader = false;
    for (const FString& Line : FString(Object).Split("\n", false))
    {
        bInHeader = Line.StartsWith("[") ? Line.TrimStartAndEnd() == "[Object]" : bInHeader;
        if (!bInHeader || !Line.StartsWith("Parent = "))
        {
            Lines.Add(Line);
        }
    }
    return FString::Join(Lines, "\n");
}

TOptional<FEntityId> FSceneText::ReadParent(FStringView Object)
{
    FSceneObjectHeader Header;
    (void)FPropertyText::Read(FReflection::GetStruct<FSceneObjectHeader>(), &Header, Object, "Object");
    return FEntityId::Parse(Header.Parent);
}
