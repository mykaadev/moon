#include "UI/Library/FUILayouts.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Reflection/Library/FReflection.h"
#include "Toml/FTomlNode.h"
#include "Toml/Library/FTomlWriter.h"

// The engine's preset layouts, compiled into the program
static constexpr unsigned char DefaultLayoutData[] = {
#embed "../../../../../../Config/Layouts/Default.toml"
};

static constexpr unsigned char LevelDesignLayoutData[] = {
#embed "../../../../../../Config/Layouts/LevelDesign.toml"
};

static constexpr unsigned char DebugLayoutData[] = {
#embed "../../../../../../Config/Layouts/Debug.toml"
};

static constexpr unsigned char MinimalLayoutData[] = {
#embed "../../../../../../Config/Layouts/Minimal.toml"
};

static constexpr unsigned char InsightsLayoutData[] = {
#embed "../../../../../../Config/Layouts/Insights.toml"
};

// Reads and writes the parts of a layout file
class FUILayoutToml final
{
public: // Functions
    FUILayoutToml() = delete;

    /** The strings of an array, skipping anything that is not a string */
    [[nodiscard]] static TArray<FString> ReadStrings(const FTomlNode& Array)
    {
        TArray<FString> Result;
        for (const FTomlNode& Item : Array.GetItems())
        {
            if (const TOptional<FString> Text = Item.GetString())
            {
                Result.Add(Text.GetValue());
            }
        }
        return Result;
    }

    /** The numbers of an array, whole or not, skipping anything else */
    [[nodiscard]] static TArray<double> ReadNumbers(const FTomlNode& Array)
    {
        TArray<double> Result;
        for (const FTomlNode& Item : Array.GetItems())
        {
            if (const TOptional<double> Value = Item.GetNumber())
            {
                Result.Add(Value.GetValue());
            }
        }
        return Result;
    }

    /** One [[Node]] table */
    [[nodiscard]] static TResult<FUILayoutNode> ReadNode(const FTomlNode& Table, FStringView FileName)
    {
        FUILayoutNode Node;
        Node.Id = Table["Id"].GetInt32().Get(0);
        if (Node.Id <= 0)
        {
            return MakeError("'{}': every [[Node]] needs a positive Id.", FileName);
        }
        if (const TOptional<FString> Split = Table["Split"].GetString())
        {
            Node.bSplit = true;
            Node.Axis = Split.GetValue() == "Y" ? 'Y' : 'X';
            Node.Ratio = Table["Ratio"].GetFloat().Get(0.5f);
            const TArray<double> Children = ReadNumbers(Table["Children"]);
            if (Children.Num() != 2)
            {
                return MakeError("'{}': the split node {} needs two Children.", FileName, Node.Id);
            }
            Node.Children[0] = static_cast<int32>(Children[0]);
            Node.Children[1] = static_cast<int32>(Children[1]);
            return Node;
        }
        Node.Tabs = ReadStrings(Table["Tabs"]);
        Node.Active = Table["Active"].GetString().Get(FString());
        Node.bCentral = Table["Central"].GetBool().Get(false);
        for (const FString& DockName : ReadStrings(Table["Docks"]))
        {
            if (const TOptional<EUIDock> Dock = FUILayouts::FindDock(DockName))
            {
                Node.Docks.Add(Dock.GetValue());
            }
        }
        return Node;
    }

    /** One [[Floating]] table */
    [[nodiscard]] static TResult<FUILayoutFloating> ReadFloating(const FTomlNode& Table, FStringView FileName)
    {
        const TArray<double> Rect = ReadNumbers(Table["Rect"]);
        const TOptional<FString> Panel = Table["Panel"].GetString();
        if (!Panel.IsSet() || Rect.Num() != 4)
        {
            return MakeError("'{}': every [[Floating]] needs a Panel and a Rect of four numbers.", FileName);
        }
        return FUILayoutFloating{
            .Panel = Panel.GetValue(),
            .Position = {static_cast<float>(Rect[0]), static_cast<float>(Rect[1])},
            .Size = {static_cast<float>(Rect[2]), static_cast<float>(Rect[3])},
        };
    }

    /** An error when a split of Layout names a child that does not exist */
    [[nodiscard]] static TResult<void> CheckChildren(const FUILayout& Layout, FStringView FileName)
    {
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
        return {};
    }

    /** Value rounded to three decimals and written, so files stay short and stable */
    [[nodiscard]] static FString Number(double Value)
    {
        return FString::Format("{}", static_cast<double>(static_cast<int64>(Value * 1000.0 + (Value >= 0.0 ? 0.5 : -0.5))) / 1000.0);
    }

    /** One [[Node]] table as text */
    [[nodiscard]] static FString WriteNode(const FUILayoutNode& Node)
    {
        FString Text = "\n[[Node]]\n";
        Text += FTomlWriter::Line("Id", FTomlWriter::Integer(Node.Id));
        if (Node.bSplit)
        {
            Text += FTomlWriter::Line("Split", FTomlWriter::String(Node.Axis == 'Y' ? "Y" : "X"));
            Text += FTomlWriter::Line("Ratio", Number(Node.Ratio));
            Text += FTomlWriter::Line("Children", FString::Format("[{}, {}]", Node.Children[0], Node.Children[1]));
            return Text;
        }
        Text += FTomlWriter::Line("Tabs", FTomlWriter::Strings(Node.Tabs));
        if (!Node.Active.IsEmpty())
        {
            Text += FTomlWriter::Line("Active", FTomlWriter::String(Node.Active));
        }
        if (Node.bCentral)
        {
            Text += FTomlWriter::Line("Central", FTomlWriter::Bool(true));
        }
        if (!Node.Docks.IsEmpty())
        {
            TArray<FString> DockNames;
            for (const EUIDock Dock : Node.Docks)
            {
                DockNames.Add(FString(FUILayouts::GetDockName(Dock)));
            }
            Text += FTomlWriter::Line("Docks", FTomlWriter::Strings(DockNames));
        }
        return Text;
    }
};

TResult<FUILayout> FUILayouts::Parse(FStringView Text, FStringView FileName)
{
    const TResult<FTomlNode> Parsed = FTomlNode::Parse(Text, FileName);
    if (Parsed.IsError())
    {
        return Parsed.GetError();
    }
    const FTomlNode& Root = Parsed.GetValue();

    FUILayout Layout;
    const int64 Format = Root["Layout"]["Format"].GetInteger().Get(FUILayout::FormatVersion);
    if (Format > FUILayout::FormatVersion)
    {
        return MakeError("'{}' is a layout of format {}, newer than this program reads ({}).", FileName, Format, FUILayout::FormatVersion);
    }
    Layout.Name = Root["Layout"]["Name"].GetString().Get("Default");
    Layout.bModified = Root["Layout"]["Modified"].GetBool().Get(false);

    for (const FTomlNode& Table : Root["Node"].GetItems())
    {
        if (!Table.IsTable())
        {
            continue;
        }
        TResult<FUILayoutNode> Node = FUILayoutToml::ReadNode(Table, FileName);
        if (Node.IsError())
        {
            return Node.GetError();
        }
        Layout.Nodes.Add(Node.StealValue());
    }
    if (const TResult<void> Checked = FUILayoutToml::CheckChildren(Layout, FileName); Checked.IsError())
    {
        return Checked.GetError();
    }

    for (const FTomlNode& Table : Root["Floating"].GetItems())
    {
        TResult<FUILayoutFloating> Window = FUILayoutToml::ReadFloating(Table, FileName);
        if (Window.IsError())
        {
            return Window.GetError();
        }
        Layout.Floating.Add(Window.StealValue());
    }

    Layout.Panels.Open = FUILayoutToml::ReadStrings(Root["Panels"]["Open"]);
    Layout.Panels.Closed = FUILayoutToml::ReadStrings(Root["Panels"]["Closed"]);
    return Layout;
}

FString FUILayouts::ToToml(const FUILayout& Layout)
{
    // Written line by line in the reading order
    FString Text = "# Where the panels go. Written by the application; delete the file to start again\n";
    Text += FTomlWriter::Table("Layout");
    Text += FTomlWriter::Line("Name", FTomlWriter::String(Layout.Name));
    Text += FTomlWriter::Line("Format", FTomlWriter::Integer(FUILayout::FormatVersion));
    if (Layout.bModified)
    {
        Text += FTomlWriter::Line("Modified", FTomlWriter::Bool(true));
    }
    for (const FUILayoutNode& Node : Layout.Nodes)
    {
        Text += FUILayoutToml::WriteNode(Node);
    }
    for (const FUILayoutFloating& Window : Layout.Floating)
    {
        Text += "\n[[Floating]]\n";
        Text += FTomlWriter::Line("Panel", FTomlWriter::String(Window.Panel));
        Text += FTomlWriter::Line("Rect", FString::Format("[{}, {}, {}, {}]", FUILayoutToml::Number(Window.Position.X), FUILayoutToml::Number(Window.Position.Y), FUILayoutToml::Number(Window.Size.X), FUILayoutToml::Number(Window.Size.Y)));
    }
    Text += FTomlWriter::Table("Panels");
    Text += FTomlWriter::Line("Open", FTomlWriter::Strings(Layout.Panels.Open));
    Text += FTomlWriter::Line("Closed", FTomlWriter::Strings(Layout.Panels.Closed));
    return Text;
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
    const FEnumInfo& Docks = FReflection::GetEnum<EUIDock>();
    const int32 Index = Docks.Find(static_cast<int64>(Dock));
    return Docks.Names[Index != IndexNone ? Index : Docks.Find(static_cast<int64>(EUIDock::Right))];
}

TOptional<EUIDock> FUILayouts::FindDock(FStringView Name)
{
    const FEnumInfo& Docks = FReflection::GetEnum<EUIDock>();
    for (int32 Index = 0; Index < Docks.Names.Num(); ++Index)
    {
        if (Docks.Names[Index].Equals(Name, ECaseSensitivity::Insensitive))
        {
            return static_cast<EUIDock>(Docks.Values[Index]);
        }
    }
    return {};
}

TResult<FUILayout> FUILayouts::Find(FStringView Name, FStringView Directory)
{
    for (const FStringView Preset : GetPresetNames())
    {
        if (Preset.Equals(Name, ECaseSensitivity::Insensitive))
        {
            return Parse(GetPresetText(Preset), FString::Format("{} (preset)", Preset));
        }
    }
    const FString File = GetFilePath(Name, Directory);
    if (Directory.IsEmpty() || !FFileSystem::IsFile(File))
    {
        return MakeError("There is no layout named '{}'.", Name);
    }
    const TResult<FString> Text = FFileSystem::ReadTextFile(File);
    if (Text.IsError())
    {
        return Text.GetError();
    }
    return Parse(Text.GetValue(), File);
}

TResult<void> FUILayouts::Save(const FUILayout& Layout, FStringView Directory)
{
    if (const TResult<void> Created = FFileSystem::CreateDirectories(Directory); Created.IsError())
    {
        return Created.GetError();
    }
    return FFileSystem::WriteTextFile(GetFilePath(Layout.Name, Directory), ToToml(Layout));
}

TArray<FString> FUILayouts::GetNames(FStringView Directory)
{
    TArray<FString> Saved;
    if (!Directory.IsEmpty() && FFileSystem::IsDirectory(Directory))
    {
        if (const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Directory); Files.IsOk())
        {
            for (const FString& File : Files.GetValue())
            {
                if (FPath::GetExtension(File).Equals("toml", ECaseSensitivity::Insensitive))
                {
                    Saved.AddUnique(FPath::GetBaseFileName(File));
                }
            }
        }
    }
    Saved.Sort();

    TArray<FString> Names;
    for (const FStringView Name : GetPresetNames())
    {
        Names.Add(FString(Name));
    }
    Names.Append(Saved);
    return Names;
}

bool FUILayouts::IsPreset(FStringView Name)
{
    for (const FStringView Preset : GetPresetNames())
    {
        if (Preset.Equals(Name, ECaseSensitivity::Insensitive))
        {
            return true;
        }
    }
    return false;
}

TResult<void> FUILayouts::CheckName(FStringView Name)
{
    if (Name.IsEmpty())
    {
        return MakeError("Enter a name.");
    }
    for (const char Character : Name)
    {
        const bool bAllowed = FChar::IsAlphaNumeric(Character) || Character == ' ' || Character == '-' || Character == '_';
        if (!bAllowed)
        {
            return MakeError("A layout name can have letters, digits, spaces, '-' and '_'; '{}' is not allowed.", FStringView(&Character, 1));
        }
    }
    if (IsPreset(Name))
    {
        return MakeError("\xE2\x80\x9C{}\xE2\x80\x9D is a preset name. Pick another.", Name);
    }
    return {};
}

TArrayView<const FStringView> FUILayouts::GetPresetNames()
{
    static constexpr FStringView Names[] = {"Default", "Level design", "Debug", "Minimal", "Insights"};
    return Names;
}

FStringView FUILayouts::GetPresetText(FStringView Name)
{
    // In the order of the names
    static const TArrayView<const unsigned char> Texts[] = {DefaultLayoutData, LevelDesignLayoutData, DebugLayoutData, MinimalLayoutData, InsightsLayoutData};
    const TArrayView<const FStringView> Names = GetPresetNames();
    for (int32 Index = 0; Index < Names.Num(); ++Index)
    {
        if (Names[Index] == Name)
        {
            return FStringView(reinterpret_cast<const char*>(Texts[Index].GetData()), Texts[Index].Num());
        }
    }
    return {};
}

FString FUILayouts::GetFilePath(FStringView Name, FStringView Directory)
{
    return FPath::Combine(Directory, FString::Format("{}.toml", Name));
}
