#include "GameUI/Library/FWidgetFile.h"

#include <toml.hpp>

#include <optional>
#include <string>

// Reads the parts of the files
class FWidgetFileReader final
{
public: // Functions
    FWidgetFileReader() = delete;

    /** The text of Table's Key, or Default */
    [[nodiscard]] static FString ReadString(const toml::table& Table, const char* Key, FStringView Default = {})
    {
        const std::optional<std::string> Read = Table[Key].value<std::string>();
        return Read ? FString(FStringView(Read->c_str())) : FString(Default);
    }

    /** Two numbers of Table's Key, such as Offset = [24, 48], or zero */
    [[nodiscard]] static TResult<FVector2> ReadPair(const toml::table& Table, const char* Key, FStringView Where)
    {
        const toml::array* const Array = Table[Key].as_array();
        if (Array == nullptr)
        {
            return FVector2{};
        }
        if (Array->size() != 2 || !(*Array)[0].is_number() || !(*Array)[1].is_number())
        {
            return MakeError("{}: {} takes two numbers, such as {} = [24, 48].", Where, Key, Key);
        }
        return FVector2{static_cast<float>((*Array)[0].value_or(0.0)), static_cast<float>((*Array)[1].value_or(0.0))};
    }

    /** The value of an enum by its name, or an error that lists the names */
    template <typename EnumType, int32 Count>
    [[nodiscard]] static TResult<EnumType> ReadEnum(const toml::table& Table, const char* Key, EnumType Default, FStringView Where)
    {
        const std::optional<std::string> Read = Table[Key].value<std::string>();
        if (!Read)
        {
            return Default;
        }
        TArray<FString> Names;
        for (int32 Value = 0; Value < Count; ++Value)
        {
            const FStringView Name = FWidgetFile::GetName(static_cast<EnumType>(Value));
            if (Name.Equals(FStringView(Read->c_str()), ECaseSensitivity::Insensitive))
            {
                return static_cast<EnumType>(Value);
            }
            Names.Add(FString(Name));
        }
        return MakeError("{}: '{}' is not a {}. Use {}.", Where, *Read, Key, FString::Join(Names, ", "));
    }

    /** A color of Table's Key in "#RRGGBBAA", or Default */
    [[nodiscard]] static TResult<FColor> ReadColor(const toml::table& Table, const char* Key, FColor Default, FStringView Where)
    {
        const std::optional<std::string> Read = Table[Key].value<std::string>();
        if (!Read)
        {
            return Default;
        }
        const TOptional<FColor> Color = FColor::FromText(FStringView(Read->c_str()));
        if (!Color.IsSet())
        {
            return MakeError("{}: {} must be a color such as \"#E4E7ECFF\", not '{}'.", Where, Key, *Read);
        }
        return Color.GetValue();
    }

    /** The parsed document of Text, or why it is not TOML */
    [[nodiscard]] static TResult<toml::table> Parse(FStringView Text, FStringView FileName)
    {
        toml::parse_result Parsed = toml::parse(FString(Text).ToStdString(), FString(FileName).ToStdString());
        if (!Parsed)
        {
            return MakeError("{}: line {} is not valid TOML: {}.", FileName, Parsed.error().source().begin.line, Parsed.error().description());
        }
        return MoveTemp(Parsed).table();
    }
};

TResult<FWidgetTree> FWidgetFile::ParseTree(FStringView Text, FStringView FileName)
{
    TResult<toml::table> Root = FWidgetFileReader::Parse(Text, FileName);
    if (Root.IsError())
    {
        return Root.GetError();
    }
    FWidgetTree Tree;
    if (const toml::table* const Header = (*Root)["Widget"].as_table())
    {
        if (const TOptional<FAssetId> Styles = FAssetId::Parse(FWidgetFileReader::ReadString(*Header, "Styles")))
        {
            Tree.Styles = Styles.GetValue();
        }
        if (const double Height = (*Header)["Height"].value_or(0.0); Height > 0.0)
        {
            Tree.Height = static_cast<float>(Height);
        }
    }
    const toml::array* const Nodes = (*Root)["Node"].as_array();
    if (Nodes == nullptr)
    {
        return Tree;
    }
    for (const toml::node& Item : *Nodes)
    {
        const toml::table* const Table = Item.as_table();
        if (Table == nullptr)
        {
            return MakeError("{}: each [[Node]] must be a table.", FileName);
        }
        FWidgetNode Node;
        Node.Name = FWidgetFileReader::ReadString(*Table, "Name");
        const FString Where = FString::Format("{}: the widget '{}'", FileName, Node.Name);
        if (Node.Name.IsEmpty())
        {
            return MakeError("{}: widget {} has no Name.", FileName, Tree.Nodes.Num() + 1);
        }

        // The parent comes before
        const FString ParentName = FWidgetFileReader::ReadString(*Table, "Parent");
        if (!ParentName.IsEmpty())
        {
            for (int32 Index = 0; Index < Tree.Nodes.Num(); ++Index)
            {
                Node.Parent = Tree.Nodes[Index].Name == ParentName ? Index : Node.Parent;
            }
            if (Node.Parent < 0)
            {
                return MakeError("{} names the parent '{}', which no widget before it has.", Where, ParentName);
            }
        }
        const TResult<EWidgetKind> Kind = FWidgetFileReader::ReadEnum<EWidgetKind, 5>(*Table, "Kind", EWidgetKind::Panel, Where);
        const TResult<EWidgetAnchor> Anchor = FWidgetFileReader::ReadEnum<EWidgetAnchor, 10>(*Table, "Anchor", EWidgetAnchor::TopLeft, Where);
        const TResult<EWidgetAlign> Align = FWidgetFileReader::ReadEnum<EWidgetAlign, 3>(*Table, "Align", EWidgetAlign::Left, Where);
        const TResult<FVector2> Offset = FWidgetFileReader::ReadPair(*Table, "Offset", Where);
        const TResult<FVector2> Size = FWidgetFileReader::ReadPair(*Table, "Size", Where);
        for (const FError* const Error : {Kind.IsError() ? &Kind.GetError() : nullptr, Anchor.IsError() ? &Anchor.GetError() : nullptr, Align.IsError() ? &Align.GetError() : nullptr, Offset.IsError() ? &Offset.GetError() : nullptr, Size.IsError() ? &Size.GetError() : nullptr})
        {
            if (Error != nullptr)
            {
                return *Error;
            }
        }
        Node.Kind = Kind.GetValue();
        Node.Anchor = Anchor.GetValue();
        Node.Align = Align.GetValue();
        Node.Offset = Offset.GetValue();
        Node.Size = Size.GetValue();
        Node.Style = FWidgetFileReader::ReadString(*Table, "Style");
        Node.Text = FWidgetFileReader::ReadString(*Table, "Text");
        Node.Value = FWidgetFileReader::ReadString(*Table, "Value");
        Node.Visible = FWidgetFileReader::ReadString(*Table, "Visible");
        Node.Color = FWidgetFileReader::ReadString(*Table, "Color");
        Node.Follow = FWidgetFileReader::ReadString(*Table, "Follow");
        if (const TOptional<FAssetId> Image = FAssetId::Parse(FWidgetFileReader::ReadString(*Table, "Image")))
        {
            Node.Image = Image.GetValue();
        }
        Tree.Nodes.Add(MoveTemp(Node));
    }
    return Tree;
}

TResult<FWidgetStyleSet> FWidgetFile::ParseStyles(FStringView Text, FStringView FileName)
{
    TResult<toml::table> Root = FWidgetFileReader::Parse(Text, FileName);
    if (Root.IsError())
    {
        return Root.GetError();
    }
    FWidgetStyleSet Set;
    const toml::array* const Styles = (*Root)["Style"].as_array();
    for (const toml::node& Item : Styles != nullptr ? *Styles : toml::array())
    {
        const toml::table* const Table = Item.as_table();
        if (Table == nullptr)
        {
            return MakeError("{}: each [[Style]] must be a table.", FileName);
        }
        FWidgetStyle Style;
        Style.Name = FWidgetFileReader::ReadString(*Table, "Name");
        const FString Where = FString::Format("{}: the style '{}'", FileName, Style.Name);
        if (Style.Name.IsEmpty())
        {
            return MakeError("{}: style {} has no Name.", FileName, Set.Styles.Num() + 1);
        }
        if (const TOptional<FAssetId> Font = FAssetId::Parse(FWidgetFileReader::ReadString(*Table, "Font")))
        {
            Style.Font = Font.GetValue();
        }
        Style.FontSize = static_cast<float>((*Table)["FontSize"].value_or(static_cast<double>(Style.FontSize)));
        const TResult<FColor> Colors[] = {
            FWidgetFileReader::ReadColor(*Table, "Color", Style.Color, Where),
            FWidgetFileReader::ReadColor(*Table, "Background", Style.Background, Where),
            FWidgetFileReader::ReadColor(*Table, "Fill", Style.Fill, Where),
            FWidgetFileReader::ReadColor(*Table, "FocusBackground", Style.FocusBackground, Where),
            FWidgetFileReader::ReadColor(*Table, "FocusColor", Style.FocusColor, Where),
        };
        for (const TResult<FColor>& Color : Colors)
        {
            if (Color.IsError())
            {
                return Color.GetError();
            }
        }
        Style.Color = Colors[0].GetValue();
        Style.Background = Colors[1].GetValue();
        Style.Fill = Colors[2].GetValue();
        Style.FocusBackground = Colors[3].GetValue();
        Style.FocusColor = Colors[4].GetValue();
        Set.Styles.Add(MoveTemp(Style));
    }
    return Set;
}

FStringView FWidgetFile::GetName(EWidgetAnchor Anchor)
{
    static constexpr FStringView Names[] = {"TopLeft", "Top", "TopRight", "Left", "Center", "Right", "BottomLeft", "Bottom", "BottomRight", "Fill"};
    return Names[FMath::Clamp(static_cast<int32>(Anchor), 0, 9)];
}

FStringView FWidgetFile::GetName(EWidgetKind Kind)
{
    static constexpr FStringView Names[] = {"Panel", "Text", "Bar", "Image", "Button"};
    return Names[FMath::Clamp(static_cast<int32>(Kind), 0, 4)];
}

FStringView FWidgetFile::GetName(EWidgetAlign Align)
{
    static constexpr FStringView Names[] = {"Left", "Center", "Right"};
    return Names[FMath::Clamp(static_cast<int32>(Align), 0, 2)];
}
