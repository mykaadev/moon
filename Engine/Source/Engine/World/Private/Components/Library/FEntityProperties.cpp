#include "Components/Library/FEntityProperties.h"

#include "Components/MComponentRegistry.h"
#include "Reflection/Library/FPropertyPaths.h"
#include "Reflection/Library/FPropertyText.h"
#include "World/MBehavior.h"
#include "World/MWorld.h"

/** The names of the numbers of a vector */
static constexpr FStringView NumberNames[] = {"X", "Y", "Z"};

/** How many numbers a value of Type has that a path can name */
static int32 CountNumbers(EPropertyType Type)
{
    return Type == EPropertyType::Vector ? 3 : (Type == EPropertyType::Vector2 ? 2 : 0);
}

TResult<FPropertyTarget> FEntityProperties::Find(const MComponentRegistry& Types, MEntity Entity, FStringView Path)
{
    const TArray<FString> Names = FString(Path).Split(".");
    if (Names.Num() < 2)
    {
        return MakeError("'{}' must name a component and a property, such as Sprite.Tint.", Path);
    }
    const TOptional<FComponentPart> Part = Types.FindPart(Entity, Names[0]);
    if (!Part.IsSet())
    {
        return Types.FindPartType(Names[0]) == nullptr
            ? MakeError("No registered component is named '{}'.", Names[0])
            : MakeError("'{}' has no {} component.", Entity.GetName(), Names[0]);
    }

    return FPropertyPaths::Find(*Part->Type->Struct, Part->Object, Path.RightChop(Names[0].Len() + 1));
}

TResult<FEntityProperty> FEntityProperties::Parse(const MComponentRegistry& Types, FStringView Path)
{
    const TArray<FString> Names = FString(Path.TrimStartAndEnd()).Split(".");
    if (Names.Num() < 2)
    {
        return MakeError("'{}' must name a component and a property, such as Sprite.Tint.", Path);
    }
    FEntityProperty Property;
    Property.Type = Types.FindPartType(Names[0], Property.Index);
    if (Property.Type == nullptr)
    {
        return MakeError("No registered component is named '{}'.", Names[0]);
    }
    const FStructInfo* Struct = Property.Type->Struct;
    for (int32 Index = 1; Index < Names.Num(); ++Index)
    {
        const FPropertyInfo* const Step = Struct != nullptr ? FReflection::FindProperty(*Struct, Names[Index]) : nullptr;
        if (Step == nullptr)
        {
            // The last name can be that of one number
            const int32 Count = Property.Steps.IsEmpty() ? 0 : CountNumbers(Property.Steps.Last()->Type);
            for (int32 Number = 0; Index == Names.Num() - 1 && Number < Count; ++Number)
            {
                Property.Number = Names[Index] == NumberNames[Number] ? Number : Property.Number;
            }
            if (Property.Number != IndexNone)
            {
                break;
            }
            return MakeError("{} has no '{}'.", Names[Index - 1], Names[Index]);
        }
        Property.Steps.Add(Step);
        Struct = Step->Struct;
    }
    return Property;
}

const void* FEntityProperties::FindValue(const FEntityProperty& Property, MEntity Entity)
{
    void* Object = nullptr;
    if (Property.Index == 0)
    {
        Object = Entity.IsValid() ? Property.Type->Find(Entity) : nullptr;
    }
    else if (Entity.IsValid())
    {
        int32 Left = Property.Index;
        for (MBehavior* const Behavior : Entity.GetBehaviors())
        {
            if (Property.Type->IsType(*Behavior) && Left-- == 0)
            {
                Object = dynamic_cast<void*>(Behavior);
                break;
            }
        }
    }
    for (const FPropertyInfo* const Step : Property.Steps)
    {
        Object = Object != nullptr ? Step->GetAddress(Object) : nullptr;
    }
    return Object != nullptr && Property.Number != IndexNone ? static_cast<const float*>(Object) + Property.Number : Object;
}

float FEntityProperties::ReadNumber(const FEntityProperty& Property, const void* Value)
{
    switch (Property.GetType())
    {
    case EPropertyType::Float: return *static_cast<const float*>(Value);
    case EPropertyType::Int32: return static_cast<float>(*static_cast<const int32*>(Value));
    case EPropertyType::Bool:  return *static_cast<const bool*>(Value) ? 1.0f : 0.0f;
    default:                   return 0.0f;
    }
}

TResult<FString> FEntityProperties::ReadText(MEntity Entity, FStringView Path)
{
    const MComponentRegistry* const Types = Entity.IsValid() ? Entity.GetWorld()->GetComponentTypes() : nullptr;
    if (Types == nullptr)
    {
        return MakeError("No entity has {}.", Path);
    }
    const TResult<FEntityProperty> Property = Parse(*Types, Path);
    ENGINE_RETURN_IF_ERROR(Property);
    const void* const Value = FindValue(*Property, Entity);
    if (Value == nullptr)
    {
        return MakeError("'{}' has no {} component.", Entity.GetName(), Property->Type->Struct->DisplayName);
    }
    switch (Property->GetType())
    {
    case EPropertyType::Float:  return FString::Format("{}", *static_cast<const float*>(Value));
    case EPropertyType::String: return FString(*static_cast<const FString*>(Value));
    case EPropertyType::Enum:
    {
        const FEnumInfo& Enum = *Property->Steps.Last()->Enum;
        const int32 Index = Enum.Find(Enum.GetValue(Value));
        return Index != IndexNone ? FString(Enum.Names[Index]) : FString();
    }
    default: return FPropertyText::WriteValue(*Property->Steps.Last(), Value);
    }
}

TResult<void> FEntityProperties::WriteText(MEntity Entity, FStringView Path, FStringView Text)
{
    const MComponentRegistry* const Types = Entity.IsValid() ? Entity.GetWorld()->GetComponentTypes() : nullptr;
    if (Types == nullptr)
    {
        return MakeError("No entity has {}.", Path);
    }
    const TResult<FEntityProperty> Property = Parse(*Types, Path);
    ENGINE_RETURN_IF_ERROR(Property);

    // The entity is not const, so neither is what it holds
    void* const Value = const_cast<void*>(FindValue(*Property, Entity));
    if (Value == nullptr)
    {
        return MakeError("'{}' has no {} component.", Entity.GetName(), Property->Type->Struct->DisplayName);
    }
    const FString Trimmed(Text.TrimStartAndEnd());
    switch (Property->GetType())
    {
    case EPropertyType::Float:
    case EPropertyType::Int32:
    {
        const TOptional<float> Number = Trimmed.ToFloat();
        if (!Number.IsSet())
        {
            return MakeError("{} is a number, not '{}'.", Path, Text);
        }
        const FPropertyInfo& Info = *Property->Steps.Last();
        const float Clamped = FMath::Min(FMath::Max(*Number, Info.ClampMin.Get(*Number)), Info.ClampMax.Get(*Number));
        if (Property->GetType() == EPropertyType::Float)
        {
            *static_cast<float*>(Value) = Clamped;
        }
        else
        {
            *static_cast<int32*>(Value) = FMath::RoundToInt(Clamped);
        }
        break;
    }
    case EPropertyType::String:
        *static_cast<FString*>(Value) = FString(Text);
        break;
    case EPropertyType::Enum:
    {
        const FEnumInfo& Enum = *Property->Steps.Last()->Enum;
        const int32 Index = Enum.Names.IndexOfByPredicate([&Trimmed](const FString& Name) { return Name.View().Equals(Trimmed, ECaseSensitivity::Insensitive); });
        if (Index == IndexNone)
        {
            return MakeError("{} has no value '{}'.", Path, Text);
        }
        Enum.SetValue(Value, Enum.Values[Index]);
        break;
    }
    default:
        ENGINE_RETURN_IF_ERROR(FPropertyText::ReadValue(*Property->Steps.Last(), Value, Trimmed));
        break;
    }
    Entity.MarkChanged();
    MComponentRegistry::ValidateBehaviors(Entity);
    return {};
}

bool FEntityProperties::Compare(FStringView Value, EComparison How, FStringView Than)
{
    // Numbers compare as the floats that most properties are, so that 0.1 in a file is 0.1 here
    const TOptional<double> Number = Value.TrimStartAndEnd().ToDouble();
    const TOptional<double> Limit = Than.TrimStartAndEnd().ToDouble();
    if (Number.IsSet() && Limit.IsSet())
    {
        return Compare(static_cast<float>(*Number), How, static_cast<float>(*Limit));
    }
    const bool bEqual = Value.TrimStartAndEnd().Equals(Than.TrimStartAndEnd(), ECaseSensitivity::Insensitive);
    return How == EComparison::Equal ? bEqual : How == EComparison::NotEqual && !bEqual;
}

bool FEntityProperties::Compare(float Value, EComparison How, float Than)
{
    switch (How)
    {
    case EComparison::Equal:    return Value == Than;
    case EComparison::NotEqual: return Value != Than;
    case EComparison::More:     return Value > Than;
    case EComparison::Less:     return Value < Than;
    case EComparison::AtLeast:  return Value >= Than;
    case EComparison::AtMost:   return Value <= Than;
    }
    return false;
}

TArray<FString> FEntityProperties::GetPaths(const MComponentRegistry& Types, bool bVectors)
{
    TArray<FString> Paths;
    for (const FComponentType& Type : Types.GetTypes())
    {
        // The settings of a scene lie on an entity of their own
        if (!Type.bSceneSettings)
        {
            AddPaths(Paths, *Type.Struct, MComponentRegistry::GetKey(*Type.Struct), bVectors);
        }
    }
    return Paths;
}

void FEntityProperties::AddPaths(TArray<FString>& Paths, const FStructInfo& Struct, FStringView Prefix, bool bVectors)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        const FString Path = FString::Format("{}.{}", Prefix, Property.Name);
        const int32 Numbers = CountNumbers(Property.Type);
        if (!Property.bVisible)
        {
            continue;
        }
        if (Property.Type == EPropertyType::Struct)
        {
            AddPaths(Paths, *Property.Struct, Path, bVectors);
        }
        if (bVectors && Numbers > 0)
        {
            Paths.Add(Path);
        }
        for (int32 Index = 0; Index < Numbers; ++Index)
        {
            Paths.Add(FString::Format("{}.{}", Path, NumberNames[Index]));
        }
        if (Property.Type == EPropertyType::Bool || Property.Type == EPropertyType::Int32 || Property.Type == EPropertyType::Float
            || Property.Type == EPropertyType::String || Property.Type == EPropertyType::Name || Property.Type == EPropertyType::Enum)
        {
            Paths.Add(Path);
        }
    }
}
