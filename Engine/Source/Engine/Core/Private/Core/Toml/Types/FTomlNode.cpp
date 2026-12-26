#include "Core/Toml/Types/FTomlNode.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/Toml/Libraries/LTomlWriterLibrary.h"

#include <sstream>
#include <toml.hpp>
#include <utility>

// A parsed TOML document, shared by all of its nodes
struct FTomlDocument final
{
    /** The root table */
    toml::table Root;

    /** A view of the node behind a node handle; a null handle views nothing */
    [[nodiscard]] static toml::node_view<const toml::node> View(const void* Node)
    {
        return toml::node_view<const toml::node>(static_cast<const toml::node*>(Node));
    }

    /** Value as an engine optional */
    template <typename ValueType>
    [[nodiscard]] static TOptional<ValueType> ToOptional(const std::optional<ValueType>& Value)
    {
        return Value ? TOptional<ValueType>(*Value) : TOptional<ValueType>();
    }
};

TResult<FTomlNode> FTomlNode::Parse(FStringView Text, FStringView SourceName)
{
    toml::parse_result Parsed = toml::parse(Text.ToStdView(), SourceName.ToStdView());
    if (!Parsed)
    {
        const toml::parse_error& Error = Parsed.error();
        if (SourceName.IsEmpty())
        {
            return MakeError("line {}: {}.", Error.source().begin.line, Error.description());
        }
        return MakeError("{}:{}: {}.", SourceName, Error.source().begin.line, Error.description());
    }
    TSharedPtr<FTomlDocument> Document = MakeShared<FTomlDocument>();
    Document->Root = MoveTemp(Parsed.table());
    const toml::node* const Root = &Document->Root;
    return FTomlNode(MoveTemp(Document), Root);
}

TResult<FTomlNode> FTomlNode::ReadFile(FStringView Path)
{
    const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(Path);
    ENGINE_RETURN_IF_ERROR(Text);
    return Parse(Text.GetValue(), Path);
}

FTomlNode FTomlNode::ParseValue(FStringView Text)
{
    // The value parses as the right side of a key; a second key means Text held more than a value
    const TResult<FTomlNode> Parsed = Parse(FString::Format("Value = {}", Text));
    if (Parsed.IsError() || Parsed->Document->Root.size() != 1)
    {
        return FTomlNode();
    }
    return (*Parsed)["Value"];
}

FTomlNode::FTomlNode(const TSharedPtr<const FTomlDocument>& InDocument, const void* InNode)
    : Document(InDocument), Node(InNode)
{
}

FTomlNode FTomlNode::Child(const void* InNode) const
{
    return InNode != nullptr ? FTomlNode(Document, InNode) : FTomlNode();
}

FString FTomlNode::ReadComment(FStringView Text)
{
    int32 End = 0;
    while (End < Text.Len() && Text[End] == '#')
    {
        const int32 Line = Text.RightChop(End).Find("\n");
        End = Line == IndexNone ? Text.Len() : End + Line + 1;
    }
    return FString(Text.Left(End));
}

bool FTomlNode::IsTable() const
{
    return FTomlDocument::View(Node).is_table();
}

bool FTomlNode::IsArray() const
{
    return FTomlDocument::View(Node).is_array();
}

FTomlNode FTomlNode::operator[](FStringView Key) const
{
    return Child(FTomlDocument::View(Node)[Key.ToStdView()].node());
}

FTomlNode FTomlNode::AtPath(FStringView Path) const
{
    return Child(FTomlDocument::View(Node).at_path(Path.ToStdView()).node());
}

TArray<FTomlNode> FTomlNode::GetItems() const
{
    TArray<FTomlNode> Items;
    if (const toml::array* const Array = FTomlDocument::View(Node).as_array())
    {
        Items.Reserve(static_cast<int32>(Array->size()));
        for (const toml::node& Item : *Array)
        {
            Items.Add(FTomlNode(Document, &Item));
        }
    }
    return Items;
}

TArray<FString> FTomlNode::GetStrings() const
{
    TArray<FString> Strings;
    for (const FTomlNode& Item : GetItems())
    {
        if (const TOptional<FString> Text = Item.GetString())
        {
            Strings.Add(Text.GetValue());
        }
    }
    return Strings;
}

TArray<double> FTomlNode::GetNumbers() const
{
    TArray<double> Numbers;
    for (const FTomlNode& Item : GetItems())
    {
        if (const TOptional<double> Number = Item.GetNumber())
        {
            Numbers.Add(Number.GetValue());
        }
    }
    return Numbers;
}

TArray<FString> FTomlNode::GetKeys() const
{
    TArray<FString> Keys;
    if (const toml::table* const Table = FTomlDocument::View(Node).as_table())
    {
        Keys.Reserve(static_cast<int32>(Table->size()));
        for (const auto& [Key, Value] : *Table)
        {
            Keys.Add(FString(FStringView(Key.str())));
        }
    }
    return Keys;
}

TArray<FString> FTomlNode::GetKeysInOrder() const
{
    TArray<const toml::key*> Found;
    if (const toml::table* const Table = FTomlDocument::View(Node).as_table())
    {
        Found.Reserve(static_cast<int32>(Table->size()));
        for (const auto& [Key, Value] : *Table)
        {
            Found.Add(&Key);
        }
    }
    Found.Sort([](const toml::key* A, const toml::key* B)
    {
        return A->source().begin < B->source().begin;
    });
    TArray<FString> Keys;
    Keys.Reserve(Found.Num());
    for (const toml::key* const Key : Found)
    {
        Keys.Add(FString(FStringView(Key->str())));
    }
    return Keys;
}

TOptional<bool> FTomlNode::GetBool() const
{
    return FTomlDocument::ToOptional(FTomlDocument::View(Node).value_exact<bool>());
}

TOptional<int64> FTomlNode::GetInteger() const
{
    return FTomlDocument::ToOptional(FTomlDocument::View(Node).value_exact<int64>());
}

TOptional<int32> FTomlNode::GetInt32() const
{
    const TOptional<int64> Value = GetInteger();
    if (!Value || !std::in_range<int32>(*Value))
    {
        return {};
    }
    return static_cast<int32>(*Value);
}

TOptional<double> FTomlNode::GetNumber() const
{
    return FTomlDocument::ToOptional(FTomlDocument::View(Node).value<double>());
}

TOptional<float> FTomlNode::GetFloat() const
{
    // Narrowing the parsed double rounds twice; reading its shortest text as a float rounds once
    const TOptional<double> Number = GetNumber();
    if (!Number)
    {
        return {};
    }
    return FString::Format("{}", *Number).ToFloat().Get(static_cast<float>(*Number));
}

TOptional<FString> FTomlNode::GetString() const
{
    const std::optional<std::string_view> Text = FTomlDocument::View(Node).value_exact<std::string_view>();
    return Text ? TOptional<FString>(FString(FStringView(*Text))) : TOptional<FString>();
}

FString FTomlNode::ToText() const
{
    if (IsTable())
    {
        TArray<FString> Values;
        for (const FString& Key : GetKeys())
        {
            Values.Add(FString::Format("{} = {}", LTomlWriterLibrary::Key(Key), (*this)[Key].ToText()));
        }
        return Values.IsEmpty() ? FString("{}") : FString::Format("{{ {} }}", FString::Join(Values, ", "));
    }
    if (IsArray())
    {
        TArray<FString> Items;
        for (const FTomlNode& Item : GetItems())
        {
            Items.Add(Item.ToText());
        }
        return FString::Format("[{}]", FString::Join(Items, ", "));
    }
    if (const TOptional<bool> Switch = GetBool())
    {
        return LTomlWriterLibrary::Bool(*Switch);
    }
    if (const TOptional<int64> Whole = GetInteger())
    {
        return LTomlWriterLibrary::Integer(*Whole);
    }
    if (const TOptional<double> Number = GetNumber())
    {
        // TOML reads a number without a point or an exponent as a whole number
        const FString Text = FString::Format("{}", *Number);
        return Text.Contains(".") || Text.Contains("e") || Text.Contains("n") ? Text : Text + ".0";
    }
    if (const TOptional<FString> Text = GetString())
    {
        return LTomlWriterLibrary::String(*Text);
    }

    // A date or a time, which the engine never writes itself
    std::ostringstream Stream;
    FTomlDocument::View(Node).visit([&Stream](const auto& Value)
    {
        if constexpr (toml::is_date<decltype(Value)> || toml::is_time<decltype(Value)> || toml::is_date_time<decltype(Value)>)
        {
            Stream << Value.get();
        }
    });
    return FString(FStringView(Stream.str()));
}
