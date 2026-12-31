#include "World/Libraries/LEntityPropertiesLibrary.h"

#include "Core/Reflection/Libraries/LPropertyPathsLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"

/** The names of the numbers of a vector */
static constexpr FStringView NumberNames[] = {"X", "Y", "Z"};

/** How many numbers a value of Type has that a path can name */
static int32 CountNumbers(EPropertyType Type)
{
    return Type == EPropertyType::Vector ? 3 : (Type == EPropertyType::Vector2 ? 2 : 0);
}

TResult<FPropertyTarget> LEntityPropertiesLibrary::Find(const MComponentRegistry& Types, FEntity Entity, FStringView Path)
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

    return LPropertyPathsLibrary::Find(*Part->Type->Struct, Part->Object, Path.RightChop(Names[0].Len() + 1));
}

TResult<FEntityProperty> LEntityPropertiesLibrary::Parse(const MComponentRegistry& Types, FStringView Path)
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
        const FPropertyInfo* const Step = Struct != nullptr ? LReflectionLibrary::FindProperty(*Struct, Names[Index]) : nullptr;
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

const void* LEntityPropertiesLibrary::FindValue(const FEntityProperty& Property, FEntity Entity)
{
    void* Object = nullptr;
    if (Property.Index == 0)
    {
        Object = Entity.IsValid() ? Property.Type->Find(Entity) : nullptr;
    }
    else if (Entity.IsValid())
    {
        int32 Left = Property.Index;
        for (BBehavior* const Behavior : Entity.GetBehaviors())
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

float LEntityPropertiesLibrary::ReadNumber(const FEntityProperty& Property, const void* Value)
{
    switch (Property.GetType())
    {
    case EPropertyType::Float: return *static_cast<const float*>(Value);
    case EPropertyType::Int32: return static_cast<float>(*static_cast<const int32*>(Value));
    case EPropertyType::Bool:  return *static_cast<const bool*>(Value) ? 1.0f : 0.0f;
    default:                   return 0.0f;
    }
}

TResult<const void*> LEntityPropertiesLibrary::FindShown(FEntity Entity, FStringView Path, const FEntityProperty*& OutProperty)
{
    const MComponentRegistry* const Types = Entity.IsValid() ? Entity.GetWorld()->GetComponentTypes() : nullptr;
    if (Types == nullptr)
    {
        return MakeError("No entity has {}.", Path);
    }
    const TResult<const FEntityProperty*> Property = Types->FindProperty(Path);
    ENGINE_RETURN_IF_ERROR(Property);
    OutProperty = *Property;
    const void* const Value = FindValue(*OutProperty, Entity);
    if (Value == nullptr)
    {
        return MakeError("'{}' has no {} component.", Entity.GetName(), OutProperty->Type->Struct->DisplayName);
    }
    return Value;
}

TResult<FString> LEntityPropertiesLibrary::ReadText(FEntity Entity, FStringView Path)
{
    const FEntityProperty* Property = nullptr;
    const TResult<const void*> Value = FindShown(Entity, Path, Property);
    ENGINE_RETURN_IF_ERROR(Value);
    switch (Property->GetType())
    {
    case EPropertyType::Float:  return FString::Format("{}", *static_cast<const float*>(*Value));
    case EPropertyType::String: return FString(*static_cast<const FString*>(*Value));
    case EPropertyType::Enum:
    {
        const FEnumInfo& Enum = *Property->Steps.Last()->Enum;
        const int32 Index = Enum.Find(Enum.GetValue(*Value));
        return Index != IndexNone ? FString(Enum.Names[Index]) : FString();
    }
    default: return LPropertyTextLibrary::WriteValue(*Property->Steps.Last(), *Value);
    }
}

TResult<bool> LEntityPropertiesLibrary::Compare(FEntity Entity, FStringView Path, EComparison How, FStringView Than)
{
    const FEntityProperty* Property = nullptr;
    const TResult<const void*> Value = FindShown(Entity, Path, Property);
    ENGINE_RETURN_IF_ERROR(Value);

    // Rules ask in every step, and most of them about a number or a switch, which need no text
    const EPropertyType Type = Property->GetType();
    if (Type == EPropertyType::Bool)
    {
        return Compare(*static_cast<const bool*>(*Value) ? FStringView("true") : FStringView("false"), How, Than);
    }
    if (Type == EPropertyType::Float || Type == EPropertyType::Int32)
    {
        if (const TOptional<double> Limit = Than.TrimStartAndEnd().ToDouble(); Limit.IsSet())
        {
            return Compare(ReadNumber(*Property, *Value), How, static_cast<float>(*Limit));
        }
    }
    const TResult<FString> Text = ReadText(Entity, Path);
    ENGINE_RETURN_IF_ERROR(Text);
    return Compare(*Text, How, Than);
}

TResult<void> LEntityPropertiesLibrary::WriteText(FEntity Entity, FStringView Path, FStringView Text)
{
    const FEntityProperty* Property = nullptr;
    const TResult<const void*> Found = FindShown(Entity, Path, Property);
    ENGINE_RETURN_IF_ERROR(Found);

    // The entity is not const, so neither is what it holds
    void* const Value = const_cast<void*>(*Found);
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
        const float Clamped = LMathLibrary::Min(LMathLibrary::Max(*Number, Info.ClampMin.Get(*Number)), Info.ClampMax.Get(*Number));
        if (Property->GetType() == EPropertyType::Float)
        {
            *static_cast<float*>(Value) = Clamped;
        }
        else
        {
            *static_cast<int32*>(Value) = LMathLibrary::RoundToInt(Clamped);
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
        ENGINE_RETURN_IF_ERROR(LPropertyTextLibrary::ReadValue(*Property->Steps.Last(), Value, Trimmed));
        break;
    }
    Entity.MarkChanged();
    MComponentRegistry::ValidateBehaviors(Entity);
    return {};
}

bool LEntityPropertiesLibrary::Compare(FStringView Value, EComparison How, FStringView Than)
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

bool LEntityPropertiesLibrary::Compare(float Value, EComparison How, float Than)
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

TArray<FString> LEntityPropertiesLibrary::GetPaths(const MComponentRegistry& Types, bool bVectors)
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

void LEntityPropertiesLibrary::AddPaths(TArray<FString>& Paths, const FStructInfo& Struct, FStringView Prefix, bool bVectors)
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
