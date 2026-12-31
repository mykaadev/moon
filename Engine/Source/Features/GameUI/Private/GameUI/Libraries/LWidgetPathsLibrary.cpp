#include "GameUI/Libraries/LWidgetPathsLibrary.h"

#include "Core/Strings/Libraries/LTextFormatLibrary.h"
#include "World/Components/CNameComponent.h"
#include "World/Libraries/LEntityPropertiesLibrary.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"

// Drawings between two searches of the whole world for a component that nothing has
static constexpr int32 WaitAfterMiss = 15;

TArray<FWidgetBindingName> LWidgetPathsLibrary::GetNames(const FWidgetTree& Tree)
{
    TArray<FWidgetBindingName> Names;
    for (const FWidgetNode& Node : Tree.Nodes)
    {
        const FString* const Words = Node.FindText();
        for (const FString& Name : Words != nullptr ? LTextFormatLibrary::GetPlaceholders(*Words) : TArray<FString>())
        {
            AddName(Names, Name, EWidgetBinding::Text);
        }
        if (Node.What.IsSet())
        {
            TArray<FWidgetBindingName> Own;
            Node.What.Get()->AddNames(Own);
            for (const FWidgetBindingName& Name : Own)
            {
                AddName(Names, Name.Name, Name.Type);
            }
        }
        AddName(Names, Node.Visible.StartsWith("!") ? FStringView(Node.Visible).Mid(1) : FStringView(Node.Visible), EWidgetBinding::Flag);
        AddName(Names, Node.Color, EWidgetBinding::Color);
        AddName(Names, Node.Follow, EWidgetBinding::Point);
    }
    return Names;
}

void LWidgetPathsLibrary::AddName(TArray<FWidgetBindingName>& Names, FStringView Name, EWidgetBinding Type)
{
    const bool bKnown = Names.ContainsByPredicate([Name, Type](const FWidgetBindingName& Known)
    {
        return Known.Type == Type && Known.Name == Name;
    });
    if (!Name.IsEmpty() && !bKnown)
    {
        Names.Emplace(Name, Type);
    }
}

TResult<TOptional<FWidgetPath>> LWidgetPathsLibrary::Parse(const FWidgetBindingName& Binding, const MComponentRegistry& Types)
{
    FWidgetPath Path;
    Path.Binding = Binding;
    const FStringView Name = Binding.Name;
    const int32 Slash = Binding.Type == EWidgetBinding::Number ? Name.FindChar('/') : IndexNone;
    const TResult<FWidgetSource> Value = ParseSource(Slash == IndexNone ? Name : Name.Left(Slash), Types);
    ENGINE_RETURN_IF_ERROR(Value);
    Path.Value = *Value;
    if (Path.Value.Property.Type == nullptr)
    {
        return TOptional<FWidgetPath>();
    }
    ENGINE_RETURN_IF_ERROR(CheckType(Path.Value, Binding.Type, Name));
    if (Slash != IndexNone)
    {
        const TResult<FWidgetSource> Whole = ParseSource(Name.Mid(Slash + 1), Types);
        ENGINE_RETURN_IF_ERROR(Whole);
        Path.Whole = *Whole;
        if (Path.Whole.Property.Type == nullptr)
        {
            return MakeError("No component has '{}'.", Name.Mid(Slash + 1).TrimStart());
        }
        ENGINE_RETURN_IF_ERROR(CheckType(Path.Whole, Binding.Type, Name));
    }
    return TOptional<FWidgetPath>(Path);
}

TResult<FWidgetSource> LWidgetPathsLibrary::ParseSource(FStringView Text, const MComponentRegistry& Types)
{
    // A name that starts with no component is one that the game's code gives
    FWidgetSource Source;
    const FStringView Path = Text.TrimStartAndEnd();
    const int32 Dot = Path.FindChar('.');
    if (Dot != IndexNone && Types.FindPartType(Path.Left(Dot)) != nullptr)
    {
        const TResult<FEntityProperty> Property = LEntityPropertiesLibrary::Parse(Types, Path);
        ENGINE_RETURN_IF_ERROR(Property);
        Source.Property = *Property;
    }
    return Source;
}

TResult<void> LWidgetPathsLibrary::CheckType(const FWidgetSource& Source, EWidgetBinding Type, FStringView Name)
{
    const EPropertyType Held = Source.Property.GetType();
    const bool bNumber = Held == EPropertyType::Float || Held == EPropertyType::Int32;
    switch (Type)
    {
    case EWidgetBinding::Text:
        return bNumber || Held == EPropertyType::String || Held == EPropertyType::Bool
            ? TResult<void>()
            : MakeError("{} is neither a text nor a number.", Name);
    case EWidgetBinding::Number:
        return bNumber ? TResult<void>() : MakeError("{} is not a number.", Name);
    case EWidgetBinding::Flag:
        return bNumber || Held == EPropertyType::Bool ? TResult<void>() : MakeError("{} is not true or false.", Name);
    case EWidgetBinding::Color:
        return Held == EPropertyType::Color ? TResult<void>() : MakeError("{} is not a color.", Name);
    case EWidgetBinding::Image:
        return Held == EPropertyType::AssetId ? TResult<void>() : MakeError("{} is not an asset.", Name);
    case EWidgetBinding::List:
        return Held == EPropertyType::List ? TResult<void>() : MakeError("{} is not a list.", Name);
    case EWidgetBinding::Point:
        break;
    }
    return MakeError("{}: only the game's code gives a point.", Name);
}

void LWidgetPathsLibrary::AddValues(TArray<FWidgetPath>& Paths, MWorld& World, FWidgetBindings& Bindings)
{
    for (FWidgetPath& Path : Paths)
    {
        const void* const Value = FindValue(Path.Value, World);
        if (Value == nullptr)
        {
            continue;
        }
        const FString& Name = Path.Binding.Name;
        const FEntityProperty& Property = Path.Value.Property;
        switch (Path.Binding.Type)
        {
        case EWidgetBinding::Text:
            if (Property.Number != IndexNone)
            {
                Bindings.Texts.Add(Name, ReadText(EPropertyType::Float, Value));
            }
            else
            {
                AddText(Name, *Property.Steps.Last(), Value, Bindings);
            }
            break;
        case EWidgetBinding::Number:
        {
            const void* const Whole = Path.Whole.Property.Type != nullptr ? FindValue(Path.Whole, World) : nullptr;
            const float Divisor = Whole != nullptr ? LEntityPropertiesLibrary::ReadNumber(Path.Whole.Property, Whole) : 1.0f;
            Bindings.Numbers.Add(Name, Divisor != 0.0f ? LEntityPropertiesLibrary::ReadNumber(Property, Value) / Divisor : 0.0f);
            break;
        }
        case EWidgetBinding::Flag:
            Bindings.Flags.Add(Name, LEntityPropertiesLibrary::ReadNumber(Property, Value) > 0.0f);
            break;
        case EWidgetBinding::Color:
            Bindings.Colors.Add(Name, *static_cast<const FColor*>(Value));
            break;
        case EWidgetBinding::Image:
            Bindings.Images.Add(Name, *static_cast<const FAssetId*>(Value));
            break;
        case EWidgetBinding::List:
            AddList(Name, *Property.Steps.Last(), Value, Bindings);
            break;
        case EWidgetBinding::Point:
            break;
        }
    }
}

void LWidgetPathsLibrary::AddText(FStringView Name, const FPropertyInfo& Property, const void* Value, FWidgetBindings& Bindings)
{
    if (Property.LocalizedCategory.IsEmpty())
    {
        Bindings.Texts.Add(FString(Name), ReadText(Property.Type, Value));
    }
    else
    {
        Bindings.LocalizedTexts.Add(FString(Name), FText::FromSource(*static_cast<const FString*>(Value), Property.LocalizedCategory));
    }
}

void LWidgetPathsLibrary::AddList(FStringView Name, const FPropertyInfo& Property, const void* Value, FWidgetBindings& Bindings)
{
    // The functions of a list take one that can change, and these only read it
    void* const List = const_cast<void*>(Value);
    TArray<FWidgetBindings> Items;
    Items.SetNum(Property.List->GetNum(List));
    for (int32 Index = 0; Index < Items.Num(); ++Index)
    {
        const FPropertyInfo& Element = Property.List->Element;
        AddAll(Element.Type == EPropertyType::Struct ? "" : "Value", Element, Property.List->GetElement(List, Index), Items[Index]);
    }
    Bindings.Lists.Add(FString(Name), MoveTemp(Items));
}

void LWidgetPathsLibrary::AddAll(FStringView Name, const FPropertyInfo& Property, const void* Value, FWidgetBindings& Bindings)
{
    switch (Property.Type)
    {
    case EPropertyType::Bool:
        Bindings.Flags.Add(FString(Name), *static_cast<const bool*>(Value));
        break;
    case EPropertyType::Int32:
        Bindings.Numbers.Add(FString(Name), static_cast<float>(*static_cast<const int32*>(Value)));
        AddText(Name, Property, Value, Bindings);
        break;
    case EPropertyType::Float:
        Bindings.Numbers.Add(FString(Name), *static_cast<const float*>(Value));
        AddText(Name, Property, Value, Bindings);
        break;
    case EPropertyType::String:
        AddText(Name, Property, Value, Bindings);
        break;
    case EPropertyType::Color:
        Bindings.Colors.Add(FString(Name), *static_cast<const FColor*>(Value));
        break;
    case EPropertyType::AssetId:
        Bindings.Images.Add(FString(Name), *static_cast<const FAssetId*>(Value));
        break;
    case EPropertyType::List:
        AddList(Name, Property, Value, Bindings);
        break;
    case EPropertyType::Struct:
        for (const FPropertyInfo& Part : Property.Struct->Properties)
        {
            AddAll(Name.IsEmpty() ? Part.Name : FString::Format("{}.{}", Name, Part.Name), Part, Part.GetAddress(const_cast<void*>(Value)), Bindings);
        }
        break;
    default:
        break;
    }
}

const void* LWidgetPathsLibrary::FindValue(FWidgetSource& Source, MWorld& World)
{
    // The entity of the last frame, or else the first one that has the component
    const void* Value = Source.Entity.GetWorld() == &World ? LEntityPropertiesLibrary::FindValue(Source.Property, Source.Entity) : nullptr;
    if (Value == nullptr && Source.Wait > 0)
    {
        --Source.Wait;
        return nullptr;
    }
    if (Value == nullptr)
    {
        World.Each<CNameComponent>([&Value, &Source](FEntity Entity, const CNameComponent&)
        {
            if (Value == nullptr)
            {
                Value = LEntityPropertiesLibrary::FindValue(Source.Property, Entity);
                Source.Entity = Entity;
            }
        });
    }
    Source.Wait = Value == nullptr ? WaitAfterMiss : 0;
    return Value;
}

FString LWidgetPathsLibrary::ReadText(EPropertyType Type, const void* Value)
{
    switch (Type)
    {
    case EPropertyType::Int32:  return FString::Format("{}", *static_cast<const int32*>(Value));
    case EPropertyType::Float:  return FString::Format("{:.0f}", *static_cast<const float*>(Value));
    case EPropertyType::Bool:   return *static_cast<const bool*>(Value) ? FString("Yes") : FString("No");
    case EPropertyType::String: return *static_cast<const FString*>(Value);
    default:                    return {};
    }
}
