#include "Reflection/Library/FPropertyText.h"

#include <toml.hpp>

#include <charconv>
#include <cstdio>
#include <optional>
#include <string>

// Reads property values from parsed TOML
class FPropertyTomlReader final
{
public: // Functions
    FPropertyTomlReader() = delete;

    /** Reads the properties of Struct from Table into Object; Path names the keys in errors */
    [[nodiscard]] static TResult<void> ReadProperties(const FStructInfo& Struct, void* Object, const toml::table& Table, FStringView Path)
    {
        for (const FPropertyInfo& Property : Struct.Properties)
        {
            if (Property.bTransient)
            {
                continue;
            }
            const toml::node* Node = Table.get(Property.Name.ToStdString());
            if (Node == nullptr && !Property.Redirect.IsEmpty())
            {
                Node = Table.get(Property.Redirect.ToStdString());
            }
            if (Node == nullptr)
            {
                continue;
            }
            const FString Key = Path.IsEmpty() ? Property.Name : FString::Format("{}.{}", Path, Property.Name);
            if (const TResult<void> Read = ReadValue(Property, Property.GetAddress(Object), *Node, Key); Read.IsError())
            {
                return Read;
            }
        }
        return {};
    }

    /** Reads one value of Property from Node into Value */
    [[nodiscard]] static TResult<void> ReadValue(const FPropertyInfo& Property, void* Value, const toml::node& Node, FStringView Key)
    {
        switch (Property.Kind)
        {
        case EPropertyKind::Bool:
            if (const std::optional<bool> Read = Node.value_exact<bool>())
            {
                *static_cast<bool*>(Value) = *Read;
                return {};
            }
            return MakeError("{} must be true or false.", Key);
        case EPropertyKind::Int32:
            if (const std::optional<int64_t> Read = Node.value_exact<int64_t>(); Read && *Read >= INT32_MIN && *Read <= INT32_MAX)
            {
                *static_cast<int32*>(Value) = static_cast<int32>(*Read);
                return {};
            }
            return MakeError("{} must be a whole number between {} and {}.", Key, INT32_MIN, INT32_MAX);
        case EPropertyKind::Float:
            if (const std::optional<double> Read = Node.value<double>())
            {
                *static_cast<float*>(Value) = ToFloat(*Read);
                return {};
            }
            return MakeError("{} must be a number.", Key);
        case EPropertyKind::String:
            if (const std::optional<std::string> Read = Node.value_exact<std::string>())
            {
                *static_cast<FString*>(Value) = FString(*Read);
                return {};
            }
            return MakeError("{} must be text in quotes.", Key);
        case EPropertyKind::Vector2:
            return ReadNumbers(&static_cast<FVector2*>(Value)->X, 2, Node, Key);
        case EPropertyKind::Vector:
            return ReadNumbers(&static_cast<FVector*>(Value)->X, 3, Node, Key);
        case EPropertyKind::Rotation:
            return ReadNumbers(&static_cast<FQuat*>(Value)->X, 4, Node, Key);
        case EPropertyKind::Color:
            if (const std::optional<std::string> Read = Node.value_exact<std::string>())
            {
                if (const TOptional<FColor> Color = ParseColor(FStringView(*Read)))
                {
                    *static_cast<FColor*>(Value) = Color.GetValue();
                    return {};
                }
            }
            return MakeError("{} must be a color such as \"#FFFFFFFF\".", Key);
        case EPropertyKind::AssetId:
        case EPropertyKind::EntityRef:
            if (const std::optional<std::string> Read = Node.value_exact<std::string>(); Read && Property.FromText != nullptr && Property.FromText(Value, FStringView(*Read)))
            {
                return {};
            }
            return MakeError("{} must be {} id in quotes, such as \"8cf913e2-72b4-4c3a-9218-093f128ead01\".", Key, Property.Kind == EPropertyKind::AssetId ? "an asset" : "an entity");
        case EPropertyKind::Enum:
            if (const std::optional<std::string> Read = Node.value_exact<std::string>())
            {
                const int32 Found = Property.Enum->FindName(FStringView(*Read));
                if (Found != IndexNone)
                {
                    Property.Enum->SetValue(Value, Property.Enum->Values[Found]);
                    return {};
                }
            }
            else if (const std::optional<int64_t> Number = Node.value_exact<int64_t>())
            {
                Property.Enum->SetValue(Value, *Number);
                return {};
            }
            return MakeError("{} must be one of: {}.", Key, FString::Join(Property.Enum->Names, ", "));
        case EPropertyKind::Struct:
            if (const toml::table* const Table = Node.as_table())
            {
                return ReadProperties(*Property.Struct, Value, *Table, Key);
            }
            return MakeError("{} must be a table of values.", Key);
        }
        return {};
    }

    /** Reads an array of Count numbers from Node into Values */
    [[nodiscard]] static TResult<void> ReadNumbers(float* Values, int32 Count, const toml::node& Node, FStringView Key)
    {
        const toml::array* const Array = Node.as_array();
        if (Array == nullptr || static_cast<int32>(Array->size()) != Count)
        {
            return MakeError("{} must be an array of {} numbers.", Key, Count);
        }
        // All the numbers are read before any is set
        float Read[4] = {};
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const std::optional<double> Number = (*Array)[static_cast<size_t>(Index)].value<double>();
            if (!Number)
            {
                return MakeError("{} must be an array of {} numbers.", Key, Count);
            }
            Read[Index] = ToFloat(*Number);
        }
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Values[Index] = Read[Index];
        }
        return {};
    }

private:
    /**
     * The float that the text of Number names. The reader gives every number as a double, and
     * narrowing a double to a float rounds a second time, which misses by one bit for a few
     * values. The double's shortest text is the text that was read, and reading it as a float
     * rounds once
     */
    [[nodiscard]] static float ToFloat(double Number)
    {
        char Buffer[40];
        const std::to_chars_result Written = std::to_chars(Buffer, Buffer + sizeof(Buffer), Number);
        float Result = static_cast<float>(Number);
        const std::from_chars_result Read = std::from_chars(Buffer, Written.ptr, Result);
        return Read.ec == std::errc() ? Result : static_cast<float>(Number);
    }

    /** A color from "#RRGGBB" or "#RRGGBBAA" */
    [[nodiscard]] static TOptional<FColor> ParseColor(FStringView Text)
    {
        if (!Text.StartsWith("#") || (Text.Len() != 7 && Text.Len() != 9))
        {
            return {};
        }
        uint8 Channels[4] = {0, 0, 0, 255};
        for (int32 Channel = 0; Channel * 2 + 1 < Text.Len(); ++Channel)
        {
            const char* const First = Text.GetData() + 1 + Channel * 2;
            unsigned int Byte = 0;
            if (std::from_chars(First, First + 2, Byte, 16).ptr != First + 2)
            {
                return {};
            }
            Channels[Channel] = static_cast<uint8>(Byte);
        }
        return FColor{Channels[0], Channels[1], Channels[2], Channels[3]};
    }
};

FString FPropertyText::Write(const FStructInfo& Struct, const void* Object, bool bForSaveGame)
{
    FString Out;
    WriteProperties(Struct, Object, Struct.Defaults, "", bForSaveGame, Out);
    return Out;
}

FString FPropertyText::WriteDifferences(const FStructInfo& Struct, const void* Object, const void* Base)
{
    FString Out;
    WriteProperties(Struct, Object, Base, "", false, Out);
    return Out;
}

void FPropertyText::WriteProperties(const FStructInfo& Struct, const void* Object, const void* Defaults, FStringView Prefix, bool bForSaveGame, FString& Out)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (Property.bTransient || (Property.bSaveGame && !bForSaveGame) || FReflection::IsEqual(Property, Object, Defaults))
        {
            continue;
        }
        const void* const Value = Property.GetAddress(const_cast<void*>(Object));
        const FString Key = FString::Format("{}{}", Prefix, Property.Name);
        if (Property.Kind == EPropertyKind::Struct)
        {
            WriteProperties(*Property.Struct, Value, Property.GetAddress(const_cast<void*>(Defaults)), FString::Format("{}.", Key), bForSaveGame, Out);
            continue;
        }
        Out.Append(FString::Format("{} = {}\n", Key, WriteValue(Property, Value)));
    }
}

FString FPropertyText::WriteValue(const FPropertyInfo& Property, const void* Value)
{
    switch (Property.Kind)
    {
    case EPropertyKind::Bool:
        return *static_cast<const bool*>(Value) ? FString("true") : FString("false");
    case EPropertyKind::Int32:
        return FString::Format("{}", *static_cast<const int32*>(Value));
    case EPropertyKind::Float:
        return FormatFloat(*static_cast<const float*>(Value));
    case EPropertyKind::String:
        return Quote(*static_cast<const FString*>(Value));
    case EPropertyKind::Vector2:
    {
        const FVector2& Vector = *static_cast<const FVector2*>(Value);
        return FString::Format("[{}, {}]", FormatFloat(Vector.X), FormatFloat(Vector.Y));
    }
    case EPropertyKind::Vector:
    {
        const FVector& Vector = *static_cast<const FVector*>(Value);
        return FString::Format("[{}, {}, {}]", FormatFloat(Vector.X), FormatFloat(Vector.Y), FormatFloat(Vector.Z));
    }
    case EPropertyKind::Rotation:
    {
        const FQuat& Rotation = *static_cast<const FQuat*>(Value);
        return FString::Format("[{}, {}, {}, {}]", FormatFloat(Rotation.X), FormatFloat(Rotation.Y), FormatFloat(Rotation.Z), FormatFloat(Rotation.W));
    }
    case EPropertyKind::Color:
    {
        const FColor& Color = *static_cast<const FColor*>(Value);
        return FString::Format("\"#{:02X}{:02X}{:02X}{:02X}\"", Color.R, Color.G, Color.B, Color.A);
    }
    case EPropertyKind::AssetId:
    case EPropertyKind::EntityRef:
        return Quote(Property.ToText != nullptr ? Property.ToText(Value) : FString());
    case EPropertyKind::Enum:
    {
        // The value's name; a number that the enum does not name stays a number
        const int64 Number = Property.Enum->GetValue(Value);
        const int32 Found = Property.Enum->Find(Number);
        return Found != IndexNone ? Quote(Property.Enum->Names[Found]) : FString::Format("{}", Number);
    }
    case EPropertyKind::Struct:
        return FString();
    }
    return FString();
}

TResult<void> FPropertyText::Read(const FStructInfo& Struct, void* Object, FStringView Document, FStringView TableName)
{
    const toml::parse_result Parsed = toml::parse(std::string_view(Document.GetData(), static_cast<size_t>(Document.Len())));
    if (!Parsed)
    {
        return MakeError("The text is not TOML: line {}: {}.", Parsed.error().source().begin.line, Parsed.error().description());
    }
    const toml::table* Table = &Parsed.table();
    if (!TableName.IsEmpty())
    {
        Table = Parsed.table().at_path(TableName.ToStdView()).as_table();
        if (Table == nullptr)
        {
            return MakeError("There is no table [{}].", TableName);
        }
    }
    return FPropertyTomlReader::ReadProperties(Struct, Object, *Table, "");
}

TResult<void> FPropertyText::ReadValue(const FPropertyInfo& Property, void* Value, FStringView Text)
{
    // The value parses as the right side of a key
    const std::string Line = std::string("Value = ") + std::string(Text.ToStdView());
    const toml::parse_result Parsed = toml::parse(Line);
    const toml::node* const Node = Parsed ? Parsed.table().get("Value") : nullptr;
    if (Node == nullptr || Parsed.table().size() != 1)
    {
        return MakeError("'{}' is not a value for {}.", Text, Property.Name);
    }
    return FPropertyTomlReader::ReadValue(Property, Value, *Node, Property.Name);
}

TResult<TArray<FString>> FPropertyText::GetTableNames(FStringView Document, FStringView Under)
{
    const toml::parse_result Parsed = toml::parse(std::string_view(Document.GetData(), static_cast<size_t>(Document.Len())));
    if (!Parsed)
    {
        return MakeError("The text is not TOML: line {}: {}.", Parsed.error().source().begin.line, Parsed.error().description());
    }
    const toml::table* const Table = Under.IsEmpty() ? &Parsed.table() : Parsed.table().at_path(Under.ToStdView()).as_table();
    TArray<FString> Names;
    if (Table == nullptr)
    {
        return Names;
    }
    for (const auto& [Key, Node] : *Table)
    {
        if (Node.is_table())
        {
            Names.Add(FString(std::string(Key.str())));
        }
    }
    Names.Sort();
    return Names;
}

FString FPropertyText::FormatFloat(float Value)
{
    char Buffer[32];
    const std::to_chars_result Written = std::to_chars(Buffer, Buffer + sizeof(Buffer), Value);
    FString Text(FStringView(Buffer, static_cast<int32>(Written.ptr - Buffer)));

    // TOML reads a number without a point or an exponent as a whole number
    if (!Text.Contains(".") && !Text.Contains("e") && !Text.Contains("n"))
    {
        Text.Append(".0");
    }
    return Text;
}

FString FPropertyText::Quote(FStringView Text)
{
    FString Quoted("\"");
    for (const char Character : Text)
    {
        switch (Character)
        {
        case '"':  Quoted.Append("\\\""); break;
        case '\\': Quoted.Append("\\\\"); break;
        case '\n': Quoted.Append("\\n"); break;
        case '\r': Quoted.Append("\\r"); break;
        case '\t': Quoted.Append("\\t"); break;
        default:
            if (static_cast<uint8>(Character) < 0x20 || Character == 0x7F)
            {
                Quoted.Append(FString::Format("\\u{:04X}", static_cast<uint8>(Character)));
            }
            else
            {
                Quoted.AppendChar(Character);
            }
            break;
        }
    }
    Quoted.AppendChar('"');
    return Quoted;
}
