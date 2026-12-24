#include "GameUI/Library/FWidgetFile.h"

#include "FileSystem/Library/FPath.h"
#include "GameUI/Library/FWidgetTrees.h"
#include "GameUI/MWidgetTypes.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"
#include "Toml/FTomlNode.h"
#include "Toml/Library/FTomlWriter.h"

// The key that holds the values of a widget that a class of the game draws
static constexpr FStringView ValuesKey = "Values";

TResult<void> FWidgetFile::ReadTable(const FStructInfo& Struct, void* Object, const FTomlNode& Table, FStringView Where, FStringView Extra)
{
    TArray<FString> UnknownKeys;
    if (const TResult<void> Read = FPropertyText::Read(Struct, Object, Table, &UnknownKeys); Read.IsError())
    {
        return MakeError("{}: {}", Where, Read.GetError().Message);
    }
    UnknownKeys.Remove(FString(Extra));
    if (!UnknownKeys.IsEmpty())
    {
        return MakeError("{} has the unknown key '{}'.", Where, UnknownKeys[0]);
    }
    return {};
}

int32 FWidgetFile::FindParent(const TArray<FWidgetNode>& Nodes, FStringView ParentName)
{
    for (int32 Index = Nodes.Num() - 1; Index >= 0; --Index)
    {
        if (Nodes[Index].Name == ParentName)
        {
            return Index;
        }
    }
    return -1;
}

TResult<void> FWidgetFile::ReadNode(
    const FTomlNode& Table, const FWidgetTree& Tree, const MWidgetTypes& Types, FStringView Where, FWidgetNode& Node)
{
    ENGINE_RETURN_IF_ERROR(ReadTable(FReflection::GetStruct<FWidgetNode>(), &Node, Table, Where, ValuesKey));
    if (!Node.Parent.IsEmpty())
    {
        Node.ParentIndex = FindParent(Tree.Nodes, Node.Parent);
        if (Node.ParentIndex < 0)
        {
            return MakeError("{} names the parent '{}', which no widget before it has.", Where, Node.Parent);
        }
    }
    if (Node.Type != EWidgetType::Custom || Node.Class.IsEmpty())
    {
        return {};
    }
    Node.Object = Types.Make(Node.Class);
    if (Node.Object.Widget == nullptr)
    {
        return MakeError("{} is of the class '{}', which no module registers.", Where, Node.Class);
    }
    const FTomlNode Values = Table[ValuesKey];
    return Values.IsValid() ? ReadTable(*Node.Object.Struct, Node.Object.Object, Values, Where) : TResult<void>();
}

TArray<int32> FWidgetFile::FindTableLines(FStringView Text, FStringView Header)
{
    TArray<int32> Lines;
    int32 Line = 1;
    FStringView Rest = Text;
    while (!Rest.IsEmpty())
    {
        const int32 End = Rest.FindChar('\n');
        const FStringView LineText = End == IndexNone ? Rest : Rest.Left(End);
        if (LineText.TrimStart().StartsWith(Header))
        {
            Lines.Add(Line);
        }
        Rest = End == IndexNone ? FStringView() : Rest.RightChop(End + 1);
        ++Line;
    }
    return Lines;
}

TResult<FWidgetTree> FWidgetFile::ParseTree(FStringView Text, FStringView FileName, const MWidgetTypes& Types)
{
    const TResult<FTomlNode> Root = FTomlNode::Parse(Text, FileName);
    ENGINE_RETURN_IF_ERROR(Root);
    FWidgetTree Tree;
    const TArray<int32> HeaderLines = FindTableLines(Text, "[Widget]");
    const TArray<int32> NodeLines = FindTableLines(Text, "[[Node]]");
    Tree.Line = HeaderLines.IsEmpty() ? 0 : HeaderLines[0];
    if (const FTomlNode Header = Root.GetValue()["Widget"]; Header.IsValid())
    {
        ENGINE_RETURN_IF_ERROR(ReadTable(FReflection::GetStruct<FWidgetTree>(), &Tree, Header, FString::Format("{}: [Widget]", FileName)));
    }
    if (Tree.Height <= 0.0f)
    {
        return MakeError("{}: Height is above 0, not {}.", FileName, Tree.Height);
    }
    for (const FTomlNode& Table : Root.GetValue()["Node"].GetItems())
    {
        if (!Table.IsTable())
        {
            return MakeError("{}: each [[Node]] must be a table.", FileName);
        }
        FWidgetNode Node;
        Node.Line = Tree.Nodes.Num() < NodeLines.Num() ? NodeLines[Tree.Nodes.Num()] : 0;
        const FString Name = Table["Name"].GetString().Get(FString());
        if (Name.IsEmpty())
        {
            return MakeError("{}: widget {} has no Name.", FileName, Tree.Nodes.Num() + 1);
        }
        ENGINE_RETURN_IF_ERROR(ReadNode(Table, Tree, Types, FString::Format("{}: the widget '{}'", FileName, Name), Node));
        Tree.Nodes.Add(MoveTemp(Node));
    }
    return Tree;
}

TResult<TArray<FAssetTable>> FWidgetFile::GetTables(const FTomlNode& Root, FStringView File, const MWidgetTypes& Types)
{
    FWidgetTree Tree;
    Tree.Category = Root["Widget"]["Category"].GetString().Get(FString());
    const FString Category = FWidgetTrees::GetCategory(Tree, File);
    TArray<FAssetTable> Tables;
    for (const FTomlNode& Table : Root["Node"].GetItems())
    {
        FWidgetNode Node;
        const FString Where = FString::Format("the widget '{}'", Table["Name"].GetString().Get(FString()));
        ENGINE_RETURN_IF_ERROR(ReadTable(FReflection::GetStruct<FWidgetNode>(), &Node, Table, Where, ValuesKey));
        if (Node.Type == EWidgetType::Text || Node.Type == EWidgetType::Button)
        {
            FAssetTable& Words = Tables.Emplace();
            Words.Name = Node.Name;
            Words.Table = Table;
            Words.Struct = &FReflection::GetStruct<FWidgetNode>();
            Words.Category = Category;
            Words.MainProperty = "Text";
        }
        else if (Node.Type == EWidgetType::Custom && Table[ValuesKey].IsTable())
        {
            FAssetTable& Values = Tables.Emplace();
            Values.Name = Node.Name;
            Values.Table = Table[ValuesKey];
            Values.Struct = Types.FindStruct(Node.Class);
        }
    }
    return Tables;
}

FString FWidgetFile::WriteTree(const FWidgetTree& Tree, FStringView Comment)
{
    FString Text = FString(Comment);
    Text += FTomlWriter::Table("Widget", Text.IsEmpty());
    Text += FPropertyText::Write(FReflection::GetStruct<FWidgetTree>(), &Tree);
    for (const FWidgetNode& Source : Tree.Nodes)
    {
        FWidgetNode Node = Source;
        Node.Parent = Tree.Nodes.IsValidIndex(Node.ParentIndex) ? Tree.Nodes[Node.ParentIndex].Name : FString();
        Text += "\n[[Node]]\n";
        Text += FPropertyText::Write(FReflection::GetStruct<FWidgetNode>(), &Node);
        if (Node.Type != EWidgetType::Custom || Node.Object.Struct == nullptr)
        {
            continue;
        }
        if (const FString Values = FPropertyText::WriteInlineTable(*Node.Object.Struct, Node.Object.Object); Values != "{}")
        {
            Text += FTomlWriter::Line(ValuesKey, Values);
        }
    }
    return Text;
}

TResult<FWidgetStyleSet> FWidgetFile::ParseStyles(FStringView Text, FStringView FileName)
{
    const TResult<FTomlNode> Root = FTomlNode::Parse(Text, FileName);
    ENGINE_RETURN_IF_ERROR(Root);
    FWidgetStyleSet Set;
    for (const FTomlNode& Table : Root.GetValue()["Style"].GetItems())
    {
        if (!Table.IsTable())
        {
            return MakeError("{}: each [[Style]] must be a table.", FileName);
        }
        FWidgetStyle Style;
        const FString Name = Table["Name"].GetString().Get(FString());
        if (Name.IsEmpty())
        {
            return MakeError("{}: style {} has no Name.", FileName, Set.Styles.Num() + 1);
        }
        ENGINE_RETURN_IF_ERROR(ReadTable(
            FReflection::GetStruct<FWidgetStyle>(), &Style, Table, FString::Format("{}: the style '{}'", FileName, Name)));
        Set.Styles.Add(MoveTemp(Style));
    }
    return Set;
}

FString FWidgetFile::WriteStyles(const FWidgetStyleSet& Set, FStringView Comment)
{
    FString Text = FString(Comment);
    for (const FWidgetStyle& Style : Set.Styles)
    {
        Text += FString::Format("{}[[Style]]\n{}", Text.IsEmpty() ? "" : "\n", FPropertyText::Write(FReflection::GetStruct<FWidgetStyle>(), &Style));
    }
    return Text;
}
