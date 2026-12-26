#include "GameUI/Libraries/LWidgetPathsLibrary.h"

#include "Core/Strings/Libraries/LTextFormatLibrary.h"
#include "GameUI/Widgets/WWidget.h"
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
        for (const FString& Name : LTextFormatLibrary::GetPlaceholders(Node.Text))
        {
            AddName(Names, Name, EWidgetBinding::Text);
        }
        AddName(Names, Node.Value, EWidgetBinding::Number);
        AddName(Names, Node.Visible.StartsWith("!") ? FStringView(Node.Visible).Mid(1) : FStringView(Node.Visible), EWidgetBinding::Flag);
        AddName(Names, Node.Color, EWidgetBinding::Color);
        AddName(Names, Node.Follow, EWidgetBinding::Point);
        if (Node.Object.Widget != nullptr)
        {
            TArray<FWidgetBindingName> Own;
            Node.Object.Widget->AddNames(Own);
            for (const FWidgetBindingName& Name : Own)
            {
                AddName(Names, Name.Name, Name.Type);
            }
        }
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
        switch (Path.Binding.Type)
        {
        case EWidgetBinding::Text:
            if (!Bindings.Texts.Contains(Name) && !Bindings.LocalizedTexts.Contains(Name))
            {
                AddText(Path, Value, Bindings);
            }
            break;
        case EWidgetBinding::Number:
        {
            const void* const Whole = Path.Whole.Property.Type != nullptr ? FindValue(Path.Whole, World) : nullptr;
            const float Divisor = Whole != nullptr ? LEntityPropertiesLibrary::ReadNumber(Path.Whole.Property, Whole) : 1.0f;
            if (!Bindings.Numbers.Contains(Name))
            {
                Bindings.Numbers.Add(Name, Divisor != 0.0f ? LEntityPropertiesLibrary::ReadNumber(Path.Value.Property, Value) / Divisor : 0.0f);
            }
            break;
        }
        case EWidgetBinding::Flag:
            if (!Bindings.Flags.Contains(Name))
            {
                Bindings.Flags.Add(Name, LEntityPropertiesLibrary::ReadNumber(Path.Value.Property, Value) > 0.0f);
            }
            break;
        case EWidgetBinding::Color:
            if (!Bindings.Colors.Contains(Name))
            {
                Bindings.Colors.Add(Name, *static_cast<const FColor*>(Value));
            }
            break;
        case EWidgetBinding::Point:
            break;
        }
    }
}

void LWidgetPathsLibrary::AddText(const FWidgetPath& Path, const void* Value, FWidgetBindings& Bindings)
{
    const FPropertyInfo& Property = *Path.Value.Property.Steps.Last();
    if (Property.LocalizedCategory.IsEmpty())
    {
        Bindings.Texts.Add(Path.Binding.Name, ReadText(Path.Value, Value));
    }
    else
    {
        Bindings.LocalizedTexts.Add(Path.Binding.Name, FText::FromSource(*static_cast<const FString*>(Value), Property.LocalizedCategory));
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

FString LWidgetPathsLibrary::ReadText(const FWidgetSource& Source, const void* Value)
{
    switch (Source.Property.GetType())
    {
    case EPropertyType::Int32:  return FString::Format("{}", *static_cast<const int32*>(Value));
    case EPropertyType::Float:  return FString::Format("{:.0f}", *static_cast<const float*>(Value));
    case EPropertyType::Bool:   return *static_cast<const bool*>(Value) ? FString("Yes") : FString("No");
    case EPropertyType::String: return *static_cast<const FString*>(Value);
    default:                    return {};
    }
}
