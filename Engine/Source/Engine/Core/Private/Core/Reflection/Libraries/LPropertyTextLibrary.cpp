#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"

#include "Core/Reflection/Types/FAnyValue.h"
#include "Core/Toml/Libraries/LTomlWriterLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"

// Reads property values from parsed TOML
class LPropertyTomlReaderLibrary final
{
public: // Functions
    LPropertyTomlReaderLibrary() = delete;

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

    /** Reads the properties of Struct from the table TableName of Root */
    [[nodiscard]] static TResult<void> ReadTable(const FStructInfo& Struct, void* Object, const FTomlNode& Root, FStringView TableName, TArray<FString>* OutUnknownKeys)
    {
        const FTomlNode Table = TableName.IsEmpty() ? Root : Root.AtPath(TableName);
        if (!Table.IsTable())
        {
            return MakeError("There is no table [{}].", TableName);
        }
        return ReadProperties(Struct, Object, Table, "", OutUnknownKeys);
    }

    /** The sorted names of tables directly in Table; OutOtherKeys gets keys with non-table values */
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

    /** Reads Struct's properties from Table into Object; OutUnknownKeys gets keys Struct lacks */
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

    /** Reads one Property value from Node into Value */
    [[nodiscard]] static TResult<void> ReadValue(const FPropertyInfo& Property, void* Value, const FTomlNode& Node, FStringView Key, TArray<FString>* OutUnknownKeys)
    {
        switch (Property.Type)
        {
        case EPropertyType::Bool:
            if (const TOptional<bool> Read = Node.GetBool())
            {
                *static_cast<bool*>(Value) = *Read;
                return {};
            }
            return MakeError("{} must be true or false.", Key);
        case EPropertyType::Int32:
            if (const TOptional<int32> Read = Node.GetInt32())
            {
                *static_cast<int32*>(Value) = *Read;
                return {};
            }
            return MakeError("{} must be a whole number between -2147483648 and 2147483647.", Key);
        case EPropertyType::Float:
            if (const TOptional<float> Read = Node.GetFloat())
            {
                *static_cast<float*>(Value) = *Read;
                return {};
            }
            return MakeError("{} must be a number.", Key);
        case EPropertyType::String:
            if (TOptional<FString> Read = Node.GetString())
            {
                *static_cast<FString*>(Value) = MoveTemp(*Read);
                return {};
            }
            return MakeError("{} must be text in quotes.", Key);
        case EPropertyType::Vector2:
            return ReadNumbers(&static_cast<FVector2*>(Value)->X, 2, Node, Key);
        case EPropertyType::Vector:
            return ReadNumbers(&static_cast<FVector*>(Value)->X, 3, Node, Key);
        case EPropertyType::Rotation:
            return ReadNumbers(&static_cast<FQuat*>(Value)->X, 4, Node, Key);
        case EPropertyType::Color:
            if (const TOptional<FString> Read = Node.GetString())
            {
                if (const TOptional<FColor> Color = FColor::FromText(*Read))
                {
                    *static_cast<FColor*>(Value) = Color.GetValue();
                    return {};
                }
            }
            return MakeError("{} must be a color such as \"#FFFFFFFF\".", Key);
        case EPropertyType::AssetId:
        case EPropertyType::EntityRef:
            if (const TOptional<FString> Read = Node.GetString(); Read && Property.FromText != nullptr && Property.FromText(Value, *Read))
            {
                return {};
            }
            return MakeError("{} must be {} id in quotes, such as \"8cf913e2-72b4-4c3a-9218-093f128ead01\".", Key, Property.Type == EPropertyType::AssetId ? "an asset" : "an entity");
        case EPropertyType::Curve:
            if (const TOptional<FString> Read = Node.GetString(); Read && Property.FromText != nullptr && Property.FromText(Value, *Read))
            {
                return {};
            }
            return MakeError("{} must be a curve in quotes, keys of time, value, two slopes and a mode, such as \"0 1 0 0 cubic; 800 0.25 0 0 linear\".", Key);
        case EPropertyType::Name:
            if (const TOptional<FString> Read = Node.GetString())
            {
                if (Property.FromText != nullptr && Property.FromText(Value, *Read))
                {
                    return {};
                }
                return MakeError("{} cannot be '{}'.", Key, *Read);
            }
            return MakeError("{} must be a name in quotes.", Key);
        case EPropertyType::Enum:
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
        case EPropertyType::Struct:
            if (Node.IsTable())
            {
                return ReadProperties(*Property.Struct, Value, Node, Key, OutUnknownKeys);
            }
            return MakeError("{} must be a table of values.", Key);
        case EPropertyType::List:
            return ReadList(*Property.List, Value, Node, Key, OutUnknownKeys);
        case EPropertyType::AnyOf:
            ReadAny(*Property.Kind, *static_cast<FAnyValue*>(Value), Node, Key, OutUnknownKeys);
            return {};
        }
        return {};
    }

    /** Reads a value of a type of Kind from Node into Value, which keeps the text of what it cannot read */
    static void ReadAny(const FKindInfo& Kind, FAnyValue& Value, const FTomlNode& Node, FStringView Key, TArray<FString>* OutUnknownKeys)
    {
        Value.Reset();
        const TOptional<FString> TypeName = Node[FKindEntry::TypeKey].GetString();
        if (!TypeName.IsSet())
        {
            if (!Node.IsTable() || !Node.GetKeys().IsEmpty())
            {
                Value.Keep(WriteKept(Node), "needs a table with a Type in quotes, such as { Type = \"Name\" }");
            }
            return;
        }
        const FKindEntry* const Entry = Kind.Find(*TypeName);
        if (Entry == nullptr)
        {
            Value.Keep(WriteKept(Node), FString::Format("names the type '{}', which {} does not have", *TypeName, Kind.GetBase().DisplayName));
            return;
        }

        // A bad value loses the object, but not the text, and not what is around it in the file
        const FStructInfo& Struct = *Entry->Type->Struct;
        TArray<FString> Unknown;
        Value.SetType(*Entry->Type);
        if (const TResult<void> Read = ReadProperties(Struct, Value.GetAddress(), Node, "", &Unknown); Read.IsError())
        {
            Value.Reset();
            Value.Keep(WriteKept(Node), FString::Format("cannot read its {}: {}", Struct.DisplayName, Read.GetError().Message.LeftChop(1)));
            return;
        }
        TArray<FString> Kept;
        TArray<FString> Names;
        KeepUnknown(Struct, Node, "", Kept, Names);
        if (!Kept.IsEmpty())
        {
            Value.Keep(FString::Join(Kept, ", "), FString::Format("has '{}', which {} does not have", FString::Join(Names, "', '"), Struct.DisplayName));
        }

        // The keys of an element of a list have no place to be kept in
        for (const FString& Name : Unknown)
        {
            if (OutUnknownKeys != nullptr && Name.Contains("["))
            {
                OutUnknownKeys->Add(FString::Format("{}.{}", Key, Name));
            }
        }
    }

    /** Adds the text and the name of each key in Table that Struct lacks, also inside its structs */
    static void KeepUnknown(const FStructInfo& Struct, const FTomlNode& Table, FStringView Prefix, TArray<FString>& OutTexts, TArray<FString>& OutNames)
    {
        for (const FString& Name : Table.GetKeys())
        {
            const FPropertyInfo* const Property = Struct.Properties.FindByPredicate([&Name](const FPropertyInfo& Each)
            {
                return Each.Name == Name || (!Each.Redirect.IsEmpty() && Each.Redirect == Name);
            });
            const FString Key = FString::Format("{}{}", Prefix, LTomlWriterLibrary::Key(Name));
            if (Property == nullptr && Key != FKindEntry::TypeKey)
            {
                OutTexts.Add(FString::Format("{} = {}", Key, Table[Name].ToText()));
                OutNames.Add(Key);
            }
            else if (Property != nullptr && Property->Type == EPropertyType::Struct)
            {
                KeepUnknown(*Property->Struct, Table[Name], FString::Format("{}{}.", Prefix, LTomlWriterLibrary::Key(Property->Name)), OutTexts, OutNames);
            }
        }
    }

    /** Node as text on one line, with the name of its type first */
    [[nodiscard]] static FString WriteKept(const FTomlNode& Node)
    {
        const FTomlNode Type = Node[FKindEntry::TypeKey];
        if (!Type.IsValid())
        {
            return Node.ToText();
        }
        TArray<FString> Values;
        Values.Add(FString::Format("{} = {}", FKindEntry::TypeKey, Type.ToText()));
        for (const FString& Key : Node.GetKeys())
        {
            if (Key != FKindEntry::TypeKey)
            {
                Values.Add(FString::Format("{} = {}", LTomlWriterLibrary::Key(Key), Node[Key].ToText()));
            }
        }
        return FString::Format("{{ {} }}", FString::Join(Values, ", "));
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

FString LPropertyTextLibrary::Write(const FStructInfo& Struct, const void* Object, bool bForSaveGame, FStringView TableName)
{
    FString Out;
    FString Sections;
    WriteProperties(Struct, Object, Struct.Defaults, "", TableName, bForSaveGame, Out, Sections);
    Out.Append(Sections);
    return Out;
}

FString LPropertyTextLibrary::WriteDifferences(const FStructInfo& Struct, const void* Object, const void* Base, FStringView TableName)
{
    FString Out;
    FString Sections;
    WriteProperties(Struct, Object, Base, "", TableName, false, Out, Sections);
    Out.Append(Sections);
    return Out;
}

void LPropertyTextLibrary::WriteProperties(const FStructInfo& Struct, const void* Object, const void* Defaults, FStringView Prefix, FStringView TableName, bool bForSaveGame, FString& Out, FString& OutSections)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (Property.bTransient || (Property.bSaveGame && !bForSaveGame) || LReflectionLibrary::IsEqual(Property, Object, Defaults))
        {
            continue;
        }
        const void* const Value = Property.GetAddress(const_cast<void*>(Object));
        const FString Key = FString::Format("{}{}", Prefix, Property.Name);
        if (Property.Type == EPropertyType::Struct)
        {
            WriteProperties(*Property.Struct, Value, Property.GetAddress(const_cast<void*>(Defaults)), FString::Format("{}.", Key), TableName, bForSaveGame, Out, OutSections);
            continue;
        }

        // A list of structs is an array of tables, one per element
        const FListInfo* const List = Property.List;
        const int32 Count = List != nullptr ? List->GetNum(Value) : 0;
        if (List != nullptr && List->Element.Type == EPropertyType::Struct && Count > 0)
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
        if (List != nullptr && List->Element.Type == EPropertyType::AnyOf && Count > 0)
        {
            // One element a line, so a change of one element is a change of one line
            Out.Append(FString::Format("{} = [\n", Key));
            for (int32 Index = 0; Index < Count; ++Index)
            {
                Out.Append(FString::Format("    {},\n", WriteValue(List->Element, List->GetElement(const_cast<void*>(Value), Index), bForSaveGame)));
            }
            Out.Append("]\n");
            continue;
        }
        Out.Append(FString::Format("{} = {}\n", Key, WriteValue(Property, Value, bForSaveGame)));
    }
}

FString LPropertyTextLibrary::WriteInlineTable(const FStructInfo& Struct, const void* Object)
{
    return WriteInlineTable(Struct, Object, Struct.Defaults, true);
}

FString LPropertyTextLibrary::WriteInlineTable(const FStructInfo& Struct, const void* Object, const void* Defaults, bool bForSaveGame)
{
    TArray<FString> Values;
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (Property.bTransient || (Property.bSaveGame && !bForSaveGame) || LReflectionLibrary::IsEqual(Property, Object, Defaults))
        {
            continue;
        }
        const void* const Value = Property.GetAddress(const_cast<void*>(Object));
        Values.Add(FString::Format("{} = {}", Property.Name, Property.Type == EPropertyType::Struct
                ? WriteInlineTable(*Property.Struct, Value, Property.GetAddress(const_cast<void*>(Defaults)), bForSaveGame)
                : WriteValue(Property, Value, bForSaveGame)));
    }
    return Values.IsEmpty() ? FString("{}") : FString::Format("{{ {} }}", FString::Join(Values, ", "));
}

void LPropertyTextLibrary::AddInlineValues(const FStructInfo& Struct, const void* Object, const void* Defaults, FStringView Prefix, bool bForSaveGame, TArray<FString>& OutValues)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (Property.bTransient || (Property.bSaveGame && !bForSaveGame) || LReflectionLibrary::IsEqual(Property, Object, Defaults))
        {
            continue;
        }
        const void* const Value = Property.GetAddress(const_cast<void*>(Object));
        const FString Key = FString::Format("{}{}", Prefix, Property.Name);
        if (Property.Type == EPropertyType::Struct)
        {
            AddInlineValues(*Property.Struct, Value, Property.GetAddress(const_cast<void*>(Defaults)), FString::Format("{}.", Key), bForSaveGame, OutValues);
        }
        else
        {
            OutValues.Add(FString::Format("{} = {}", Key, WriteValue(Property, Value, bForSaveGame)));
        }
    }
}

FString LPropertyTextLibrary::WriteAny(const FKindInfo& Kind, const FAnyValue& Value, bool bForSaveGame)
{
    if (!Value.IsSet())
    {
        return Value.GetKeptText().IsEmpty() ? FString("{}") : Value.GetKeptText();
    }
    const FStructInfo& Struct = *Value.GetStruct();
    const FKindEntry* const Entry = Kind.FindByStruct(Struct);
    ENGINE_CHECKF(Entry != nullptr, "{} is written as a type of {}, but no module registered it. Register it with MKindRegistry.", Struct.Name, Kind.GetBase().Name);
    TArray<FString> Values;
    Values.Add(FString::Format("{} = {}", FKindEntry::TypeKey, Quote(Entry != nullptr ? Entry->Name : Struct.Name)));
    AddInlineValues(Struct, Value.GetAddress(), Struct.Defaults, "", bForSaveGame, Values);
    if (!Value.GetKeptText().IsEmpty())
    {
        Values.Add(Value.GetKeptText());
    }
    return FString::Format("{{ {} }}", FString::Join(Values, ", "));
}

/** True for a value of a chosen type, which alone can have a problem, and for one that may have such a value inside */
static bool CanHaveProblems(EPropertyType Type)
{
    return Type == EPropertyType::Struct || Type == EPropertyType::List || Type == EPropertyType::AnyOf;
}

TArray<FPropertyProblem> LPropertyTextLibrary::FindProblems(const FStructInfo& Struct, const void* Object, FStringView Path)
{
    TArray<FPropertyProblem> Problems;
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (!CanHaveProblems(Property.Type))
        {
            continue;
        }
        const FString Key = Path.IsEmpty() ? Property.Name : FString::Format("{}.{}", Path, Property.Name);
        Problems.Append(FindProblems(Property, Property.GetAddress(const_cast<void*>(Object)), Key));
    }
    return Problems;
}

TArray<FPropertyProblem> LPropertyTextLibrary::FindProblems(const FPropertyInfo& Property, const void* Value, FStringView Path)
{
    TArray<FPropertyProblem> Problems;
    if (Property.Type == EPropertyType::Struct)
    {
        Problems = FindProblems(*Property.Struct, Value, Path);
    }
    else if (Property.Type == EPropertyType::List)
    {
        const int32 Count = CanHaveProblems(Property.List->Element.Type) ? Property.List->GetNum(Value) : 0;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const void* const Element = Property.List->GetElement(const_cast<void*>(Value), Index);
            Problems.Append(FindProblems(Property.List->Element, Element, FString::Format("{}[{}]", Path, Index)));
        }
    }
    else if (Property.Type == EPropertyType::AnyOf)
    {
        const FAnyValue& Any = *static_cast<const FAnyValue*>(Value);
        if (!Any.GetProblem().IsEmpty())
        {
            FPropertyProblem Problem;
            Problem.Path = FString(Path);
            Problem.Message = Any.GetProblem();
            Problems.Add(MoveTemp(Problem));
        }
        if (Any.IsSet())
        {
            Problems.Append(FindProblems(*Any.GetStruct(), Any.GetAddress(), Path));
        }
    }
    return Problems;
}

FString LPropertyTextLibrary::WriteValue(const FPropertyInfo& Property, const void* Value, bool bForSaveGame)
{
    switch (Property.Type)
    {
    case EPropertyType::Bool:
        return *static_cast<const bool*>(Value) ? FString("true") : FString("false");
    case EPropertyType::Int32:
        return FString::Format("{}", *static_cast<const int32*>(Value));
    case EPropertyType::Float:
        return FormatFloat(*static_cast<const float*>(Value));
    case EPropertyType::String:
        return Quote(*static_cast<const FString*>(Value));
    case EPropertyType::Vector2:
    {
        const FVector2& Vector = *static_cast<const FVector2*>(Value);
        return FString::Format("[{}, {}]", FormatFloat(Vector.X), FormatFloat(Vector.Y));
    }
    case EPropertyType::Vector:
    {
        const FVector& Vector = *static_cast<const FVector*>(Value);
        return FString::Format("[{}, {}, {}]", FormatFloat(Vector.X), FormatFloat(Vector.Y), FormatFloat(Vector.Z));
    }
    case EPropertyType::Rotation:
    {
        const FQuat& Rotation = *static_cast<const FQuat*>(Value);
        return FString::Format("[{}, {}, {}, {}]", FormatFloat(Rotation.X), FormatFloat(Rotation.Y), FormatFloat(Rotation.Z), FormatFloat(Rotation.W));
    }
    case EPropertyType::Color:
    {
        return Quote(static_cast<const FColor*>(Value)->ToText());
    }
    case EPropertyType::AssetId:
    case EPropertyType::EntityRef:
    case EPropertyType::Curve:
    case EPropertyType::Name:
        return Quote(Property.ToText != nullptr ? Property.ToText(Value) : FString());
    case EPropertyType::Enum:
    {
        // The value's name; a number that the enum does not name stays a number
        const int64 Number = Property.Enum->GetValue(Value);
        const int32 Found = Property.Enum->Find(Number);
        return Found != IndexNone ? Quote(Property.Enum->Names[Found]) : FString::Format("{}", Number);
    }
    case EPropertyType::Struct:
        return WriteInlineTable(*Property.Struct, Value, Property.Struct->Defaults, bForSaveGame);
    case EPropertyType::List:
    {
        TArray<FString> Elements;
        for (int32 Index = 0; Index < Property.List->GetNum(Value); ++Index)
        {
            Elements.Add(WriteValue(Property.List->Element, Property.List->GetElement(const_cast<void*>(Value), Index), bForSaveGame));
        }
        return FString::Format("[{}]", FString::Join(Elements, ", "));
    }
    case EPropertyType::AnyOf:
        return WriteAny(*Property.Kind, *static_cast<const FAnyValue*>(Value), bForSaveGame);
    }
    return FString();
}

TResult<void> LPropertyTextLibrary::ReadOverDefaults(const FStructInfo& Struct, void* Object, FStringView Document)
{
    for (const FPropertyInfo& Property : Struct.Properties)
    {
        if (!Property.bTransient)
        {
            LReflectionLibrary::ResetToDefault(Struct, Property, Object);
        }
    }
    return Read(Struct, Object, Document);
}

TResult<void> LPropertyTextLibrary::Read(const FStructInfo& Struct, void* Object, FStringView Document, FStringView TableName, TArray<FString>* OutUnknownKeys)
{
    const TResult<FTomlNode> Root = LPropertyTomlReaderLibrary::Parse(Document);
    ENGINE_RETURN_IF_ERROR(Root);
    return LPropertyTomlReaderLibrary::ReadTable(Struct, Object, Root.GetValue(), TableName, OutUnknownKeys);
}

TResult<void> LPropertyTextLibrary::Read(const FStructInfo& Struct, void* Object, const FTomlNode& Table, TArray<FString>* OutUnknownKeys)
{
    return LPropertyTomlReaderLibrary::ReadTable(Struct, Object, Table, "", OutUnknownKeys);
}

FString LPropertyTextLibrary::WriteDocument(const FStructInfo& Struct, const void* Object, FStringView TableName)
{
    return FString::Format("[{}]\n{}", TableName, Write(Struct, Object, false, TableName));
}

TResult<void> LPropertyTextLibrary::ReadDocument(const FStructInfo& Struct, void* Object, FStringView Document, FStringView TableName, TArray<FString>* OutUnknownKeys)
{
    const TResult<FTomlNode> Root = LPropertyTomlReaderLibrary::Parse(Document);
    ENGINE_RETURN_IF_ERROR(Root);
    const TArray<FString> Tables = LPropertyTomlReaderLibrary::GetTableNames(Root.GetValue());
    if (Tables.Num() != 1 || Tables[0] != TableName)
    {
        return MakeError("It holds [{}], but {} is read from [{}].", FString::Join(Tables, "], ["), Struct.DisplayName, TableName);
    }
    return LPropertyTomlReaderLibrary::ReadTable(Struct, Object, Root.GetValue(), TableName, OutUnknownKeys);
}

TResult<void> LPropertyTextLibrary::ReadValue(const FPropertyInfo& Property, void* Value, FStringView Text)
{
    const FTomlNode Node = FTomlNode::ParseValue(Text);
    if (!Node.IsValid())
    {
        return MakeError("'{}' is not a value for {}.", Text, Property.Name);
    }
    return LPropertyTomlReaderLibrary::ReadValue(Property, Value, Node, Property.Name, nullptr);
}

TResult<TArray<FString>> LPropertyTextLibrary::GetTableNames(FStringView Document, FStringView Under, TArray<FString>* OutOtherKeys)
{
    const TResult<FTomlNode> Root = LPropertyTomlReaderLibrary::Parse(Document);
    ENGINE_RETURN_IF_ERROR(Root);
    const FTomlNode Table = Under.IsEmpty() ? Root.GetValue() : Root->AtPath(Under);
    if (Table.IsValid() && !Table.IsTable())
    {
        return MakeError("{} must be a table.", Under);
    }
    return LPropertyTomlReaderLibrary::GetTableNames(Table, OutOtherKeys);
}

FString LPropertyTextLibrary::FormatFloat(float Value)
{
    FString Text = FString::Format("{}", Value);

    // TOML reads a number without a point or an exponent as a whole number
    if (!Text.Contains(".") && !Text.Contains("e") && !Text.Contains("n"))
    {
        Text.Append(".0");
    }
    return Text;
}

FString LPropertyTextLibrary::Quote(FStringView Text)
{
    return LTomlWriterLibrary::String(Text);
}
