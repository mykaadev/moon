#include "GameUI/Library/FWidgetFile.h"

#include "Reflection/Library/FReflection.h"
#include "Toml/FTomlNode.h"

// Reads the values of one widget or style table into its fields, keeping a field as it is when
// its key is missing
class FWidgetFileReader final
{
public: // Functions
    FWidgetFileReader() = delete;

    /** The text of Table's Key, or empty */
    [[nodiscard]] static FString ReadString(const FTomlNode& Table, FStringView Key)
    {
        return Table[Key].GetString().Get(FString());
    }

    /** The asset id of Table's Key into OutId, when it is one */
    static void ReadAssetId(const FTomlNode& Table, FStringView Key, FAssetId& OutId)
    {
        if (const TOptional<FAssetId> Id = FAssetId::Parse(ReadString(Table, Key)))
        {
            OutId = Id.GetValue();
        }
    }

    /** Two numbers of Table's Key, such as Offset = [24, 48] */
    [[nodiscard]] static TResult<void> ReadPair(const FTomlNode& Table, FStringView Key, FStringView Where, FVector2& OutPair)
    {
        const FTomlNode Value = Table[Key];
        if (!Value.IsArray())
        {
            return {};
        }
        const TArray<FTomlNode> Items = Value.GetItems();
        if (Items.Num() != 2 || !Items[0].GetNumber().IsSet() || !Items[1].GetNumber().IsSet())
        {
            return MakeError("{}: {} takes two numbers, such as {} = [24, 48].", Where, Key, Key);
        }
        OutPair = FVector2{static_cast<float>(Items[0].GetNumber().GetValue()), static_cast<float>(Items[1].GetNumber().GetValue())};
        return {};
    }

    /** The value of an enum by its name, whatever its case; an error lists the names */
    template <typename EnumType>
    [[nodiscard]] static TResult<void> ReadEnum(const FTomlNode& Table, FStringView Key, FStringView Where, EnumType& OutValue)
    {
        const TOptional<FString> Text = Table[Key].GetString();
        if (!Text.IsSet())
        {
            return {};
        }
        const FEnumInfo& Enum = FReflection::GetEnum<EnumType>();
        for (int32 Index = 0; Index < Enum.Names.Num(); ++Index)
        {
            if (Enum.Names[Index].Equals(Text.GetValue(), ECaseSensitivity::Insensitive))
            {
                OutValue = static_cast<EnumType>(Enum.Values[Index]);
                return {};
            }
        }
        return MakeError("{}: '{}' is not a {}. Use {}.", Where, Text.GetValue(), Key, FString::Join(Enum.Names, ", "));
    }

    /** A color of Table's Key in "#RRGGBBAA" */
    [[nodiscard]] static TResult<void> ReadColor(const FTomlNode& Table, FStringView Key, FStringView Where, FColor& OutColor)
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

    /** The first error among Reads, or nothing */
    template <int32 Count>
    [[nodiscard]] static TResult<void> FirstError(const TResult<void> (&Reads)[Count])
    {
        for (const TResult<void>& Read : Reads)
        {
            if (Read.IsError())
            {
                return Read.GetError();
            }
        }
        return {};
    }

    /** The index of the widget named ParentName among Nodes, the last one when names repeat */
    [[nodiscard]] static int32 FindParent(const TArray<FWidgetNode>& Nodes, FStringView ParentName)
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

    /** One [[Node]] table into Node, whose Name is already read; Tree holds the widgets before it */
    [[nodiscard]] static TResult<void> ReadNode(const FTomlNode& Table, const FWidgetTree& Tree, FStringView Where, FWidgetNode& Node)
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
            ReadEnum(Table, "Kind", Where, Node.Kind),
            ReadEnum(Table, "Anchor", Where, Node.Anchor),
            ReadEnum(Table, "Align", Where, Node.Align),
            ReadPair(Table, "Offset", Where, Node.Offset),
            ReadPair(Table, "Size", Where, Node.Size),
        };
        if (const TResult<void> Read = FirstError(Reads); Read.IsError())
        {
            return Read;
        }
        Node.Style = ReadString(Table, "Style");
        Node.Text = ReadString(Table, "Text");
        Node.Value = ReadString(Table, "Value");
        Node.Visible = ReadString(Table, "Visible");
        Node.Color = ReadString(Table, "Color");
        Node.Follow = ReadString(Table, "Follow");
        ReadAssetId(Table, "Image", Node.Image);
        return {};
    }

    /** One [[Style]] table into Style, whose Name is already read */
    [[nodiscard]] static TResult<void> ReadStyle(const FTomlNode& Table, FStringView Where, FWidgetStyle& Style)
    {
        ReadAssetId(Table, "Font", Style.Font);
        Style.FontSize = Table["FontSize"].GetFloat().Get(Style.FontSize);
        const TResult<void> Reads[] = {
            ReadColor(Table, "Color", Where, Style.Color),
            ReadColor(Table, "Background", Where, Style.Background),
            ReadColor(Table, "Fill", Where, Style.Fill),
            ReadColor(Table, "FocusBackground", Where, Style.FocusBackground),
            ReadColor(Table, "FocusColor", Where, Style.FocusColor),
        };
        return FirstError(Reads);
    }
};

TResult<FWidgetTree> FWidgetFile::ParseTree(FStringView Text, FStringView FileName)
{
    const TResult<FTomlNode> Root = FTomlNode::Parse(Text, FileName);
    if (Root.IsError())
    {
        return Root.GetError();
    }
    FWidgetTree Tree;
    const FTomlNode Header = Root.GetValue()["Widget"];
    FWidgetFileReader::ReadAssetId(Header, "Styles", Tree.Styles);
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
        Node.Name = FWidgetFileReader::ReadString(Table, "Name");
        if (Node.Name.IsEmpty())
        {
            return MakeError("{}: widget {} has no Name.", FileName, Tree.Nodes.Num() + 1);
        }
        const FString Where = FString::Format("{}: the widget '{}'", FileName, Node.Name);
        if (const TResult<void> Read = FWidgetFileReader::ReadNode(Table, Tree, Where, Node); Read.IsError())
        {
            return Read.GetError();
        }
        Tree.Nodes.Add(MoveTemp(Node));
    }
    return Tree;
}

TResult<FWidgetStyleSet> FWidgetFile::ParseStyles(FStringView Text, FStringView FileName)
{
    const TResult<FTomlNode> Root = FTomlNode::Parse(Text, FileName);
    if (Root.IsError())
    {
        return Root.GetError();
    }
    FWidgetStyleSet Set;
    for (const FTomlNode& Table : Root.GetValue()["Style"].GetItems())
    {
        if (!Table.IsTable())
        {
            return MakeError("{}: each [[Style]] must be a table.", FileName);
        }
        FWidgetStyle Style;
        Style.Name = FWidgetFileReader::ReadString(Table, "Name");
        if (Style.Name.IsEmpty())
        {
            return MakeError("{}: style {} has no Name.", FileName, Set.Styles.Num() + 1);
        }
        const FString Where = FString::Format("{}: the style '{}'", FileName, Style.Name);
        if (const TResult<void> Read = FWidgetFileReader::ReadStyle(Table, Where, Style); Read.IsError())
        {
            return Read.GetError();
        }
        Set.Styles.Add(MoveTemp(Style));
    }
    return Set;
}
