#include "World/Registries/MComponentRegistry.h"

#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Modules/Registries/MKindRegistry.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Reflection/Types/FAnyValue.h"
#include "Core/Strings/Libraries/LCharLibrary.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Clips/Components/CBoneAttachmentComponent.h"
#include "World/Clips/Components/CClipComponent.h"
#include "World/Components/CCameraComponent.h"
#include "World/Components/CDetailRulesComponent.h"
#include "World/Components/CDirectionalLightComponent.h"
#include "World/Components/CNameComponent.h"
#include "World/Components/CPointLightComponent.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CSkyLightComponent.h"
#include "World/Components/CSpotLightComponent.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Flipbooks/Components/CFlipbookComponent.h"
#include "World/Libraries/LEntityPropertiesLibrary.h"
#include "World/Splines/Components/CSplineComponent.h"
#include "World/Types/FEntityRef.h"

MComponentRegistry::MComponentRegistry()
{
    Register<CNameComponent>();
    Register<CTransformComponent>();
    Register<CSpriteComponent>();
    Register<CCameraComponent>();
    Register<CStaticMeshComponent>();
    Register<CDetailRulesComponent>();
    Register<CDirectionalLightComponent>();
    Register<CSkyLightComponent>();
    Register<CPointLightComponent>();
    Register<CSpotLightComponent>();
    RegisterSceneSettings<CSceneSettingsComponent>();
    Register<CFlipbookComponent>();
    Register<CClipComponent>();
    Register<CBoneAttachmentComponent>();
    Register<CSplineComponent>();
}

void MComponentRegistry::CopyParts(FEntity From, FEntity To, const TMap<FEntityId, FEntityId>& Ids) const
{
    for (const FComponentPart& Part : GetParts(From))
    {
        if (Part.Type->Struct == &LReflectionLibrary::GetStruct<CNameComponent>())
        {
            continue;
        }
        const TOptional<FComponentPart> Copy = FindOrAddPart(To, Part.Key);
        if (!Copy.IsSet())
        {
            continue;
        }
        LReflectionLibrary::Copy(*Part.Type->Struct, Copy->Object, Part.Object);
        if (Part.Type->Struct->bHoldsReferences)
        {
            RemapReferences(*Part.Type->Struct, Copy->Object, Ids);
        }
    }
    To.MarkChanged();
}

TArray<const FComponentType*> MComponentRegistry::GetPartTypes(FEntity Entity) const
{
    TArray<const FComponentType*> PartTypes;
    for (const FComponentPart& Part : GetParts(Entity))
    {
        if (Part.Type->Struct != &LReflectionLibrary::GetStruct<CNameComponent>())
        {
            PartTypes.Add(Part.Type);
        }
    }
    return PartTypes;
}

void MComponentRegistry::AddCopies(TArrayView<const FComponentType* const> PartTypes, FEntity From, FEntity To, const TMap<FEntityId, FEntityId>* Ids)
{
    const CBehaviorListComponent* const List = From.FindComponent<CBehaviorListComponent>();
    int32 Next = 0;
    for (const FComponentType* const Type : PartTypes)
    {
        const void* Source = nullptr;
        if (Type->bBehavior)
        {
            // The types are in the order of the behaviors, of which one can have no registered type
            while (List != nullptr && Next < List->Behaviors.Num() && !Type->IsType(*List->Behaviors[Next]))
            {
                ++Next;
            }
            Source = List != nullptr && Next < List->Behaviors.Num() ? dynamic_cast<const void*>(List->Behaviors[Next++].Get()) : nullptr;
        }
        else
        {
            Source = Type->Find(From);
        }
        if (Source == nullptr)
        {
            continue;
        }
        void* const Copy = Type->Add(To);
        LReflectionLibrary::Copy(*Type->Struct, Copy, Source);
        if (Ids != nullptr && Type->Struct->bHoldsReferences)
        {
            RemapReferences(*Type->Struct, Copy, *Ids);
        }
    }
    ValidateBehaviors(To);
}

bool MComponentRegistry::HasReferencesTo(FEntity Entity, const TMap<FEntityId, FEntityId>& Ids) const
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

void MComponentRegistry::RemapReferences(FEntity Entity, const TMap<FEntityId, FEntityId>& Ids) const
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
    if (Property.Type == EPropertyType::Struct)
    {
        return RemapReferences(*Property.Struct, Value, Ids, bOnlyFind);
    }
    if (Property.Type == EPropertyType::List)
    {
        bool bFound = false;
        for (int32 Index = 0; Index < Property.List->GetNum(Value); ++Index)
        {
            bFound = RemapValue(Property.List->Element, Property.List->GetElement(Value, Index), Ids, bOnlyFind) || bFound;
        }
        return bFound;
    }
    if (Property.Type == EPropertyType::AnyOf)
    {
        FAnyValue& Any = *static_cast<FAnyValue*>(Value);
        return Any.IsSet() && RemapReferences(*Any.GetStruct(), Any.GetAddress(), Ids, bOnlyFind);
    }
    if (Property.Type != EPropertyType::EntityRef)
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

void MComponentRegistry::ValidateBehaviors(FEntity Entity)
{
    const CBehaviorListComponent* const List = Entity.FindComponent<CBehaviorListComponent>();
    for (int32 Index = 0; List != nullptr && Index < List->Behaviors.Num(); ++Index)
    {
        List->Behaviors[Index]->OnValidate();
    }
}

void MComponentRegistry::Validate(const MRegistries& AllRegistries) const
{
    const MAssetTypeRegistry& AssetTypes = AllRegistries.GetRegistry<MAssetTypeRegistry>();
    for (const FComponentType& Type : Types)
    {
        ValidateAssetTypes(*Type.Struct, AssetTypes);
    }
    for (const FStructInfo* const Struct : Structs)
    {
        ValidateAssetTypes(*Struct, AssetTypes);
    }
    for (const FStructInfo* const Struct : AllRegistries.GetRegistry<MKindRegistry>().GetStructs())
    {
        ValidateAssetTypes(*Struct, AssetTypes);
    }
}

void MComponentRegistry::ValidateAssetTypes(const FStructInfo& Struct, const MAssetTypeRegistry& AssetTypes)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        ENGINE_CHECKF(Property.AssetType.IsEmpty() || AssetTypes.FindDesc(FName::FromRuntime(Property.AssetType)) != nullptr,
            "{}::{} holds assets of the type '{}', which no linked module registers.", Struct.Name, Property.Name,
            Property.AssetType);
        const FPropertyInfo& Value = Property.List != nullptr ? Property.List->Element : Property;
        if (Value.Struct != nullptr)
        {
            ValidateAssetTypes(*Value.Struct, AssetTypes);
        }
    }
}

bool MComponentRegistry::AddSceneSettings(FEntity Settings) const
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
    const int32* const Found = TypeNames.Find(Name);
    return Found != nullptr ? &Types[*Found] : nullptr;
}

void MComponentRegistry::AddType(const FComponentType& Type)
{
    // Of two types with one name for people, the first has it
    for (const FString& Name : {FString(Type.Struct->Name), FString(Type.Struct->DisplayName), GetKey(*Type.Struct)})
    {
        if (!TypeNames.Contains(Name))
        {
            TypeNames.Add(Name, Types.Num());
        }
    }
    Types.Add(Type);

    // They point at the types, which may lie elsewhere now
    Properties.Clear();
}

TResult<const FEntityProperty*> MComponentRegistry::FindProperty(FStringView Path) const
{
    const MScopeLock Lock(PropertiesMutex);
    if (const TUniquePtr<FEntityProperty>* const Known = Properties.Find(Path))
    {
        return Known->Get();
    }
    TResult<FEntityProperty> Found = LEntityPropertiesLibrary::Parse(*this, Path);
    ENGINE_RETURN_IF_ERROR(Found);
    return Properties.Add(FString(Path), MakeUnique<FEntityProperty>(MoveTemp(*Found))).Get();
}

FComponentPart MComponentRegistry::MakePart(const FComponentType& Type, void* Object, BBehavior* Behavior, int32 Index)
{
    FComponentPart Part;
    Part.Type = &Type;
    Part.Object = Object;
    Part.Behavior = Behavior;
    Part.Index = Index;
    Part.Key = GetKey(*Type.Struct, Index);
    return Part;
}

const FComponentType* MComponentRegistry::FindPartType(FStringView Name) const
{
    int32 Index = 0;
    return FindPartType(Name, Index);
}

TArray<FComponentPart> MComponentRegistry::GetParts(FEntity Entity) const
{
    TArray<FComponentPart> Parts;
    for (const FComponentType& Type : Types)
    {
        if (void* const Component = Type.bBehavior ? nullptr : Type.Find(Entity))
        {
            Parts.Add(MakePart(Type, Component));
        }
    }
    for (BBehavior* const Behavior : Entity.GetBehaviors())
    {
        for (const FComponentType& Type : Types)
        {
            if (!Type.bBehavior || !Type.IsType(*Behavior))
            {
                continue;
            }
            Parts.Add(MakePart(Type, dynamic_cast<void*>(Behavior), Behavior, CountParts(Parts, &Type)));
            break;
        }
    }
    return Parts;
}

TOptional<FComponentPart> MComponentRegistry::FindPart(FEntity Entity, FStringView Name) const
{
    int32 Index = 0;
    const FComponentType* const Type = FindPartType(Name, Index);
    if (Type == nullptr)
    {
        return {};
    }
    if (!Type->bBehavior)
    {
        void* const Component = Index == 0 ? Type->Find(Entity) : nullptr;
        return Component != nullptr ? TOptional<FComponentPart>(MakePart(*Type, Component)) : TOptional<FComponentPart>();
    }
    int32 Left = Index;
    for (BBehavior* const Behavior : Entity.GetBehaviors())
    {
        if (Type->IsType(*Behavior) && Left-- == 0)
        {
            return MakePart(*Type, dynamic_cast<void*>(Behavior), Behavior, Index);
        }
    }
    return {};
}

TOptional<FComponentPart> MComponentRegistry::FindOrAddPart(FEntity Entity, FStringView Name) const
{
    int32 Index = 0;
    const FComponentType* const Type = FindPartType(Name, Index);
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
    for (int32 Count = CountParts(GetParts(Entity), Type); Count <= Index; ++Count)
    {
        Type->Add(Entity);
    }
    return FindPart(Entity, Name);
}

void MComponentRegistry::RemovePart(FEntity Entity, const FComponentPart& Part)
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

void MComponentRegistry::SetParts(FEntity Entity, TArrayView<const FString> Keys) const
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

    // Behaviors: when their types or order differ, all of them made again in the order of Keys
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
        const FComponentType* const Type = FindPartType(Key, Index);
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
        FindPartType(Key, Index)->Add(Entity);
    }
}

FString MComponentRegistry::GetKey(const FStructInfo& Struct)
{
    return FString(LReflectionLibrary::GetShortName(Struct.Name));
}

FString MComponentRegistry::GetDisplayName(const FComponentPart& Part)
{
    return Part.Index > 0 ? FString::Format("{} ({})", Part.Type->Struct->DisplayName, Part.Index + 1) : Part.Type->Struct->DisplayName;
}

FString MComponentRegistry::GetKey(const FStructInfo& Struct, int32 Index)
{
    return Index > 0 ? FString::Format("{}-{}", GetKey(Struct), Index + 1) : GetKey(Struct);
}

const FComponentType* MComponentRegistry::FindPartType(FStringView Name, int32& OutIndex) const
{
    // A trailing "-2" and on picks a later behavior of the type
    OutIndex = 0;
    const int32 Dash = Name.FindLastChar('-');
    if (Dash > 0 && Dash + 1 < Name.Len())
    {
        const TOptional<int32> Number = Name.Mid(Dash + 1).ToInt32();
        const FComponentType* const Type = Number.IsSet() && *Number >= 2 ? FindByAnyName(Name.Left(Dash)) : nullptr;
        if (Type != nullptr && Type->bBehavior)
        {
            OutIndex = *Number - 1;
            return Type;
        }
    }
    return FindByAnyName(Name);
}

void MComponentRegistry::PlaceSubsystemType(FSubsystemType Type)
{
    // The build registers what it finds first, so a module that registers one itself moves it
    TArray<FSubsystemType> Earlier = MoveTemp(SubsystemTypes);
    TArray<FSubsystemType> Later;
    SubsystemTypes.Clear();
    TArray<const void*> Behind = {Type.Key};
    for (FSubsystemType& Each : Earlier)
    {
        if (Each.Key == Type.Key)
        {
            continue;
        }
        const bool bLater = Each.After.ContainsByPredicate([&Behind](const void* Key) { return Behind.Contains(Key); });
        if (bLater)
        {
            ENGINE_CHECKF(!Type.After.Contains(Each.Key), "Two subsystems say that they run after each other.");
            Behind.Add(Each.Key);
        }
        (bLater ? Later : SubsystemTypes).Add(MoveTemp(Each));
    }
    SubsystemTypes.Add(MoveTemp(Type));
    for (FSubsystemType& Each : Later)
    {
        SubsystemTypes.Add(MoveTemp(Each));
    }

    // One that runs after a last one is a last one too
    for (int32 Index = 0; Index < SubsystemTypes.Num(); ++Index)
    {
        FSubsystemType& Each = SubsystemTypes[Index];
        Each.Index = Index;
        Each.bLast = Each.bLast || Each.After.ContainsByPredicate([this](const void* Key)
        {
            const FSubsystemType* const Other = FindSubsystemType(Key);
            return Other != nullptr && Other->bLast;
        });
    }
}

const FSubsystemType* MComponentRegistry::FindSubsystemType(const void* Key) const
{
    return SubsystemTypes.FindByPredicate([Key](const FSubsystemType& Subsystem)
    {
        return Subsystem.Key == Key;
    });
}

const FStructInfo* MComponentRegistry::FindStruct(FStringView Key) const
{
    const FStructInfo* const* const Found = Structs.FindByPredicate([Key](const FStructInfo* Struct)
    {
        return GetKey(*Struct) == Key;
    });
    return Found != nullptr ? *Found : nullptr;
}

const FComponentType* MComponentRegistry::FindByStruct(const FStructInfo& Struct) const
{
    return Types.FindByPredicate([&Struct](const FComponentType& Type)
    {
        return Type.Struct == &Struct;
    });
}

const FComponentType* MComponentRegistry::FindComponentType(FStringView Name) const
{
    return Types.FindByPredicate([Name](const FComponentType& Type)
    {
        return Type.Struct->Name == Name;
    });
}

int32 MComponentRegistry::CountParts(const TArray<FComponentPart>& Parts, const FComponentType* Type)
{
    int32 Count = 0;
    for (const FComponentPart& Part : Parts)
    {
        Count += Part.Type == Type ? 1 : 0;
    }
    return Count;
}
