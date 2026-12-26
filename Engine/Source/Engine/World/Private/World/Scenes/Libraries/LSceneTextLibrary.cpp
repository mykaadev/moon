#include "World/Scenes/Libraries/LSceneTextLibrary.h"

#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Toml/Libraries/LTomlWriterLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"
#include "World/Components/CNameComponent.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CUnreadObjectComponent.h"
#include "World/Prefabs/Objects/MPrefabValues.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Scenes/Types/FSceneObjectHeader.h"

FString LSceneTextLibrary::WriteHeader(FEntity Entity, FStringView Prefab)
{
    // Without a parent, the one that the file names and the scene does not have
    const FEntity Parent = Entity.GetParent();
    const CUnreadObjectComponent* const Unread = Entity.FindComponent<CUnreadObjectComponent>();
    const FEntityId ParentId = Parent.IsValid() ? Parent.GetId() : (Unread != nullptr ? Unread->Parent : FEntityId());
    FSceneObjectHeader Header;
    Header.Id = Entity.GetId().ToString();
    Header.Name = FString(Entity.GetName());
    Header.Format = LSceneLibrary::FileFormat;
    Header.Parent = ParentId.IsValid() ? ParentId.ToString() : FString();
    Header.Folder = FString(Entity.GetFolder());
    Header.bActive = Entity.IsActiveSelf();
    Header.Prefab = FString(Prefab);
    return FString::Format("[Object]\n{}", LPropertyTextLibrary::Write(LReflectionLibrary::GetStruct<FSceneObjectHeader>(), &Header, false, "Object"));
}

FString LSceneTextLibrary::FindQuoted(FStringView Object, FStringView Start)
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

FAssetId LSceneTextLibrary::GetPrefab(FStringView Object)
{
    // Only the header names it; a component may have a property of that name
    const int32 HeaderEnd = Object.Find("\n[");
    const FStringView Header = HeaderEnd == IndexNone ? Object : Object.Left(HeaderEnd);
    return FAssetId::Parse(FindQuoted(Header, "\nPrefab = \"")).Get(FAssetId());
}

FSceneOverrideHeader LSceneTextLibrary::MakeOverrideHeader(FEntity Entity)
{
    FSceneOverrideHeader Header;
    Header.Name = FString(Entity.GetName());
    Header.bActive = Entity.IsActiveSelf();
    return Header;
}

FString LSceneTextLibrary::WriteComponents(FEntity Entity, FEntity Base, const MComponentRegistry& Types, FStringView Prefix)
{
    FString Text;
    for (const FComponentPart& Part : Types.GetParts(Entity))
    {
        if (Part.Type->Struct == &LReflectionLibrary::GetStruct<CNameComponent>())
        {
            continue;
        }
        const TOptional<FComponentPart> BasePart = Base.IsValid() ? Types.FindPart(Base, Part.Key) : TOptional<FComponentPart>();
        const FString Table = FString::Format("{}.{}", Prefix, Part.Key);
        const FString Values = BasePart.IsSet() ? LPropertyTextLibrary::WriteDifferences(*Part.Type->Struct, Part.Object, BasePart->Object, Table) : LPropertyTextLibrary::Write(*Part.Type->Struct, Part.Object, false, Table);
        if (!BasePart.IsSet() || !Values.IsEmpty())
        {
            Text.Append(FString::Format("\n[{}]\n{}", Table, Values));
        }
    }
    return Text;
}

FString LSceneTextLibrary::WriteOverrides(FEntity Root, const MComponentRegistry& Types, SPrefabLibrarySubsystem& Prefabs, MPrefabValues& Values)
{
    // Each entity by its id, as a search through all instances of the world would take longer with each one
    FString Text;
    for (const FString& Path : Prefabs.GetPaths(Root.GetComponent<CPrefabLinkComponent>().Prefab))
    {
        // The root, with the empty path, has its values in the object itself
        const FEntity Member = Path.IsEmpty() ? FEntity() : FindMember(Root, Path);
        if (!Member.IsValid())
        {
            continue;
        }
        const FEntity Base = Values.Find(Member.GetComponent<CPrefabLinkComponent>());
        if (!Base.IsValid())
        {
            continue;
        }
        const FSceneOverrideHeader Own = MakeOverrideHeader(Member);
        const FSceneOverrideHeader Before = MakeOverrideHeader(Base);
        const FString Changed = LPropertyTextLibrary::WriteDifferences(LReflectionLibrary::GetStruct<FSceneOverrideHeader>(), &Own, &Before, FString::Format("Overrides.{}", Path));
        if (!Changed.IsEmpty())
        {
            Text.Append(FString::Format("\n[Overrides.{}]\n{}", Path, Changed));
        }
        Text.Append(WriteComponents(Member, Base, Types, FString::Format("Overrides.{}.Components", Path)));
    }
    return Text;
}

FString LSceneTextLibrary::WriteUnreadInstance(FEntity Root, const CUnreadObjectComponent& Unread, const MComponentRegistry& Types)
{
    // The root's values that differ from type defaults, plus those the file gives
    const TResult<FTomlNode> Document = FTomlNode::Parse(Unread.Object);
    const FTomlNode Kept = Document.IsOk() ? (*Document)["Components"] : FTomlNode();
    FString Text;
    for (const FComponentPart& Part : Types.GetParts(Root))
    {
        if (Part.Type->Struct == &LReflectionLibrary::GetStruct<CNameComponent>())
        {
            continue;
        }
        const FString Table = FString::Format("Components.{}", Part.Key);
        const FString Values = LPropertyTextLibrary::Write(*Part.Type->Struct, Part.Object, false, Table);
        const TResult<FTomlNode> Written = FTomlNode::Parse(FString::Format("[{}]\n{}", Table, Values));
        const FTomlNode WrittenTable = Written.IsOk() ? Written->AtPath(Table) : FTomlNode();
        Text.Append(FString::Format("\n[{}]\n{}{}", Table, WriteKeptValues(*Part.Type->Struct, Part.Object, Kept[Part.Key], WrittenTable, ""), Values));
    }
    return Text + WriteUnreadOverrides(Root, Unread);
}

FString LSceneTextLibrary::WriteKeptValues(const FStructInfo& Struct, const void* Object, const FTomlNode& Kept, const FTomlNode& Written, FStringView Prefix)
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
            Text.Append(FString::Format("{} = {}\n", Key, LPropertyTextLibrary::WriteValue(Property, Address)));
        }
    }
    return Text;
}

FString LSceneTextLibrary::WriteUnreadOverrides(FEntity Root, const CUnreadObjectComponent& Unread)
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
        const FString Table = FString::Format("Overrides.{}", LTomlWriterLibrary::Key(Path));
        const FString Own = WriteTableValues(Overrides[Path], "", "Components");
        if (!Own.IsEmpty())
        {
            Text.Append(FString::Format("\n[{}]\n{}", Table, Own));
        }
        const FTomlNode Components = Overrides[Path]["Components"];
        for (const FString& Key : Components.GetKeysInOrder())
        {
            Text.Append(FString::Format("\n[{}.Components.{}]\n{}", Table, LTomlWriterLibrary::Key(Key), WriteTableValues(Components[Key], "")));
        }
    }
    return Text;
}

FString LSceneTextLibrary::WriteTableValues(const FTomlNode& Table, FStringView Prefix, FStringView Skip)
{
    FString Text;
    for (const FString& Name : Table.GetKeys())
    {
        const FTomlNode Value = Table[Name];
        const FString Key = FString::Format("{}{}", Prefix, LTomlWriterLibrary::Key(Name));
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

TResult<FEntity> LSceneTextLibrary::ReadObject(MWorld& World, const MComponentRegistry& Types, FStringView Object, SPrefabLibrarySubsystem* Prefabs, FString& OutParent)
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
    if (const TResult<void> Read = LPropertyTextLibrary::Read(LReflectionLibrary::GetStruct<FSceneObjectHeader>(), &Header, HeaderTable); Read.IsError())
    {
        return MakeError("An object cannot be read: {}", Read.GetError().Message);
    }
    const TOptional<FEntityId> Id = FEntityId::Parse(Header.Id);
    if (!Id.IsSet())
    {
        return MakeError("The object '{}' has no valid Id.", Header.Name);
    }
    if (Header.Format > LSceneLibrary::FileFormat)
    {
        return MakeError("The object '{}' was written in format {}, newer than this engine's {}.", Header.Name, Header.Format, LSceneLibrary::FileFormat);
    }
    if (World.FindById(Id.GetValue()).IsValid())
    {
        return MakeError("Two objects have the id {}.", Header.Id);
    }
    bool bInstance = false;
    const FEntity Entity = MakeEntity(World, Header, Id.GetValue(), Prefabs, bInstance);
    Entity.SetFolder(Header.Folder);
    Entity.SetActive(Header.bActive);
    ENGINE_RETURN_IF_ERROR(ReadComponents(Entity, Types, (*Document)["Components"], "Components"));
    if (bInstance)
    {
        ENGINE_RETURN_IF_ERROR(ReadOverrides(Entity, Types, (*Document)["Overrides"], Object));
    }
    else if (Prefabs != nullptr && Entity.HasComponent<CPrefabLinkComponent>())
    {
        CUnreadObjectComponent Unread;
        Unread.Object = FString(Object);
        Unread.bPrefabMissing = true;
        Entity.AddComponent<CUnreadObjectComponent>(MoveTemp(Unread));
    }
    OutParent = Header.Parent;
    return Entity;
}

FEntity LSceneTextLibrary::MakeEntity(MWorld& World, const FSceneObjectHeader& Header, FEntityId Id, SPrefabLibrarySubsystem* Prefabs, bool& bOutInstance)
{
    // An instance's object makes the whole instance from its prefab
    bOutInstance = false;
    const TOptional<FAssetId> Prefab = FAssetId::Parse(Header.Prefab);
    if (Prefab.IsSet() && Prefabs != nullptr)
    {
        const TResult<FEntity> Made = Prefabs->Instantiate(World, Prefab.GetValue(), FEntity(), Id);
        if (Made.IsOk())
        {
            Made->SetName(Header.Name);
            bOutInstance = true;
            return *Made;
        }
        LLogLibrary::Warning(LSceneLibrary::LogScene, "'{}' is an instance of {}, which cannot be made: {} Only its root is here; saving the scene keeps everything that the instance changes.", Header.Name, Header.Prefab, Made.GetError().Message);
    }
    const FEntity Entity = World.CreateEntity(Header.Name);
    Entity.SetId(Id);
    if (Prefab.IsSet())
    {
        CPrefabLinkComponent Link;
        Link.Prefab = Prefab.GetValue();
        Link.Root = Id;
        Entity.AddComponent(MoveTemp(Link));
    }
    return Entity;
}

TResult<void> LSceneTextLibrary::ReadComponents(FEntity Entity, const MComponentRegistry& Types, const FTomlNode& Components, FStringView Name)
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
            LLogLibrary::Warning(LSceneLibrary::LogScene, "'{}' has a component '{}' that no registered type is named. It is skipped.", Entity.GetName(), Key);
            continue;
        }
        TArray<FString> Unknown;
        if (const TResult<void> Read = LPropertyTextLibrary::Read(*Part->Type->Struct, Part->Object, Table, &Unknown); Read.IsError())
        {
            return MakeError("'{}' cannot read its {}: {}", Entity.GetName(), Key, Read.GetError().Message);
        }
        for (const FString& UnknownKey : Unknown)
        {
            LLogLibrary::Warning(LSceneLibrary::LogScene, "'{}' has '{}.{}', which {} does not have. The value is ignored; check its spelling.", Entity.GetName(), Key, UnknownKey, Part->Type->Struct->DisplayName);
        }
        for (const FPropertyProblem& Problem : LPropertyTextLibrary::FindProblems(*Part->Type->Struct, Part->Object, Key))
        {
            LLogLibrary::Warning(LSceneLibrary::LogScene, "'{}': {} {}. It has no effect; saving the scene keeps it.", Entity.GetName(), Problem.Path, Problem.Message);
        }
    }
    Entity.MarkChanged();
    MComponentRegistry::ValidateBehaviors(Entity);
    return {};
}

TResult<void> LSceneTextLibrary::ReadOverrides(FEntity Root, const MComponentRegistry& Types, const FTomlNode& Overrides, FStringView Object)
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
        const FEntity Entity = FindMember(Root, Path);
        if (!Entity.IsValid())
        {
            LLogLibrary::Warning(LSceneLibrary::LogScene, "'{}' changes an entity, {}, that its prefab does not have now. The change has no effect; saving the scene keeps it.", Root.GetName(), Path);
            Root.FindOrAddComponent<CUnreadObjectComponent>().Object = FString(Object);
            continue;
        }
        FSceneOverrideHeader Header = MakeOverrideHeader(Entity);
        if (const TResult<void> Read = LPropertyTextLibrary::Read(LReflectionLibrary::GetStruct<FSceneOverrideHeader>(), &Header, Table); Read.IsError())
        {
            return MakeError("'{}' cannot read what it changes on {}: {}", Root.GetName(), Path, Read.GetError().Message);
        }
        Entity.SetName(Header.Name);
        Entity.SetActive(Header.bActive);
        ENGINE_RETURN_IF_ERROR(ReadComponents(Entity, Types, Table["Components"], FString::Format("Overrides.{}.Components", Path)));
    }
    return {};
}

FEntity LSceneTextLibrary::FindMember(FEntity Root, FStringView Path)
{
    const FEntity Entity = Root.GetWorld()->FindById(SPrefabLibrarySubsystem::GetInstanceId(Root.GetId(), Path));
    const CPrefabLinkComponent* const Link = Entity.FindComponent<CPrefabLinkComponent>();
    return Link != nullptr && Link->Root == Root.GetId() ? Entity : FEntity();
}
