#include "Toml/FTomlNode.h"

#include "FileSystem/Library/FFileSystem.h"

#include <toml.hpp>

// A parsed TOML document, shared by all of its nodes
struct FTomlDocument final
{
    /** The root table */
    toml::table Root;
};

// Reads the toml++ node behind a node
class FTomlNodeAccess final
{
public: // Functions
    FTomlNodeAccess() = delete;

    /** The toml++ node of Node, or null */
    [[nodiscard]] static const toml::node* Get(const void* Node) { return static_cast<const toml::node*>(Node); }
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
    const TResult<FString> Text = FFileSystem::ReadTextFile(Path);
    if (Text.IsError())
    {
        return Text.GetError();
    }
    return Parse(Text.GetValue(), Path);
}

FTomlNode::FTomlNode(const TSharedPtr<const FTomlDocument>& InDocument, const void* InNode)
    : Document(InDocument), Node(InNode)
{
}

FTomlNode FTomlNode::Child(const void* InNode) const
{
    return InNode != nullptr ? FTomlNode(Document, InNode) : FTomlNode();
}

bool FTomlNode::IsTable() const
{
    return Node != nullptr && FTomlNodeAccess::Get(Node)->is_table();
}

bool FTomlNode::IsArray() const
{
    return Node != nullptr && FTomlNodeAccess::Get(Node)->is_array();
}

bool FTomlNode::IsString() const
{
    return Node != nullptr && FTomlNodeAccess::Get(Node)->is_string();
}

bool FTomlNode::IsInteger() const
{
    return Node != nullptr && FTomlNodeAccess::Get(Node)->is_integer();
}

bool FTomlNode::IsFloat() const
{
    return Node != nullptr && FTomlNodeAccess::Get(Node)->is_floating_point();
}

bool FTomlNode::IsBool() const
{
    return Node != nullptr && FTomlNodeAccess::Get(Node)->is_boolean();
}

FTomlNode FTomlNode::operator[](FStringView Key) const
{
    const toml::table* const Table = Node != nullptr ? FTomlNodeAccess::Get(Node)->as_table() : nullptr;
    return Table != nullptr ? Child(Table->get(Key.ToStdView())) : FTomlNode();
}

FTomlNode FTomlNode::At(int32 Index) const
{
    const toml::array* const Array = Node != nullptr ? FTomlNodeAccess::Get(Node)->as_array() : nullptr;
    return Array != nullptr && Index >= 0 ? Child(Array->get(static_cast<size_t>(Index))) : FTomlNode();
}

FTomlNode FTomlNode::AtPath(FStringView Path) const
{
    return Node != nullptr ? Child(FTomlNodeAccess::Get(Node)->at_path(Path.ToStdView()).node()) : FTomlNode();
}

int32 FTomlNode::Num() const
{
    const toml::node* const Value = FTomlNodeAccess::Get(Node);
    if (Value != nullptr && Value->is_array())
    {
        return static_cast<int32>(Value->as_array()->size());
    }
    if (Value != nullptr && Value->is_table())
    {
        return static_cast<int32>(Value->as_table()->size());
    }
    return 0;
}

TArray<FTomlNode> FTomlNode::GetItems() const
{
    TArray<FTomlNode> Items;
    if (const toml::array* const Array = Node != nullptr ? FTomlNodeAccess::Get(Node)->as_array() : nullptr)
    {
        Items.Reserve(static_cast<int32>(Array->size()));
        for (const toml::node& Item : *Array)
        {
            Items.Add(FTomlNode(Document, &Item));
        }
    }
    return Items;
}

TArray<FString> FTomlNode::GetKeys() const
{
    TArray<FString> Keys;
    if (const toml::table* const Table = Node != nullptr ? FTomlNodeAccess::Get(Node)->as_table() : nullptr)
    {
        Keys.Reserve(static_cast<int32>(Table->size()));
        for (const auto& [Key, Value] : *Table)
        {
            Keys.Add(FString(FStringView(Key.str())));
        }
    }
    return Keys;
}

TOptional<bool> FTomlNode::GetBool() const
{
    if (const std::optional<bool> Value = Node != nullptr ? FTomlNodeAccess::Get(Node)->value_exact<bool>() : std::nullopt)
    {
        return *Value;
    }
    return {};
}

TOptional<int64> FTomlNode::GetInteger() const
{
    if (const std::optional<int64_t> Value = Node != nullptr ? FTomlNodeAccess::Get(Node)->value_exact<int64_t>() : std::nullopt)
    {
        return static_cast<int64>(*Value);
    }
    return {};
}

TOptional<double> FTomlNode::GetNumber() const
{
    if (const std::optional<double> Value = Node != nullptr ? FTomlNodeAccess::Get(Node)->value<double>() : std::nullopt)
    {
        return *Value;
    }
    return {};
}

TOptional<FString> FTomlNode::GetString() const
{
    if (const std::optional<std::string_view> Value = Node != nullptr ? FTomlNodeAccess::Get(Node)->value_exact<std::string_view>() : std::nullopt)
    {
        return FString(FStringView(*Value));
    }
    return {};
}
