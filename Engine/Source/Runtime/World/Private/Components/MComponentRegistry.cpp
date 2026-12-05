#include "Components/MComponentRegistry.h"

#include "Components/Data/Components.h"
#include "Reflection/Library/FPropertyText.h"
#include "Strings/Library/FChar.h"
#include "World/FEntityRef.h"
#include "World/MBehavior.h"

MComponentRegistry::MComponentRegistry()
{
    Register<FNameComponent>();
    Register<FTransformComponent>();
    Register<FSpriteComponent>();
    Register<FCameraComponent>();
    Register<FStaticMeshComponent>();
    Register<FDirectionalLightComponent>();
    Register<FSkyLightComponent>();
    RegisterSceneSettings<FSceneSettingsComponent>();
}

void MComponentRegistry::CopyParts(MEntity From, MEntity To, const TMap<FEntityId, FEntityId>& Ids) const
{
    for (const FComponentPart& Part : GetParts(From))
    {
        if (Part.Type->Struct == &FReflection::GetStruct<FNameComponent>())
        {
            continue;
        }
        const TOptional<FComponentPart> Copy = FindOrAddPart(To, Part.Key);
        if (!Copy.IsSet())
        {
            continue;
        }
        for (const FPropertyInfo& Property : Part.Type->Struct->Properties)
        {
            if (!Property.bTransient)
            {
                FReflection::Copy(Property, Copy->Object, Part.Object);
            }
        }
        RemapReferences(*Part.Type->Struct, Copy->Object, Ids);
    }
    To.MarkChanged();
}

bool MComponentRegistry::HasReferencesTo(MEntity Entity, const TMap<FEntityId, FEntityId>& Ids) const
{
    for (const FComponentPart& Part : GetParts(Entity))
    {
        if (RemapReferences(*Part.Type->Struct, Part.Object, Ids, true))
        {
            return true;
        }
    }
    return false;
}

void MComponentRegistry::RemapReferences(MEntity Entity, const TMap<FEntityId, FEntityId>& Ids) const
{
    bool bChanged = false;
    for (const FComponentPart& Part : GetParts(Entity))
    {
        bChanged = RemapReferences(*Part.Type->Struct, Part.Object, Ids) || bChanged;
    }
    if (bChanged)
    {
        Entity.MarkChanged();
    }
}

bool MComponentRegistry::RemapReferences(const FStructInfo& Struct, void* Object, const TMap<FEntityId, FEntityId>& Ids, bool bOnlyFind)
{
    bool bFound = false;
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        bFound = RemapValue(Property, Property.GetAddress(Object), Ids, bOnlyFind) || bFound;
    }
    return bFound;
}

bool MComponentRegistry::RemapValue(const FPropertyInfo& Property, void* Value, const TMap<FEntityId, FEntityId>& Ids, bool bOnlyFind)
{
    if (Property.Kind == EPropertyKind::Struct)
    {
        return RemapReferences(*Property.Struct, Value, Ids, bOnlyFind);
    }
    if (Property.Kind == EPropertyKind::List)
    {
        bool bFound = false;
        for (int32 Index = 0; Index < Property.List->GetNum(Value); ++Index)
        {
            bFound = RemapValue(Property.List->Element, Property.List->GetElement(Value, Index), Ids, bOnlyFind) || bFound;
        }
        return bFound;
    }
    if (Property.Kind != EPropertyKind::EntityRef)
    {
        return false;
    }
    FEntityRef& Reference = *static_cast<FEntityRef*>(Value);
    const FEntityId* const Mapped = Reference.IsSet() ? Ids.Find(Reference.Id) : nullptr;
    if (Mapped != nullptr && !bOnlyFind)
    {
        Reference.Id = *Mapped;
    }
    return Mapped != nullptr;
}

void MComponentRegistry::Validate(MEntity Entity)
{
    for (MBehavior* const Behavior : Entity.GetBehaviors())
    {
        Behavior->OnValidate();
    }
}

bool MComponentRegistry::AddSceneSettings(MEntity Settings) const
{
    bool bAdded = false;
    for (const FComponentType& Type : Types)
    {
        if (Type.bSceneSettings && Type.Find(Settings) == nullptr)
        {
            Type.Add(Settings);
            bAdded = true;
        }
    }
    return bAdded;
}

const FComponentType* MComponentRegistry::FindByAnyName(FStringView Name) const
{
    for (const FComponentType& Type : Types)
    {
        if (Type.Struct->Name == Name || Type.Struct->DisplayName == Name || GetKey(*Type.Struct) == Name)
        {
            return &Type;
        }
    }
    return nullptr;
}

const FComponentType* MComponentRegistry::FindPartType(FStringView Name) const
{
    int32 Index = 0;
    return ParseName(Name, Index);
}

TArray<FComponentPart> MComponentRegistry::GetParts(MEntity Entity) const
{
    TArray<FComponentPart> Parts;
    for (const FComponentType& Type : Types)
    {
        if (void* const Component = Type.bBehavior ? nullptr : Type.Find(Entity))
        {
            Parts.Add({.Type = &Type, .Object = Component, .Key = GetKey(*Type.Struct)});
        }
    }
    for (MBehavior* const Behavior : Entity.GetBehaviors())
    {
        for (const FComponentType& Type : Types)
        {
            if (!Type.bBehavior || !Type.IsType(*Behavior))
            {
                continue;
            }
            int32 Index = 0;
            for (const FComponentPart& Part : Parts)
            {
                Index += Part.Type == &Type ? 1 : 0;
            }
            Parts.Add({.Type = &Type, .Object = dynamic_cast<void*>(Behavior), .Behavior = Behavior, .Index = Index, .Key = GetKey(*Type.Struct, Index)});
            break;
        }
    }
    return Parts;
}

TOptional<FComponentPart> MComponentRegistry::FindPart(MEntity Entity, FStringView Name) const
{
    int32 Index = 0;
    const FComponentType* const Type = ParseName(Name, Index);
    for (const FComponentPart& Part : Type != nullptr ? GetParts(Entity) : TArray<FComponentPart>())
    {
        if (Part.Type == Type && Part.Index == Index)
        {
            return Part;
        }
    }
    return {};
}

TOptional<FComponentPart> MComponentRegistry::FindOrAddPart(MEntity Entity, FStringView Name) const
{
    int32 Index = 0;
    const FComponentType* const Type = ParseName(Name, Index);
    if (Type == nullptr || (!Type->bBehavior && Index > 0))
    {
        return {};
    }
    if (!Type->bBehavior)
    {
        if (Type->Find(Entity) == nullptr)
        {
            Type->Add(Entity);
        }
        return FindPart(Entity, Name);
    }
    int32 Count = 0;
    for (const FComponentPart& Part : GetParts(Entity))
    {
        Count += Part.Type == Type ? 1 : 0;
    }
    for (; Count <= Index; ++Count)
    {
        Type->Add(Entity);
    }
    return FindPart(Entity, Name);
}

void MComponentRegistry::RemovePart(MEntity Entity, const FComponentPart& Part)
{
    if (Part.Behavior != nullptr)
    {
        Entity.RemoveBehavior(*Part.Behavior);
    }
    else
    {
        Part.Type->Remove(Entity);
    }
}

void MComponentRegistry::SetParts(MEntity Entity, TArrayView<const FString> Keys) const
{
    // Components: the missing ones added, the others removed
    const TArray<FComponentPart> Parts = GetParts(Entity);
    for (const FComponentPart& Part : Parts)
    {
        bool bKept = false;
        for (const FString& Key : Keys)
        {
            bKept = bKept || Key == Part.Key;
        }
        if (Part.Behavior == nullptr && !bKept)
        {
            RemovePart(Entity, Part);
        }
    }

    // Behaviors: when their kinds or order differ, all of them made again in the order of Keys
    TArray<FString> Have;
    for (const FComponentPart& Part : Parts)
    {
        if (Part.Behavior != nullptr)
        {
            Have.Add(Part.Key);
        }
    }
    TArray<FString> Want;
    for (const FString& Key : Keys)
    {
        int32 Index = 0;
        const FComponentType* const Type = ParseName(Key, Index);
        if (Type != nullptr && Type->bBehavior)
        {
            Want.Add(Key);
        }
        else if (Type != nullptr && Type->Find(Entity) == nullptr)
        {
            Type->Add(Entity);
        }
    }
    if (Have == Want)
    {
        return;
    }
    for (const FComponentPart& Part : Parts)
    {
        if (Part.Behavior != nullptr)
        {
            RemovePart(Entity, Part);
        }
    }
    for (const FString& Key : Want)
    {
        int32 Index = 0;
        ParseName(Key, Index)->Add(Entity);
    }
}

FString MComponentRegistry::GetKey(const FStructInfo& Struct)
{
    FStringView Key = Struct.Name;
    if (Key.Len() > 1 && (Key[0] == 'F' || Key[0] == 'M') && FChar::IsUpper(Key[1]))
    {
        Key = Key.Mid(1);
    }
    if (Key.EndsWith("Component") && Key.Len() > 9)
    {
        Key = Key.LeftChop(9);
    }
    return FString(Key);
}

FString MComponentRegistry::GetDisplayName(const FComponentPart& Part)
{
    return Part.Index > 0 ? FString::Format("{} ({})", Part.Type->Struct->DisplayName, Part.Index + 1) : Part.Type->Struct->DisplayName;
}

FString MComponentRegistry::GetKey(const FStructInfo& Struct, int32 Index)
{
    return Index > 0 ? FString::Format("{}-{}", GetKey(Struct), Index + 1) : GetKey(Struct);
}

const FComponentType* MComponentRegistry::ParseName(FStringView Name, int32& OutIndex) const
{
    // A trailing "-2" and on picks a later behavior of the type
    OutIndex = 0;
    const int32 Dash = Name.FindLastChar('-');
    if (Dash > 0 && Dash + 1 < Name.Len())
    {
        int32 Number = 0;
        bool bDigits = true;
        for (int32 Position = Dash + 1; Position < Name.Len(); ++Position)
        {
            bDigits = bDigits && FChar::IsDigit(Name[Position]);
            Number = Number * 10 + (Name[Position] - '0');
        }
        if (bDigits && Number >= 2)
        {
            if (const FComponentType* const Type = FindByAnyName(Name.Left(Dash)); Type != nullptr && Type->bBehavior)
            {
                OutIndex = Number - 1;
                return Type;
            }
        }
    }
    return FindByAnyName(Name);
}

const FSubsystemType* MComponentRegistry::FindSubsystemType(const void* Type) const
{
    for (const FSubsystemType& Subsystem : SubsystemTypes)
    {
        if (Subsystem.Type == Type)
        {
            return &Subsystem;
        }
    }
    return nullptr;
}

const FStructInfo* MComponentRegistry::FindStruct(FStringView Key) const
{
    for (const FStructInfo* const Struct : Structs)
    {
        if (GetKey(*Struct) == Key)
        {
            return Struct;
        }
    }
    return nullptr;
}

TResult<void> MComponentRegistry::ReadStruct(const FStructInfo& Struct, void* Object, FStringView Document, TArray<FString>* OutUnknownKeys)
{
    const FString Key = GetKey(Struct);
    const TResult<TArray<FString>> Tables = FPropertyText::GetTableNames(Document);
    if (Tables.IsError())
    {
        return Tables.GetError();
    }
    if (Tables->Num() != 1 || (*Tables)[0] != Key)
    {
        return MakeError("It holds [{}], but {} settings are [{}].", FString::Join(Tables.GetValue(), "], ["), Struct.DisplayName, Key);
    }
    return FPropertyText::Read(Struct, Object, Document, Key, OutUnknownKeys);
}

FString MComponentRegistry::WriteStruct(const FStructInfo& Struct, const void* Object)
{
    const FString Key = GetKey(Struct);
    return FString::Format("[{}]\n{}", Key, FPropertyText::Write(Struct, Object, false, Key));
}

void MComponentRegistry::WithNewStruct(const FStructInfo& Struct, const TFunction<void(void*)>& Function) const
{
    const int32 Index = Structs.Find(&Struct);
    ENGINE_CHECKF(Index != IndexNone, "{} is not a registered struct of settings. Register it with RegisterStruct.", Struct.Name);
    if (Index != IndexNone)
    {
        StructMakers[Index](Function);
    }
}

const FComponentType* MComponentRegistry::FindByStruct(const FStructInfo& Struct) const
{
    for (const FComponentType& Type : Types)
    {
        if (Type.Struct == &Struct)
        {
            return &Type;
        }
    }
    return nullptr;
}

const FComponentType* MComponentRegistry::Find(FStringView Name) const
{
    for (const FComponentType& Type : Types)
    {
        if (Type.Struct->Name == Name)
        {
            return &Type;
        }
    }
    return nullptr;
}
