#include "UI/Library/FUILayouts.h"

#include <toml.hpp>

#include <optional>
#include <sstream>
#include <string>

// Reads and writes TOML values for layouts
class FUILayoutToml final
{
public: // Functions
    FUILayoutToml() = delete;

    /** The strings of a TOML array, skipping anything that is not a string */
    [[nodiscard]] static TArray<FString> ReadStrings(const toml::node_view<const toml::node> Node)
    {
        TArray<FString> Result;
        if (const toml::array* const Array = Node.as_array())
        {
            for (const toml::node& Item : *Array)
            {
                if (const std::optional<std::string> Text = Item.value<std::string>())
                {
                    Result.Add(FString(*Text));
                }
            }
        }
        return Result;
    }

    /** The numbers of a TOML array, whole or not */
    [[nodiscard]] static TArray<double> ReadNumbers(const toml::node_view<const toml::node> Node)
    {
        TArray<double> Result;
        if (const toml::array* const Array = Node.as_array())
        {
            for (const toml::node& Item : *Array)
            {
                if (const std::optional<double> Value = Item.value<double>())
                {
                    Result.Add(*Value);
                }
            }
        }
        return Result;
    }

    /** Text as a TOML basic string, in double quotes */
    [[nodiscard]] static std::string Quote(FStringView Text)
    {
        static constexpr char Hex[] = "0123456789ABCDEF";
        std::string Quoted = "\"";
        for (const char Character : Text)
        {
            const unsigned char Code = static_cast<unsigned char>(Character);
            if (Character == '"' || Character == '\\')
            {
                Quoted += '\\';
                Quoted += Character;
            }
            else if (Code < 0x20 || Code == 0x7F)
            {
                Quoted += "\\u00";
                Quoted += Hex[Code >> 4];
                Quoted += Hex[Code & 0xF];
            }
            else
            {
                Quoted += Character;
            }
        }
        return Quoted + "\"";
    }

    /** Items as a TOML array of quoted strings */
    [[nodiscard]] static std::string Strings(const TArray<FString>& Items)
    {
        std::string Result = "[";
        for (int32 Index = 0; Index < Items.Num(); ++Index)
        {
            Result += (Index > 0 ? ", " : "") + Quote(Items[Index]);
        }
        return Result + "]";
    }

    /** Value rounded to three decimals, so files stay short and stable */
    [[nodiscard]] static double Round(double Value)
    {
        return static_cast<double>(static_cast<int64>(Value * 1000.0 + (Value >= 0.0 ? 0.5 : -0.5))) / 1000.0;
    }
};

TResult<FUILayout> FUILayouts::Parse(FStringView Text, FStringView FileName)
{
    const toml::parse_result Parsed = toml::parse(std::string(Text.ToStdView()), std::string(FileName.ToStdView()));
    if (!Parsed)
    {
        return MakeError("{}:{}: {}.", FileName, Parsed.error().source().begin.line, Parsed.error().description());
    }
    const toml::table& Root = Parsed.table();

    FUILayout Layout;
    const int64 Format = Root["Layout"]["Format"].value_or(int64{FUILayout::FormatVersion});
    if (Format > FUILayout::FormatVersion)
    {
        return MakeError("'{}' is a layout of format {}, newer than this program reads ({}).", FileName, Format, FUILayout::FormatVersion);
    }
    Layout.Name = FString(Root["Layout"]["Name"].value_or(std::string("Default")));
    Layout.bModified = Root["Layout"]["Modified"].value_or(false);

    if (const toml::array* const Nodes = Root["Node"].as_array())
    {
        for (const toml::node& Item : *Nodes)
        {
            const toml::table* const Table = Item.as_table();
            if (Table == nullptr)
            {
                continue;
            }
            const toml::node_view<const toml::node> View(&Item);
            FUILayoutNode Node;
            Node.Id = static_cast<int32>(View["Id"].value_or(int64{0}));
            if (Node.Id <= 0)
            {
                return MakeError("'{}': every [[Node]] needs a positive Id.", FileName);
            }
            if (const std::optional<std::string> Split = View["Split"].value<std::string>())
            {
                Node.bSplit = true;
                Node.Axis = *Split == "Y" ? 'Y' : 'X';
                Node.Ratio = static_cast<float>(View["Ratio"].value_or(0.5));
                const TArray<double> Children = FUILayoutToml::ReadNumbers(View["Children"]);
                if (Children.Num() != 2)
                {
                    return MakeError("'{}': the split node {} needs two Children.", FileName, Node.Id);
                }
                Node.Children[0] = static_cast<int32>(Children[0]);
                Node.Children[1] = static_cast<int32>(Children[1]);
            }
            else
            {
                Node.Tabs = FUILayoutToml::ReadStrings(View["Tabs"]);
                Node.Active = FString(View["Active"].value_or(std::string()));
                Node.bCentral = View["Central"].value_or(false);
                for (const FString& DockName : FUILayoutToml::ReadStrings(View["Docks"]))
                {
                    if (const TOptional<EUIDock> Dock = FindDock(DockName))
                    {
                        Node.Docks.Add(Dock.GetValue());
                    }
                }
            }
            Layout.Nodes.Add(MoveTemp(Node));
        }
    }

    // Every child must exist, so the tree can be built
    for (const FUILayoutNode& Node : Layout.Nodes)
    {
        for (const int32 Child : Node.Children)
        {
            if (Node.bSplit && FUILayouts::FindNode(Layout, Child) == nullptr)
            {
                return MakeError("'{}': the split node {} names the child {}, which does not exist.", FileName, Node.Id, Child);
            }
        }
    }

    if (const toml::array* const Floating = Root["Floating"].as_array())
    {
        for (const toml::node& Item : *Floating)
        {
            const toml::node_view<const toml::node> View(&Item);
            const TArray<double> Rect = FUILayoutToml::ReadNumbers(View["Rect"]);
            const std::optional<std::string> Panel = View["Panel"].value<std::string>();
            if (!Panel || Rect.Num() != 4)
            {
                return MakeError("'{}': every [[Floating]] needs a Panel and a Rect of four numbers.", FileName);
            }
            Layout.Floating.Add({FString(*Panel), {static_cast<float>(Rect[0]), static_cast<float>(Rect[1])}, {static_cast<float>(Rect[2]), static_cast<float>(Rect[3])}});
        }
    }

    Layout.Panels.Open = FUILayoutToml::ReadStrings(Root["Panels"]["Open"]);
    Layout.Panels.Closed = FUILayoutToml::ReadStrings(Root["Panels"]["Closed"]);
    return Layout;
}

FString FUILayouts::ToToml(const FUILayout& Layout)
{
    // Written line by line, not by a TOML formatter, so the order matches the reading order
    std::ostringstream Stream;
    Stream << "# Where the panels go. Written by the application; delete the file to start again\n\n";
    Stream << "[Layout]\n";
    Stream << "Name = " << FUILayoutToml::Quote(Layout.Name) << "\n";
    Stream << "Format = " << FUILayout::FormatVersion << "\n";
    if (Layout.bModified)
    {
        Stream << "Modified = true\n";
    }

    for (const FUILayoutNode& Node : Layout.Nodes)
    {
        Stream << "\n[[Node]]\n";
        Stream << "Id = " << Node.Id << "\n";
        if (Node.bSplit)
        {
            Stream << "Split = \"" << Node.Axis << "\"\n";
            Stream << "Ratio = " << FUILayoutToml::Round(Node.Ratio) << "\n";
            Stream << "Children = [" << Node.Children[0] << ", " << Node.Children[1] << "]\n";
            continue;
        }
        Stream << "Tabs = " << FUILayoutToml::Strings(Node.Tabs) << "\n";
        if (!Node.Active.IsEmpty())
        {
            Stream << "Active = " << FUILayoutToml::Quote(Node.Active) << "\n";
        }
        if (Node.bCentral)
        {
            Stream << "Central = true\n";
        }
        if (!Node.Docks.IsEmpty())
        {
            TArray<FString> DockNames;
            for (const EUIDock Dock : Node.Docks)
            {
                DockNames.Add(FString(GetDockName(Dock)));
            }
            Stream << "Docks = " << FUILayoutToml::Strings(DockNames) << "\n";
        }
    }

    for (const FUILayoutFloating& Window : Layout.Floating)
    {
        Stream << "\n[[Floating]]\n";
        Stream << "Panel = " << FUILayoutToml::Quote(Window.Panel) << "\n";
        Stream << "Rect = [" << FUILayoutToml::Round(Window.Position.X) << ", " << FUILayoutToml::Round(Window.Position.Y) << ", "
               << FUILayoutToml::Round(Window.Size.X) << ", " << FUILayoutToml::Round(Window.Size.Y) << "]\n";
    }

    Stream << "\n[Panels]\n";
    Stream << "Open = " << FUILayoutToml::Strings(Layout.Panels.Open) << "\n";
    Stream << "Closed = " << FUILayoutToml::Strings(Layout.Panels.Closed) << "\n";
    return FString(Stream.str());
}

const FUILayoutNode* FUILayouts::FindNode(const FUILayout& Layout, int32 Id)
{
    return Layout.Nodes.FindByPredicate([Id](const FUILayoutNode& Node)
    {
        return Node.Id == Id;
    });
}

bool FUILayouts::ContainsCentral(const FUILayout& Layout, int32 Id)
{
    const FUILayoutNode* const Node = FindNode(Layout, Id);
    if (Node == nullptr)
    {
        return false;
    }
    if (!Node->bSplit)
    {
        return Node->bCentral;
    }
    return ContainsCentral(Layout, Node->Children[0]) || ContainsCentral(Layout, Node->Children[1]);
}

FStringView FUILayouts::GetDockName(EUIDock Dock)
{
    switch (Dock)
    {
    case EUIDock::Left:        return "Left";
    case EUIDock::Right:       return "Right";
    case EUIDock::RightTop:    return "RightTop";
    case EUIDock::RightBottom: return "RightBottom";
    case EUIDock::Bottom:      return "Bottom";
    case EUIDock::Center:      return "Center";
    case EUIDock::Floating:    return "Floating";
    }
    return "Right";
}

TOptional<EUIDock> FUILayouts::FindDock(FStringView Name)
{
    for (const EUIDock Dock : {EUIDock::Left, EUIDock::Right, EUIDock::RightTop, EUIDock::RightBottom, EUIDock::Bottom, EUIDock::Center, EUIDock::Floating})
    {
        if (Name.Equals(GetDockName(Dock), ECaseSensitivity::Insensitive))
        {
            return Dock;
        }
    }
    return {};
}
