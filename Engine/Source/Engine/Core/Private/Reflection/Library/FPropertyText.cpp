#include "Reflection/Library/FPropertyText.h"

#include "Toml/FTomlNode.h"
#include "Toml/Library/FTomlWriter.h"

// Reads property values from parsed TOML
class FPropertyTomlReader final
{
public: // Functions
    FPropertyTomlReader() = delete;

    /** Parses Document, with an error that says the text is not TOML */
    [[nodiscard]] static TResult<FTomlNode> Parse(FStringView Document)
    {
        TResult<FTomlNode> Parsed = FTomlNode::Parse(Document);
        if (Parsed.IsError())
        {
            return MakeError("The text is not TOML: {}", Parsed.GetError().Message);
        }
        return Parsed;
    }

    /** Reads the properties of Struct from the table TableName of Root, or from Root itself without a TableName */
    [[nodiscard]] static TResult<void> ReadTable(const FStructInfo& Struct, void* Object, const FTomlNode& Root, FStringView TableName, TArray<FString>* OutUnknownKeys)
    {
        const FTomlNode Table = TableName.IsEmpty() ? Root : Root.AtPath(TableName);
        if (!Table.IsTable())
        {
            return MakeError("There is no table [{}].", TableName);
        }
        return ReadProperties(Struct, Object, Table, "", OutUnknownKeys);
    }

    /** The names of the tables directly inside Table, sorted. With OutOtherKeys, adds there the keys whose values are not tables */
    [[nodiscard]] static TArray<FString> GetTableNames(const FTomlNode& Table, TArray<FString>* OutOtherKeys = nullptr)
    {
        TArray<FString> Names;
        for (const FString& Key : Table.GetKeys())
        {
            if (Table[Key].IsTable())
            {
                Names.Add(Key);
            }
            else if (OutOtherKeys != nullptr)
            {
                OutOtherKeys->Add(Key);
            }
        }
        Names.Sort();
        return Names;
    }

    /** Reads the properties of Struct from Table into Object; Path names the keys in errors. With OutUnknownKeys, adds the path of each key Struct does not have there */
    [[nodiscard]] static TResult<void> ReadProperties(const FStructInfo& Struct, void* Object, const FTomlNode& Table, FStringView Path, TArray<FString>* OutUnknownKeys)
    {
        for (const FPropertyInfo& Property : Struct.Properties)
        {
            if (Property.bTransient)
            {
                continue;
            }
            FTomlNode Node = Table[Property.Name];
            if (!Node.IsValid() && !Property.Redirect.IsEmpty())
            {
                Node = Table[Property.Redirect];
            }
            if (!Node.IsValid())
            {
                continue;
            }
            const FString Key = Path.IsEmpty() ? Property.Name : FString::Format("{}.{}", Path, Property.Name);
            ENGINE_RETURN_IF_ERROR(ReadValue(Property, Property.GetAddress(Object), Node, Key, OutUnknownKeys));
        }
        if (OutUnknownKeys == nullptr)
        {
            return {};
        }
        for (const FString& Name : Table.GetKeys())
        {
            bool bKnown = false;
            for (const FPropertyInfo& Property : Struct.Properties)
            {
                bKnown = bKnown || Property.Name == Name || (!Property.Redirect.IsEmpty() && Property.Redirect == Name);
            }
            if (!bKnown)
            {
                OutUnknownKeys->Add(Path.IsEmpty() ? Name : FString::Format("{}.{}", Path, Name));
            }
        }
        return {};
    }

    /** Reads one value of Property from Node into Value; OutUnknownKeys, when set, gets the keys that a struct inside does not have */
    [[nodiscard]] static TResult<void> ReadValue(const FPropertyInfo& Property, void* Value, const FTomlNode& Node, FStringView Key, TArray<FString>* OutUnknownKeys)
    {
        switch (Property.Kind)
        {
        case EPropertyKind::Bool:
            if (const TOptional<bool> Read = Node.GetBool())
            {
                *static_cast<bool*>(Value) = *Read;
                return {};
            }
            return MakeError("{} must be true or false.", Key);
        case EPropertyKind::Int32:
            if (const TOptional<int32> Read = Node.GetInt32())
            {
                *static_cast<int32*>(Value) = *Read;
                return {};
            }
            return MakeError("{} must be a whole number between -2147483648 and 2147483647.", Key);
        case EPropertyKind::Float:
            if (const TOptional<float> Read = Node.GetFloat())
            {
                *static_cast<float*>(Value) = *Read;
                return {};
            }
            return MakeError("{} must be a number.", Key);
        case EPropertyKind::String:
            if (TOptional<FString> Read = Node.GetString())
            {
                *static_cast<FString*>(Value) = MoveTemp(*Read);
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
            if (const TOptional<FString> Read = Node.GetString())
            {
                if (const TOptional<FColor> Color = FColor::FromText(*Read))
                {
                    *static_cast<FColor*>(Value) = Color.GetValue();
                    return {};
                }
            }
            return MakeError("{} must be a color such as \"#FFFFFFFF\".", Key);
        case EPropertyKind::AssetId:
        case EPropertyKind::EntityRef:
            if (const TOptional<FString> Read = Node.GetString(); Read && Property.FromText != nullptr && Property.FromText(Value, *Read))
            {
                return {};
            }
            return MakeError("{} must be {} id in quotes, such as \"8cf913e2-72b4-4c3a-9218-093f128ead01\".", Key, Property.Kind == EPropertyKind::AssetId ? "an asset" : "an entity");
        case EPropertyKind::Curve:
            if (const TOptional<FString> Read = Node.GetString(); Read && Property.FromText != nullptr && Property.FromText(Value, *Read))
            {
                return {};
            }
            return MakeError("{} must be a curve in quotes, keys of time, value, two slopes and a mode, such as \"0 1 0 0 cubic; 800 0.25 0 0 linear\".", Key);
        case EPropertyKind::Name:
            if (const TOptional<FString> Read = Node.GetString())
            {
                if (Property.FromText != nullptr && Property.FromText(Value, *Read))
                {
                    return {};
                }
                return MakeError("{} cannot be '{}'.", Key, *Read);
            }
            return MakeError("{} must be a name in quotes.", Key);
        case EPropertyKind::Enum:
            if (const TOptional<FString> Read = Node.GetString())
            {
                const int32 Found = Property.Enum->FindName(*Read, ECaseSensitivity::Insensitive);
                if (Found != IndexNone)
                {
                    Property.Enum->SetValue(Value, Property.Enum->Values[Found]);
                    return {};
                }
            }
            else if (const TOptional<int64> Number = Node.GetInteger(); Number.IsSet() && Property.Enum->Find(*Number) != IndexNone)
            {
                Property.Enum->SetValue(Value, *Number);
                return {};
            }
            return MakeError("{} must be one of: {}.", Key, FString::Join(Property.Enum->Names, ", "));
        case EPropertyKind::Struct:
            if (Node.IsTable())
            {
                return ReadProperties(*Property.Struct, Value, Node, Key, OutUnknownKeys);
            }
            return MakeError("{} must be a table of values.", Key);
        case EPropertyKind::List:
            return ReadList(*Property.List, Value, Node, Key, OutUnknownKeys);
        }
        return {};
    }

    /** Replaces the elements of Value, a list of List's elements, with those of the array Node */
    [[nodiscard]] static TResult<void> ReadList(const FListInfo& List, void* Value, const FTomlNode& Node, FStringView Key, TArray<FString>* OutUnknownKeys)
    {
        if (!Node.IsArray())
        {
            return MakeError("{} must be a list in brackets, such as [1.0, 2.0], or an array of tables.", Key);
        }

        // Every element starts from its type's defaults, so a file holds only what differs
        const TArray<FTomlNode> Items = Node.GetItems();
        List.SetNum(Value, 0);
        List.SetNum(Value, Items.Num());
        for (int32 Index = 0; Index < Items.Num(); ++Index)
        {
            const FString ElementKey = FString::Format("{}[{}]", Key, Index);
            ENGINE_RETURN_IF_ERROR(
                ReadValue(List.Element, List.GetElement(Value, Index), Items[Index], ElementKey, OutUnknownKeys));
        }
        return {};
    }

    /** Reads an array of Count numbers from Node into Values */
    [[nodiscard]] static TResult<void> ReadNumbers(float* Values, int32 Count, const FTomlNode& Node, FStringView Key)
    {
        // All the numbers are read before any is set
        const TArray<FTomlNode> Items = Node.GetItems();
        float Read[4] = {};
        bool bRead = Items.Num() == Count;
        for (int32 Index = 0; Index < Count && bRead; ++Index)
        {
            const TOptional<float> Number = Items[Index].GetFloat();
            bRead = Number.IsSet();
            Read[Index] = Number.Get(0.0f);
        }
        if (!bRead)
        {
            return MakeError("{} must be an array of {} numbers.", Key, Count);
        }
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Values[Index] = Read[Index];
        }
        return {};
    }
};

FString FPropertyText::Write(const FStructInfo& Struct, const void* Object, bool bForSaveGame, FStringView TableName)
{
    FString Out;
    FString Sections;
    WriteProperties(Struct, Object, Struct.Defaults, "", TableName, bForSaveGame, Out, Sections);
    Out.Append(Sections);
    return Out;
}

FString FPropertyText::WriteDifferences(const FStructInfo& Struct, const void* Object, const void* Base, FStringView TableName)
{
    FString Out;
    FString Sections;
    WriteProperties(Struct, Object, Base, "", TableName, false, Out, Sections);
    Out.Append(Sections);
    return Out;
}

void FPropertyText::WriteProperties(const FStructInfo& Struct, const void* Object, const void* Defaults, FStringView Prefix, FStringView TableName, bool bForSaveGame, FString& Out, FString& OutSections)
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
            WriteProperties(*Property.Struct, Value, Property.GetAddress(const_cast<void*>(Defaults)), FString::Format("{}.", Key), TableName, bForSaveGame, Out, OutSections);
            continue;
        }

        // A list of structs is an array of tables, each element with what differs from its type's defaults
        const FListInfo* const List = Property.List;
        const int32 Count = List != nullptr ? List->GetNum(Value) : 0;
        if (List != nullptr && List->Element.Kind == EPropertyKind::Struct && Count > 0)
        {
            const FString Path = TableName.IsEmpty() ? Key : FString::Format("{}.{}", TableName, Key);
            const FStructInfo& Element = *List->Element.Struct;
            for (int32 Index = 0; Index < Count; ++Index)
            {
                FString Nested;
                OutSections.Append(FString::Format("\n[[{}]]\n", Path));
                WriteProperties(Element, List->GetElement(const_cast<void*>(Value), Index), Element.Defaults, "", Path, bForSaveGame, OutSections, Nested);
                OutSections.Append(Nested);
            }
            continue;
        }
        Out.Append(FString::Format("{} = {}\n", Key, WriteValue(Property, Value)));
    }
}

FString FPropertyText::WriteInlineTable(const FStructInfo& Struct, const void* Object)
{
    TArray<FString> Values;
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (!Property.bTransient && !FReflection::IsEqual(Property, Object, Struct.Defaults))
        {
            Values.Add(FString::Format("{} = {}", Property.Name, WriteValue(Property, Property.GetAddress(const_cast<void*>(Object)))));
        }
    }
    return Values.IsEmpty() ? FString("{}") : FString::Format("{{ {} }}", FString::Join(Values, ", "));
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
        return Quote(static_cast<const FColor*>(Value)->ToText());
    }
    case EPropertyKind::AssetId:
    case EPropertyKind::EntityRef:
    case EPropertyKind::Curve:
    case EPropertyKind::Name:
        return Quote(Property.ToText != nullptr ? Property.ToText(Value) : FString());
    case EPropertyKind::Enum:
    {
        // The value's name; a number that the enum does not name stays a number
        const int64 Number = Property.Enum->GetValue(Value);
        const int32 Found = Property.Enum->Find(Number);
        return Found != IndexNone ? Quote(Property.Enum->Names[Found]) : FString::Format("{}", Number);
    }
    case EPropertyKind::Struct:
        return WriteInlineTable(*Property.Struct, Value);
    case EPropertyKind::List:
    {
        TArray<FString> Elements;
        for (int32 Index = 0; Index < Property.List->GetNum(Value); ++Index)
        {
            Elements.Add(WriteValue(Property.List->Element, Property.List->GetElement(const_cast<void*>(Value), Index)));
        }
        return FString::Format("[{}]", FString::Join(Elements, ", "));
    }
    }
    return FString();
}

TResult<void> FPropertyText::ReadOverDefaults(const FStructInfo& Struct, void* Object, FStringView Document)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (!Property.bTransient)
        {
            FReflection::ResetToDefault(Struct, Property, Object);
        }
    }
    return Read(Struct, Object, Document);
}

TResult<void> FPropertyText::Read(const FStructInfo& Struct, void* Object, FStringView Document, FStringView TableName, TArray<FString>* OutUnknownKeys)
{
    const TResult<FTomlNode> Root = FPropertyTomlReader::Parse(Document);
    ENGINE_RETURN_IF_ERROR(Root);
    return FPropertyTomlReader::ReadTable(Struct, Object, Root.GetValue(), TableName, OutUnknownKeys);
}

FString FPropertyText::WriteDocument(const FStructInfo& Struct, const void* Object, FStringView TableName)
{
    return FString::Format("[{}]\n{}", TableName, Write(Struct, Object, false, TableName));
}

TResult<void> FPropertyText::ReadDocument(const FStructInfo& Struct, void* Object, FStringView Document, FStringView TableName, TArray<FString>* OutUnknownKeys)
{
    const TResult<FTomlNode> Root = FPropertyTomlReader::Parse(Document);
    ENGINE_RETURN_IF_ERROR(Root);
    const TArray<FString> Tables = FPropertyTomlReader::GetTableNames(Root.GetValue());
    if (Tables.Num() != 1 || Tables[0] != TableName)
    {
        return MakeError("It holds [{}], but {} is read from [{}].", FString::Join(Tables, "], ["), Struct.DisplayName, TableName);
    }
    return FPropertyTomlReader::ReadTable(Struct, Object, Root.GetValue(), TableName, OutUnknownKeys);
}

TResult<void> FPropertyText::ReadValue(const FPropertyInfo& Property, void* Value, FStringView Text)
{
    const FTomlNode Node = FTomlNode::ParseValue(Text);
    if (!Node.IsValid())
    {
        return MakeError("'{}' is not a value for {}.", Text, Property.Name);
    }
    return FPropertyTomlReader::ReadValue(Property, Value, Node, Property.Name, nullptr);
}

TResult<TArray<FString>> FPropertyText::GetTableNames(FStringView Document, FStringView Under, TArray<FString>* OutOtherKeys)
{
    const TResult<FTomlNode> Root = FPropertyTomlReader::Parse(Document);
    ENGINE_RETURN_IF_ERROR(Root);
    const FTomlNode Table = Under.IsEmpty() ? Root.GetValue() : Root->AtPath(Under);
    if (Table.IsValid() && !Table.IsTable())
    {
        return MakeError("{} must be a table.", Under);
    }
    return FPropertyTomlReader::GetTableNames(Table, OutOtherKeys);
}

FString FPropertyText::FormatFloat(float Value)
{
    FString Text = FString::Format("{}", Value);

    // TOML reads a number without a point or an exponent as a whole number
    if (!Text.Contains(".") && !Text.Contains("e") && !Text.Contains("n"))
    {
        Text.Append(".0");
    }
    return Text;
}

FString FPropertyText::Quote(FStringView Text)
{
    return FTomlWriter::String(Text);
}
