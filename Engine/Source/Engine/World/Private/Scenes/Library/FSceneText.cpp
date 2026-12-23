#include "Scenes/Library/FSceneText.h"

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Prefabs/MPrefabValues.h"
#include "Reflection/Library/FPropertyText.h"
#include "Scenes/Data/FSceneObjectHeader.h"
#include "Scenes/Library/FScene.h"
#include "Toml/FTomlNode.h"
#include "Toml/Library/FTomlWriter.h"

FString FSceneText::WriteHeader(MEntity Entity, FStringView Prefab)
{
    // Without a parent, the one that the file names and the scene does not have
    const MEntity Parent = Entity.GetParent();
    const FUnreadObjectComponent* const Unread = Entity.FindComponent<FUnreadObjectComponent>();
    const FEntityId ParentId = Parent.IsValid() ? Parent.GetId() : (Unread != nullptr ? Unread->Parent : FEntityId());
    FSceneObjectHeader Header;
    Header.Id = Entity.GetId().ToString();
    Header.Name = FString(Entity.GetName());
    Header.Format = FScene::FileFormat;
    Header.Parent = ParentId.IsValid() ? ParentId.ToString() : FString();
    Header.Folder = FString(Entity.GetFolder());
    Header.bActive = Entity.IsActiveSelf();
    Header.Prefab = FString(Prefab);
    return FString::Format("[Object]\n{}", FPropertyText::Write(FReflection::GetStruct<FSceneObjectHeader>(), &Header, false, "Object"));
}

FString FSceneText::FindQuoted(FStringView Object, FStringView Start)
{
    const int32 Found = Object.Find(Start);
    if (Found == IndexNone)
    {
        return FString();
    }
    const int32 Begin = Found + Start.Len();
    const int32 End = Object.Find("\"", ECaseSensitivity::Sensitive, Begin);
    return End == IndexNone ? FString() : FString(Object.Mid(Begin, End - Begin));
}

FAssetId FSceneText::GetPrefab(FStringView Object)
{
    // Only the header names it; a component may have a property of that name
    const int32 HeaderEnd = Object.Find("\n[");
    const FStringView Header = HeaderEnd == IndexNone ? Object : Object.Left(HeaderEnd);
    return FAssetId::Parse(FindQuoted(Header, "\nPrefab = \"")).Get(FAssetId());
}

FSceneOverrideHeader FSceneText::MakeOverrideHeader(MEntity Entity)
{
    FSceneOverrideHeader Header;
    Header.Name = FString(Entity.GetName());
    Header.bActive = Entity.IsActiveSelf();
    return Header;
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

FString FSceneText::WriteOverrides(MEntity Root, const MComponentRegistry& Types, MPrefabLibrary& Prefabs, MPrefabValues& Values)
{
    // Each entity by its id, as a search through all instances of the world would take longer with each one
    FString Text;
    for (const FString& Path : Prefabs.GetPaths(Root.GetComponent<FPrefabLinkComponent>().Prefab))
    {
        // The root, with the empty path, has its values in the object itself
        const MEntity Member = Path.IsEmpty() ? MEntity() : FindMember(Root, Path);
        if (!Member.IsValid())
        {
            continue;
        }
        const MEntity Base = Values.Find(Member.GetComponent<FPrefabLinkComponent>());
        if (!Base.IsValid())
        {
            continue;
        }
        const FSceneOverrideHeader Own = MakeOverrideHeader(Member);
        const FSceneOverrideHeader Before = MakeOverrideHeader(Base);
        const FString Changed = FPropertyText::WriteDifferences(FReflection::GetStruct<FSceneOverrideHeader>(), &Own, &Before, FString::Format("Overrides.{}", Path));
        if (!Changed.IsEmpty())
        {
            Text.Append(FString::Format("\n[Overrides.{}]\n{}", Path, Changed));
        }
        Text.Append(WriteComponents(Member, Base, Types, FString::Format("Overrides.{}.Components", Path)));
    }
    return Text;
}

FString FSceneText::WriteUnreadInstance(MEntity Root, const FUnreadObjectComponent& Unread, const MComponentRegistry& Types)
{
    // The root's values that differ from type defaults, plus those the file gives
    const TResult<FTomlNode> Document = FTomlNode::Parse(Unread.Object);
    const FTomlNode Kept = Document.IsOk() ? (*Document)["Components"] : FTomlNode();
    FString Text;
    for (const FComponentPart& Part : Types.GetParts(Root))
    {
        if (Part.Type->Struct == &FReflection::GetStruct<FNameComponent>())
        {
            continue;
        }
        const FString Table = FString::Format("Components.{}", Part.Key);
        const FString Values = FPropertyText::Write(*Part.Type->Struct, Part.Object, false, Table);
        const TResult<FTomlNode> Written = FTomlNode::Parse(FString::Format("[{}]\n{}", Table, Values));
        const FTomlNode WrittenTable = Written.IsOk() ? Written->AtPath(Table) : FTomlNode();
        Text.Append(FString::Format("\n[{}]\n{}{}", Table, WriteKeptValues(*Part.Type->Struct, Part.Object, Kept[Part.Key], WrittenTable, ""), Values));
    }
    return Text + WriteUnreadOverrides(Root, Unread);
}

FString FSceneText::WriteKeptValues(const FStructInfo& Struct, const void* Object, const FTomlNode& Kept, const FTomlNode& Written, FStringView Prefix)
{
    FString Text;
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        const FTomlNode Value = Kept[Property.Name].IsValid() || Property.Redirect.IsEmpty() ? Kept[Property.Name] : Kept[Property.Redirect];
        if (!Value.IsValid() || Property.bTransient || Property.bSaveGame)
        {
            continue;
        }
        const void* const Address = Property.GetAddress(const_cast<void*>(Object));
        const FString Key = FString::Format("{}{}", Prefix, Property.Name);
        if (Property.Type == EPropertyType::Struct)
        {
            Text.Append(WriteKeptValues(*Property.Struct, Address, Value, Written[Property.Name], FString::Format("{}.", Key)));
        }
        else if (!Written[Property.Name].IsValid())
        {
            Text.Append(FString::Format("{} = {}\n", Key, FPropertyText::WriteValue(Property, Address)));
        }
    }
    return Text;
}

FString FSceneText::WriteUnreadOverrides(MEntity Root, const FUnreadObjectComponent& Unread)
{
    FString Text;
    const TResult<FTomlNode> Document = FTomlNode::Parse(Unread.Object);
    const FTomlNode Overrides = Document.IsOk() ? (*Document)["Overrides"] : FTomlNode();
    for (const FString& Path : Overrides.GetKeys())
    {
        if (FindMember(Root, Path).IsValid())
        {
            continue;
        }
        const FString Table = FString::Format("Overrides.{}", FTomlWriter::Key(Path));
        const FString Own = WriteTableValues(Overrides[Path], "", "Components");
        if (!Own.IsEmpty())
        {
            Text.Append(FString::Format("\n[{}]\n{}", Table, Own));
        }
        const FTomlNode Components = Overrides[Path]["Components"];
        for (const FString& Key : Components.GetKeysInOrder())
        {
            Text.Append(FString::Format("\n[{}.Components.{}]\n{}", Table, FTomlWriter::Key(Key), WriteTableValues(Components[Key], "")));
        }
    }
    return Text;
}

FString FSceneText::WriteTableValues(const FTomlNode& Table, FStringView Prefix, FStringView Skip)
{
    FString Text;
    for (const FString& Name : Table.GetKeys())
    {
        const FTomlNode Value = Table[Name];
        const FString Key = FString::Format("{}{}", Prefix, FTomlWriter::Key(Name));
        if (Value.IsTable() && Name != Skip)
        {
            Text.Append(WriteTableValues(Value, FString::Format("{}.", Key)));
        }
        else if (!Value.IsTable())
        {
            Text.Append(FString::Format("{} = {}\n", Key, Value.ToText()));
        }
    }
    return Text;
}

TResult<MEntity> FSceneText::ReadObject(MWorld& World, const MComponentRegistry& Types, FStringView Object, MPrefabLibrary* Prefabs, FString& OutParent)
{
    const TResult<FTomlNode> Document = FTomlNode::Parse(Object);
    if (Document.IsError())
    {
        return MakeError("An object cannot be read: The text is not TOML: {}", Document.GetError().Message);
    }
    const FTomlNode HeaderTable = (*Document)["Object"];
    if (!HeaderTable.IsTable())
    {
        return MakeError("An object cannot be read: There is no table [Object].");
    }
    FSceneObjectHeader Header;
    if (const TResult<void> Read = FPropertyText::Read(FReflection::GetStruct<FSceneObjectHeader>(), &Header, HeaderTable); Read.IsError())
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
    ENGINE_RETURN_IF_ERROR(ReadComponents(Entity, Types, (*Document)["Components"], "Components"));
    if (bInstance)
    {
        ENGINE_RETURN_IF_ERROR(ReadOverrides(Entity, Types, (*Document)["Overrides"], Object));
    }
    else if (Prefabs != nullptr && Entity.HasComponent<FPrefabLinkComponent>())
    {
        FUnreadObjectComponent Unread;
        Unread.Object = FString(Object);
        Unread.bPrefabMissing = true;
        Entity.AddComponent<FUnreadObjectComponent>(MoveTemp(Unread));
    }
    OutParent = Header.Parent;
    return Entity;
}

MEntity FSceneText::MakeEntity(MWorld& World, const FSceneObjectHeader& Header, FEntityId Id, MPrefabLibrary* Prefabs, bool& bOutInstance)
{
    // An instance's object makes the whole instance from its prefab
    bOutInstance = false;
    const TOptional<FAssetId> Prefab = FAssetId::Parse(Header.Prefab);
    if (Prefab.IsSet() && Prefabs != nullptr)
    {
        const TResult<MEntity> Made = Prefabs->Instantiate(World, Prefab.GetValue(), MEntity(), Id);
        if (Made.IsOk())
        {
            Made->SetName(Header.Name);
            bOutInstance = true;
            return *Made;
        }
        FLog::Warning(FScene::LogScene, "'{}' is an instance of {}, which cannot be made: {} Only its root is here; saving the scene keeps everything that the instance changes.", Header.Name, Header.Prefab, Made.GetError().Message);
    }
    const MEntity Entity = World.CreateEntity(Header.Name);
    Entity.SetId(Id);
    if (Prefab.IsSet())
    {
        FPrefabLinkComponent Link;
        Link.Prefab = Prefab.GetValue();
        Link.Root = Id;
        Entity.AddComponent(MoveTemp(Link));
    }
    return Entity;
}

TResult<void> FSceneText::ReadComponents(MEntity Entity, const MComponentRegistry& Types, const FTomlNode& Components, FStringView Name)
{
    if (Components.IsValid() && !Components.IsTable())
    {
        return MakeError("{} must be a table.", Name);
    }

    // Behaviors run in the order in which they are added, which is that of the file
    for (const FString& Key : Components.GetKeysInOrder())
    {
        const FTomlNode Table = Components[Key];
        if (!Table.IsTable())
        {
            continue;
        }
        const TOptional<FComponentPart> Part = Types.FindOrAddPart(Entity, Key);
        if (!Part.IsSet())
        {
            FLog::Warning(FScene::LogScene, "'{}' has a component '{}' that no registered type is named. It is skipped.", Entity.GetName(), Key);
            continue;
        }
        TArray<FString> Unknown;
        if (const TResult<void> Read = FPropertyText::Read(*Part->Type->Struct, Part->Object, Table, &Unknown); Read.IsError())
        {
            return MakeError("'{}' cannot read its {}: {}", Entity.GetName(), Key, Read.GetError().Message);
        }
        for (const FString& UnknownKey : Unknown)
        {
            FLog::Warning(FScene::LogScene, "'{}' has '{}.{}', which {} does not have. The value is ignored; check its spelling.", Entity.GetName(), Key, UnknownKey, Part->Type->Struct->DisplayName);
        }
        for (const FPropertyProblem& Problem : FPropertyText::FindProblems(*Part->Type->Struct, Part->Object, Key))
        {
            FLog::Warning(FScene::LogScene, "'{}': {} {}. It has no effect; saving the scene keeps it.", Entity.GetName(), Problem.Path, Problem.Message);
        }
    }
    Entity.MarkChanged();
    MComponentRegistry::ValidateBehaviors(Entity);
    return {};
}

TResult<void> FSceneText::ReadOverrides(MEntity Root, const MComponentRegistry& Types, const FTomlNode& Overrides, FStringView Object)
{
    if (Overrides.IsValid() && !Overrides.IsTable())
    {
        return MakeError("Overrides must be a table.");
    }
    for (const FString& Path : Overrides.GetKeys())
    {
        const FTomlNode Table = Overrides[Path];
        if (!Table.IsTable())
        {
            continue;
        }
        const MEntity Entity = FindMember(Root, Path);
        if (!Entity.IsValid())
        {
            FLog::Warning(FScene::LogScene, "'{}' changes an entity, {}, that its prefab does not have now. The change has no effect; saving the scene keeps it.", Root.GetName(), Path);
            Root.FindOrAddComponent<FUnreadObjectComponent>().Object = FString(Object);
            continue;
        }
        FSceneOverrideHeader Header = MakeOverrideHeader(Entity);
        if (const TResult<void> Read = FPropertyText::Read(FReflection::GetStruct<FSceneOverrideHeader>(), &Header, Table); Read.IsError())
        {
            return MakeError("'{}' cannot read what it changes on {}: {}", Root.GetName(), Path, Read.GetError().Message);
        }
        Entity.SetName(Header.Name);
        Entity.SetActive(Header.bActive);
        ENGINE_RETURN_IF_ERROR(ReadComponents(Entity, Types, Table["Components"], FString::Format("Overrides.{}.Components", Path)));
    }
    return {};
}

MEntity FSceneText::FindMember(MEntity Root, FStringView Path)
{
    const MEntity Entity = Root.GetWorld()->FindById(MPrefabLibrary::GetInstanceId(Root.GetId(), Path));
    const FPrefabLinkComponent* const Link = Entity.FindComponent<FPrefabLinkComponent>();
    return Link != nullptr && Link->Root == Root.GetId() ? Entity : MEntity();
}
