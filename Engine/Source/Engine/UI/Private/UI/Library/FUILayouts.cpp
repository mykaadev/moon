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
        TResult<FUILayoutNode> Node = ReadNode(Table, FileName);
        if (Node.IsError())
        {
            return Node.GetError();
        }
        Layout.Nodes.Add(Node.StealValue());
    }
    if (const TResult<void> Checked = CheckChildren(Layout, FileName); Checked.IsError())
    {
        return Checked.GetError();
    }

    for (const FTomlNode& Table : Root["Floating"].GetItems())
    {
        TResult<FUILayoutFloating> Window = ReadFloating(Table, FileName);
        if (Window.IsError())
        {
            return Window.GetError();
        }
        Layout.Floating.Add(Window.StealValue());
    }

    Layout.Panels.Open = Root["Panels"]["Open"].GetStrings();
    Layout.Panels.Closed = Root["Panels"]["Closed"].GetStrings();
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
        Text += WriteNode(Node);
    }
    for (const FUILayoutFloating& Window : Layout.Floating)
    {
        Text += "\n[[Floating]]\n";
        Text += FTomlWriter::Line("Panel", FTomlWriter::String(Window.Panel));
        Text += FTomlWriter::Line("Rect", FString::Format("[{}, {}, {}, {}]", FormatNumber(Window.Position.X), FormatNumber(Window.Position.Y), FormatNumber(Window.Size.X), FormatNumber(Window.Size.Y)));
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
    const int32 Index = Docks.FindName(Name, ECaseSensitivity::Insensitive);
    if (Index == IndexNone)
    {
        return {};
    }
    return static_cast<EUIDock>(Docks.Values[Index]);
}

TResult<FUILayout> FUILayouts::Find(FStringView Name, FStringView Directory)
{
    if (const FPreset* const Preset = FindPreset(Name))
    {
        return Parse(Preset->Text, FString::Format("{} (preset)", Preset->Name));
    }
    const FString File = GetFilePath(Name, Directory);
    if (Directory.IsEmpty() || !FFileSystem::IsFile(File))
    {
        return MakeError("There is no layout named '{}'.", Name);
    }
    return ReadFile(File);
}

TResult<void> FUILayouts::Save(const FUILayout& Layout, FStringView Directory)
{
    return WriteFile(Layout, GetFilePath(Layout.Name, Directory));
}

TResult<FUILayout> FUILayouts::ReadFile(FStringView Path)
{
    const TResult<FString> Text = FFileSystem::ReadTextFile(Path);
    if (Text.IsError())
    {
        return Text.GetError();
    }
    return Parse(Text.GetValue(), Path);
}

TResult<void> FUILayouts::WriteFile(const FUILayout& Layout, FStringView Path)
{
    return FFileSystem::WriteTextFile(Path, ToToml(Layout));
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
    for (const FPreset& Preset : GetPresets())
    {
        Names.Add(FString(Preset.Name));
    }
    Names.Append(Saved);
    return Names;
}

bool FUILayouts::IsPreset(FStringView Name)
{
    return FindPreset(Name) != nullptr;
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
        return MakeError("'{}' is a preset name. Pick another.", Name);
    }
    return {};
}

FString FUILayouts::GetShape(const FUILayout& Layout)
{
    FString Shape;
    for (const FUILayoutNode& Node : Layout.Nodes)
    {
        if (Node.bSplit)
        {
            Shape += FString::Format("{}:{}{},{};", Node.Id, Node.Axis, Node.Children[0], Node.Children[1]);
        }
        else
        {
            Shape += FString::Format("{}:[{}];", Node.Id, FString::Join(Node.Tabs, ","));
        }
    }
    TArray<FString> FloatingIds;
    for (const FUILayoutFloating& Floating : Layout.Floating)
    {
        FloatingIds.Add(Floating.Panel);
    }
    FloatingIds.Sort();
    Shape += FString::Format("F[{}];O[{}]", FString::Join(FloatingIds, ","), FString::Join(Layout.Panels.Open, ","));
    return Shape;
}

TArrayView<const FUILayouts::FPreset> FUILayouts::GetPresets()
{
    const auto AsText = [](TArrayView<const unsigned char> Bytes)
    {
        return FStringView(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num());
    };
    static const FPreset Presets[] = {
        {"Default", AsText(DefaultLayoutData)},
        {"Level design", AsText(LevelDesignLayoutData)},
        {"Debug", AsText(DebugLayoutData)},
        {"Minimal", AsText(MinimalLayoutData)},
        {"Insights", AsText(InsightsLayoutData)},
    };
    return Presets;
}

const FUILayouts::FPreset* FUILayouts::FindPreset(FStringView Name)
{
    for (const FPreset& Preset : GetPresets())
    {
        if (Preset.Name.Equals(Name, ECaseSensitivity::Insensitive))
        {
            return &Preset;
        }
    }
    return nullptr;
}

FString FUILayouts::GetFilePath(FStringView Name, FStringView Directory)
{
    return FPath::Combine(Directory, FString::Format("{}.toml", Name));
}

TResult<FUILayoutNode> FUILayouts::ReadNode(const FTomlNode& Table, FStringView FileName)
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
        const TArray<double> Children = Table["Children"].GetNumbers();
        if (Children.Num() != 2)
        {
            return MakeError("'{}': the split node {} needs two Children.", FileName, Node.Id);
        }
        Node.Children[0] = static_cast<int32>(Children[0]);
        Node.Children[1] = static_cast<int32>(Children[1]);
        return Node;
    }
    Node.Tabs = Table["Tabs"].GetStrings();
    Node.Active = Table["Active"].GetString().Get(FString());
    Node.bCentral = Table["Central"].GetBool().Get(false);
    for (const FString& DockName : Table["Docks"].GetStrings())
    {
        if (const TOptional<EUIDock> Dock = FindDock(DockName))
        {
            Node.Docks.Add(Dock.GetValue());
        }
    }
    return Node;
}

TResult<FUILayoutFloating> FUILayouts::ReadFloating(const FTomlNode& Table, FStringView FileName)
{
    const TArray<double> Rect = Table["Rect"].GetNumbers();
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

TResult<void> FUILayouts::CheckChildren(const FUILayout& Layout, FStringView FileName)
{
    for (const FUILayoutNode& Node : Layout.Nodes)
    {
        for (const int32 Child : Node.Children)
        {
            if (Node.bSplit && FindNode(Layout, Child) == nullptr)
            {
                return MakeError("'{}': the split node {} names the child {}, which does not exist.", FileName, Node.Id, Child);
            }
        }
    }
    return {};
}

FString FUILayouts::FormatNumber(double Value)
{
    return FString::Format("{}", FMath::Round(Value * 1000.0) / 1000.0);
}

FString FUILayouts::WriteNode(const FUILayoutNode& Node)
{
    FString Text = "\n[[Node]]\n";
    Text += FTomlWriter::Line("Id", FTomlWriter::Integer(Node.Id));
    if (Node.bSplit)
    {
        Text += FTomlWriter::Line("Split", FTomlWriter::String(Node.Axis == 'Y' ? "Y" : "X"));
        Text += FTomlWriter::Line("Ratio", FormatNumber(Node.Ratio));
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
            DockNames.Add(FString(GetDockName(Dock)));
        }
        Text += FTomlWriter::Line("Docks", FTomlWriter::Strings(DockNames));
    }
    return Text;
}
