#include "GameUI/Library/FWidgetFile.h"

#include "Reflection/Library/FReflection.h"
#include "Toml/FTomlNode.h"

FString FWidgetFile::ReadString(const FTomlNode& Table, FStringView Key)
{
    return Table[Key].GetString().Get(FString());
}

TResult<void> FWidgetFile::ReadPair(const FTomlNode& Table, FStringView Key, FStringView Where, FVector2& OutPair)
{
    const FTomlNode Value = Table[Key];
    if (!Value.IsArray())
    {
        return {};
    }
    const TArray<double> Numbers = Value.GetNumbers();
    if (Numbers.Num() != 2 || Value.GetItems().Num() != 2)
    {
        return MakeError("{}: {} takes two numbers, such as {} = [24, 48].", Where, Key, Key);
    }
    OutPair = FVector2{static_cast<float>(Numbers[0]), static_cast<float>(Numbers[1])};
    return {};
}

template <typename EnumType>
TResult<void> FWidgetFile::ReadEnum(const FTomlNode& Table, FStringView Key, FStringView Where, EnumType& OutValue)
{
    const TOptional<FString> Text = Table[Key].GetString();
    if (!Text.IsSet())
    {
        return {};
    }
    const FEnumInfo& Enum = FReflection::GetEnum<EnumType>();
    const int32 Index = Enum.FindName(Text.GetValue(), ECaseSensitivity::Insensitive);
    if (Index != IndexNone)
    {
        OutValue = static_cast<EnumType>(Enum.Values[Index]);
        return {};
    }
    return MakeError("{}: '{}' is not a {}. Use {}.", Where, Text.GetValue(), Key, FString::Join(Enum.Names, ", "));
}

TResult<void> FWidgetFile::ReadColor(const FTomlNode& Table, FStringView Key, FStringView Where, FColor& OutColor)
{
    const TOptional<FString> Text = Table[Key].GetString();
    if (!Text.IsSet())
    {
        return {};
    }
    const TOptional<FColor> Color = FColor::FromText(Text.GetValue());
    if (!Color.IsSet())
    {
        return MakeError("{}: {} must be a color such as \"#E4E7ECFF\", not '{}'.", Where, Key, Text.GetValue());
    }
    OutColor = Color.GetValue();
    return {};
}

template <int32 Count>
TResult<void> FWidgetFile::FirstError(const TResult<void> (&Reads)[Count])
{
    for (const TResult<void>& Read : Reads)
    {
        ENGINE_RETURN_IF_ERROR(Read);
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

TResult<void> FWidgetFile::ReadNode(const FTomlNode& Table, const FWidgetTree& Tree, FStringView Where, FWidgetNode& Node)
{
    const FString ParentName = ReadString(Table, "Parent");
    if (!ParentName.IsEmpty())
    {
        Node.Parent = FindParent(Tree.Nodes, ParentName);
        if (Node.Parent < 0)
        {
            return MakeError("{} names the parent '{}', which no widget before it has.", Where, ParentName);
        }
    }
    const TResult<void> Reads[] = {
        ReadEnum(Table, "Type", Where, Node.Type),
        ReadEnum(Table, "Anchor", Where, Node.Anchor),
        ReadEnum(Table, "Align", Where, Node.Align),
        ReadPair(Table, "Offset", Where, Node.Offset),
        ReadPair(Table, "Size", Where, Node.Size),
        FAssetId::Read(Table, "Image", Where, Node.Image),
    };
    ENGINE_RETURN_IF_ERROR(FirstError(Reads));
    Node.Style = ReadString(Table, "Style");
    Node.Text = ReadString(Table, "Text");
    Node.Value = ReadString(Table, "Value");
    Node.Visible = ReadString(Table, "Visible");
    Node.Color = ReadString(Table, "Color");
    Node.Follow = ReadString(Table, "Follow");
    return {};
}

TResult<void> FWidgetFile::ReadStyle(const FTomlNode& Table, FStringView Where, FWidgetStyle& Style)
{
    Style.FontSize = Table["FontSize"].GetFloat().Get(Style.FontSize);
    const TResult<void> Reads[] = {
        FAssetId::Read(Table, "Font", Where, Style.Font),
        ReadColor(Table, "Color", Where, Style.Color),
        ReadColor(Table, "Background", Where, Style.Background),
        ReadColor(Table, "Fill", Where, Style.Fill),
        ReadColor(Table, "FocusBackground", Where, Style.FocusBackground),
        ReadColor(Table, "FocusColor", Where, Style.FocusColor),
    };
    return FirstError(Reads);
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

TResult<FWidgetTree> FWidgetFile::ParseTree(FStringView Text, FStringView FileName)
{
    const TResult<FTomlNode> Root = FTomlNode::Parse(Text, FileName);
    ENGINE_RETURN_IF_ERROR(Root);
    FWidgetTree Tree;
    const TArray<int32> HeaderLines = FindTableLines(Text, "[Widget]");
    const TArray<int32> NodeLines = FindTableLines(Text, "[[Node]]");
    Tree.Line = HeaderLines.IsEmpty() ? 0 : HeaderLines[0];
    const FTomlNode Header = Root.GetValue()["Widget"];
    ENGINE_RETURN_IF_ERROR(FAssetId::Read(Header, "Styles", FileName, Tree.Styles));
    if (const float Height = Header["Height"].GetFloat().Get(0.0f); Height > 0.0f)
    {
        Tree.Height = Height;
    }
    for (const FTomlNode& Table : Root.GetValue()["Node"].GetItems())
    {
        if (!Table.IsTable())
        {
            return MakeError("{}: each [[Node]] must be a table.", FileName);
        }
        FWidgetNode Node;
        Node.Line = Tree.Nodes.Num() < NodeLines.Num() ? NodeLines[Tree.Nodes.Num()] : 0;
        Node.Name = ReadString(Table, "Name");
        if (Node.Name.IsEmpty())
        {
            return MakeError("{}: widget {} has no Name.", FileName, Tree.Nodes.Num() + 1);
        }
        const FString Where = FString::Format("{}: the widget '{}'", FileName, Node.Name);
        ENGINE_RETURN_IF_ERROR(ReadNode(Table, Tree, Where, Node));
        Tree.Nodes.Add(MoveTemp(Node));
    }
    return Tree;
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
        Style.Name = ReadString(Table, "Name");
        if (Style.Name.IsEmpty())
        {
            return MakeError("{}: style {} has no Name.", FileName, Set.Styles.Num() + 1);
        }
        const FString Where = FString::Format("{}: the style '{}'", FileName, Style.Name);
        ENGINE_RETURN_IF_ERROR(ReadStyle(Table, Where, Style));
        Set.Styles.Add(MoveTemp(Style));
    }
    return Set;
}
