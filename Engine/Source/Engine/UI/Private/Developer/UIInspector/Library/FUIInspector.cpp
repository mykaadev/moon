#include "Developer/UIInspector/Library/FUIInspector.h"

#include "FileSystem/Library/FPath.h"
#include "Platform/MProcess.h"
#include "Reflection/Library/FReflection.h"
#include "UI/Data/FUIStyle.h"

TResult<FVector2> FUIInspector::ParsePoint(FStringView Text)
{
    const int32 Comma = Text.FindChar(',');
    const TOptional<float> X = Comma == IndexNone ? TOptional<float>() : Text.Left(Comma).TrimStartAndEnd().ToFloat();
    const TOptional<float> Y = Comma == IndexNone ? TOptional<float>() : Text.RightChop(Comma + 1).TrimStartAndEnd().ToFloat();
    if (!X.IsSet() || !Y.IsSet())
    {
        return MakeError("'{}' is not a point. Give it as x,y in pixels, such as 120,48.", Text);
    }
    return FVector2{X.GetValue(), Y.GetValue()};
}

TArray<int32> FUIInspector::FindPathAt(TArrayView<const FUIWidgetRecord> Widgets, FVector2 Point)
{
    // Each widget's outermost container comes before it, so one pass finds every widget's layer. A widget counts only
    // inside every container that holds it, so a row scrolled out of its table is not under the point
    TArray<int32> Layers;
    TArray<uint8> Insides;
    Layers.Reserve(Widgets.Num());
    Insides.Reserve(Widgets.Num());
    int32 Found = -1;
    float FoundArea = 0.0f;
    for (int32 Index = 0; Index < Widgets.Num(); ++Index)
    {
        const FUIWidgetRecord& Widget = Widgets[Index];
        const int32 Layer = Widget.Parent == -1 ? Widget.Layer : Layers[Widget.Parent];
        Layers.Add(Layer);
        const bool bInside = (Widget.Parent == -1 || Insides[Widget.Parent] != 0) && Point.X >= Widget.Min.X && Point.X < Widget.Max.X
            && Point.Y >= Widget.Min.Y && Point.Y < Widget.Max.Y;
        Insides.Add(bInside ? 1 : 0);
        if (!bInside)
        {
            continue;
        }
        const float Area = (Widget.Max.X - Widget.Min.X) * (Widget.Max.Y - Widget.Min.Y);
        const int32 FoundLayer = Found == -1 ? 0 : Layers[Found];
        if (Found == -1 || Layer > FoundLayer || (Layer == FoundLayer && Area <= FoundArea))
        {
            Found = Index;
            FoundArea = Area;
        }
    }

    return GetPathTo(Widgets, Found);
}

TArray<int32> FUIInspector::GetPathTo(TArrayView<const FUIWidgetRecord> Widgets, int32 Widget)
{
    TArray<int32> Path;
    for (int32 Index = Widget; Index != -1; Index = Widgets[Index].Parent)
    {
        Path.Insert(Index, 0);
    }
    return Path;
}

FString FUIInspector::DescribeWidget(TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Path)
{
    if (Path.IsEmpty())
    {
        return "No widget there.";
    }
    const FUIWidgetRecord& Widget = Widgets[Path[Path.Num() - 1]];
    FString Text = FString::Format("{} '{}'", Widget.Type, Widget.Id);
    for (int32 Depth = 0; Depth + 1 < Path.Num(); ++Depth)
    {
        const FUIWidgetRecord& Container = Widgets[Path[Depth]];
        Text.Append(Depth == 0 ? " in " : " › ").Append(FString::Format("{} '{}'", Container.Type, Container.Id));
    }
    return Text;
}

FString FUIInspector::DescribePath(TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Path)
{
    FString Text;
    for (int32 Depth = 0; Depth < Path.Num(); ++Depth)
    {
        const FUIWidgetRecord& Widget = Widgets[Path[Depth]];
        const FString Indent = FString::Format("{:{}}", "", Depth * 2);
        Text.Append(FString::Format("{}{} '{}'\n", Indent, Widget.Type, Widget.Id));
        Text.Append(FString::Format("{}  Box     {:.0f}, {:.0f} · {:.0f} × {:.0f}\n", Indent, Widget.Min.X, Widget.Min.Y,
            Widget.Max.X - Widget.Min.X, Widget.Max.Y - Widget.Min.Y));
        Text.Append(FString::Format("{}  State   {}\n", Indent, DescribeState(Widget)));
        // A widget that a file lays out reads the file's styles, which its facts name, and no tokens
        if (Widget.AssetFile.IsEmpty())
        {
            Text.Append(FString::Format("{}  Style   {}\n", Indent, Widget.Tokens.IsEmpty() ? FStringView("-") : Widget.Tokens));
        }
        for (const FUIWidgetRecord::FFact& Fact : Widget.Facts)
        {
            Text.Append(FString::Format("{}  {:<7} {}\n", Indent, Fact.Name, Fact.Value));
        }
        if (!Widget.AssetFile.IsEmpty())
        {
            Text.Append(FString::Format("{}  Asset   {}:{}\n", Indent, GetShortFile(Widget.AssetFile), Widget.AssetLine));
        }
        Text.Append(FString::Format("{}  Code    {}:{}\n", Indent, GetShortFile(Widget.Site.File), Widget.Site.Line));
    }
    return Text;
}

TArray<FString> FUIInspector::GetCodeEditorArguments(FStringView CodeEditor, FStringView File, int32 Line)
{
    TArray<FString> Arguments = FString(CodeEditor).Split(" ", true);
    for (FString& Argument : Arguments)
    {
        Argument = Argument.Replace("{File}", File).Replace("{Line}", FString::Format("{}", Line));
    }
    return Arguments;
}

FString FUIInspector::GetCodeEditorName(FStringView CodeEditor)
{
    const TArray<FString> Words = FString(CodeEditor).Split(" ", true);
    return Words.IsEmpty() ? FString() : FPath::GetFileName(Words[0]);
}

TResult<FString> FUIInspector::OpenCode(FStringView CodeEditor, FStringView File, int32 Line)
{
    if (Line == 0)
    {
        return MakeError("No widget is picked. Pick one, then open its code.");
    }
    const TArray<FString> Arguments = GetCodeEditorArguments(CodeEditor, File, Line);
    if (Arguments.IsEmpty())
    {
        return MakeError("No code editor is set. Give its command line in the setting {}, such as code --goto {{File}}:{{Line}}.",
            CodeEditorSetting);
    }
    FProcessDesc Desc;
    Desc.Arguments = Arguments;
    Desc.WorkingDirectory = FString();
    const TResult<void> Launched = MProcess::Launch(Desc);
    ENGINE_RETURN_IF_ERROR(Launched);
    return FString::Format("Opened {}:{} in {}.", GetShortFile(File), Line, GetCodeEditorName(CodeEditor));
}

void FUIInspector::SetShown(FUIInspectorData& Data, const FUIWidgetRecord* Widget)
{
    const bool bAsset = Widget != nullptr && !Widget->AssetFile.IsEmpty();
    Data.ShownFile = Widget == nullptr ? FString() : (bAsset ? Widget->AssetFile : FString(Widget->Site.File));
    Data.ShownLine = Widget == nullptr ? 0 : (bAsset ? Widget->AssetLine : Widget->Site.Line);
}

FStringView FUIInspector::GetShortFile(FStringView File)
{
    const int32 Engine = File.FindLast("/Engine/Source/");
    if (Engine != IndexNone)
    {
        return File.RightChop(Engine + 1);
    }
    const int32 Projects = File.FindLast("/Projects/");
    return Projects == IndexNone ? File : File.RightChop(Projects + 1);
}

FString FUIInspector::DescribeState(const FUIWidgetRecord& Widget)
{
    FString Text;
    const auto AddWord = [&Text](bool bOn, FStringView Word)
    {
        if (bOn)
        {
            Text.Append(Text.IsEmpty() ? FStringView() : FStringView(" ")).Append(Word);
        }
    };
    AddWord(Widget.bHovered, "hovered");
    AddWord(Widget.bActive, "active");
    AddWord(Widget.bDisabled, "disabled");
    AddWord(Widget.bFocused, "focused");
    return Text.IsEmpty() ? FString("-") : Text;
}

FString FUIInspector::GetWidgetKey(const FUIWidgetRecord& Widget)
{
    return FString::Format("{} '{}' {}:{}", Widget.Type, Widget.Id, GetShortFile(Widget.Site.File), Widget.Site.Line);
}

void FUIInspector::SetPicking(FUIInspectorData& Data, bool bPicking)
{
    Data.bPicking = bPicking;
}

void FUIInspector::Pick(FUIInspectorData& Data, TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Path)
{
    Data.PickedPath.Clear();
    for (const int32 Index : Path)
    {
        Data.PickedPath.Add(GetWidgetKey(Widgets[Index]));
    }
    Data.Folds.Clear();
    Data.bPicking = false;
    Data.bRevealPick = true;
}

TArray<int32> FUIInspector::FindPicked(const FUIInspectorData& Data, TArrayView<const FUIWidgetRecord> Widgets)
{
    // Each level is the first widget with its key inside the level found before
    TArray<int32> Path;
    for (const FString& Key : Data.PickedPath)
    {
        const int32 Parent = Path.IsEmpty() ? -1 : Path.Last();
        int32 Found = -1;
        for (int32 Index = Parent + 1; Index < Widgets.Num() && Found == -1; ++Index)
        {
            const FUIWidgetRecord& Widget = Widgets[Index];
            if (Widget.Parent == Parent && Key.StartsWith(Widget.Type) && GetWidgetKey(Widget) == Key)
            {
                Found = Index;
            }
        }
        if (Found == -1)
        {
            break;
        }
        Path.Add(Found);
    }
    return Path;
}

TArray<FUIInspectorRow> FUIInspector::GetRows(const FUIInspectorData& Data, TArrayView<const FUIWidgetRecord> Widgets,
    TArrayView<const int32> Picked)
{
    TArray<TArray<int32>> Children;
    Children.SetNum(Widgets.Num());
    for (int32 Index = 0; Index < Widgets.Num(); ++Index)
    {
        if (Widgets[Index].Parent != -1)
        {
            Children[Widgets[Index].Parent].Add(Index);
        }
    }
    TArray<FUIInspectorRow> Rows;
    AddRows(Data, Widgets, Picked, Children, -1, 0, "", Rows);
    return Rows;
}

void FUIInspector::AddRows(const FUIInspectorData& Data, TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Picked,
    const TArray<TArray<int32>>& Children, int32 Parent, int32 Depth, FStringView ParentKey, TArray<FUIInspectorRow>& OutRows)
{
    for (int32 Index = 0; Index < Widgets.Num(); ++Index)
    {
        if (Widgets[Index].Parent != Parent)
        {
            continue;
        }
        FUIInspectorRow Row;
        Row.Widget = Index;
        Row.Depth = Depth;
        Row.bHasChildren = !Children[Index].IsEmpty();
        Row.bSelected = !Picked.IsEmpty() && Picked[Picked.Num() - 1] == Index;
        Row.PathKey = FString::Format("{}/{}", ParentKey, GetWidgetKey(Widgets[Index]));
        const bool* const Fold = Data.Folds.Find(Row.PathKey);
        Row.bOpen = Row.bHasChildren && (Fold != nullptr ? *Fold : Picked.Contains(Index));
        const bool bOpen = Row.bOpen;
        const FString Key = Row.PathKey;
        OutRows.Add(MoveTemp(Row));
        if (bOpen)
        {
            AddRows(Data, Widgets, Picked, Children, Index, Depth + 1, Key, OutRows);
        }
    }
}

bool FUIInspector::TakeReveal(FUIInspectorData& Data, const FUIInspectorRow& Row)
{
    if (!Row.bSelected || (!Data.bRevealPick && !Data.bPicking))
    {
        return false;
    }
    Data.bRevealPick = false;
    return true;
}

TArray<int32> FUIInspector::GetShown(const FUIInspectorData& Data, TArrayView<const FUIWidgetRecord> Widgets, TArrayView<const int32> Picked,
    TOptional<FVector2> Mouse)
{
    if (Data.bPicking && Mouse.IsSet())
    {
        TArray<int32> Under = FindPathAt(Widgets, Mouse.GetValue());
        if (!Under.IsEmpty())
        {
            return Under;
        }
    }
    TArray<int32> Shown;
    Shown.Append(Picked.GetData(), Picked.Num());
    return Shown;
}

void FUIInspector::ToggleFold(FUIInspectorData& Data, const FUIInspectorRow& Row)
{
    Data.Folds.FindOrAdd(Row.PathKey) = !Row.bOpen;
}

EUIIcon FUIInspector::GetTypeIcon(FStringView Type)
{
    if (Type == "Window" || Type == "Screen")
    {
        return EUIIcon::LayoutTemplate;
    }
    if (Type == "Panel" || Type == "Properties" || Type == "Table" || Type == "Region")
    {
        return EUIIcon::LayoutPanelTop;
    }
    if (Type == "Text" || Type == "Heading" || Type == "Property")
    {
        return EUIIcon::Type;
    }
    return EUIIcon::MousePointer;
}

FStringView FUIInspector::FindPaddingToken(const FUIWidgetRecord& Widget)
{
    for (const FStringView Token : {FStringView("WindowPadding"), FStringView("FramePadding"), FStringView("CellPadding")})
    {
        if (Widget.Tokens.Contains(Token))
        {
            return Token;
        }
    }
    return {};
}

FVector2 FUIInspector::GetPadding(FStringView Token, const FUIMetrics& Metrics)
{
    const FPropertyInfo* const Property = FReflection::FindProperty(FReflection::GetStruct<FUIMetrics>(), Token);
    return Property != nullptr && Property->Type == EPropertyType::Vector2 ? Property->GetValue<FVector2>(&Metrics) : FVector2::Zero();
}

TArray<FStringView> FUIInspector::GetTokens(const FUIWidgetRecord& Widget)
{
    TArray<FStringView> Tokens;
    FStringView Rest = Widget.Tokens;
    while (!Rest.IsEmpty())
    {
        const int32 Comma = Rest.FindChar(',');
        const FStringView Token = (Comma == IndexNone ? Rest : Rest.Left(Comma)).TrimStartAndEnd();
        if (!Token.IsEmpty())
        {
            Tokens.Add(Token);
        }
        Rest = Comma == IndexNone ? FStringView() : Rest.RightChop(Comma + 1);
    }
    return Tokens;
}

TOptional<FString> FUIInspector::GetTokenText(const FUIStyle& Style, FStringView Token)
{
    EPropertyType Type = EPropertyType::Float;
    const void* const Value = FindToken(const_cast<FUIStyle&>(Style), Token, Type);
    if (Value == nullptr)
    {
        return {};
    }
    if (Type == EPropertyType::Color)
    {
        const FColor Color = *static_cast<const FColor*>(Value);
        return Color.A == 255 ? FString::Format("#{:02X}{:02X}{:02X}", Color.R, Color.G, Color.B) : Color.ToText();
    }
    if (Type == EPropertyType::Vector2)
    {
        const FVector2 Size = *static_cast<const FVector2*>(Value);
        return FString::Format("{:g}, {:g}", Size.X, Size.Y);
    }
    return FString::Format("{:g}", *static_cast<const float*>(Value));
}

TOptional<FColor> FUIInspector::GetTokenColor(const FUIStyle& Style, FStringView Token)
{
    EPropertyType Type = EPropertyType::Float;
    const void* const Value = FindToken(const_cast<FUIStyle&>(Style), Token, Type);
    if (Value == nullptr || Type != EPropertyType::Color)
    {
        return {};
    }
    return *static_cast<const FColor*>(Value);
}

bool FUIInspector::SetToken(FUIStyle& Style, FStringView Token, FStringView Text)
{
    EPropertyType Type = EPropertyType::Float;
    void* const Value = FindToken(Style, Token, Type);
    const FStringView Trimmed = Text.TrimStartAndEnd();
    if (Value == nullptr)
    {
        return false;
    }
    if (Type == EPropertyType::Color)
    {
        const TOptional<FColor> Color = FColor::FromText(Trimmed);
        if (Color.IsSet())
        {
            *static_cast<FColor*>(Value) = Color.GetValue();
        }
        return Color.IsSet();
    }
    if (Type == EPropertyType::Vector2)
    {
        const int32 Comma = Trimmed.FindChar(',');
        const TOptional<float> X = Comma == IndexNone ? TOptional<float>() : ParseSize(Trimmed.Left(Comma));
        const TOptional<float> Y = Comma == IndexNone ? TOptional<float>() : ParseSize(Trimmed.RightChop(Comma + 1));
        if (X.IsSet() && Y.IsSet())
        {
            *static_cast<FVector2*>(Value) = FVector2{X.GetValue(), Y.GetValue()};
        }
        return X.IsSet() && Y.IsSet();
    }
    const TOptional<float> Size = ParseSize(Trimmed);
    if (Size.IsSet())
    {
        *static_cast<float*>(Value) = Size.GetValue();
    }
    return Size.IsSet();
}

void FUIInspector::EditToken(FUIInspectorData& Data, const FUIStyle& Style, FStringView Token, FStringView Text)
{
    const FString Name(Token);
    if (!Data.TokenOriginals.Contains(Name))
    {
        const TOptional<FString> Original = GetTokenText(Style, Token);
        if (!Original.IsSet())
        {
            return;
        }
        Data.TokenOriginals.Add(Name, Original.GetValue());
    }
    Data.TokenEdits.Add(Name, FString(Text));
}

FString FUIInspector::GetTokenEdit(const FUIInspectorData& Data, const FUIStyle& Style, FStringView Token)
{
    if (const FString* const Edit = Data.TokenEdits.Find(FString(Token)))
    {
        return *Edit;
    }
    return GetTokenText(Style, Token).Get(FString());
}

bool FUIInspector::IsTokenChanged(const FUIInspectorData& Data, FStringView Token)
{
    const FString Name(Token);
    const FString* const Edit = Data.TokenEdits.Find(Name);
    const FString* const Original = Data.TokenOriginals.Find(Name);
    return Edit != nullptr && Original != nullptr && Edit->View().TrimStartAndEnd() != Original->View();
}

void FUIInspector::ResetToken(FUIInspectorData& Data, FUIStyle& Style, FStringView Token)
{
    const FString Name(Token);
    if (const FString* const Original = Data.TokenOriginals.Find(Name))
    {
        static_cast<void>(SetToken(Style, Token, *Original));
    }
    Data.TokenEdits.Remove(Name);
    Data.TokenOriginals.Remove(Name);
}

void FUIInspector::ResetTokens(FUIInspectorData& Data, FUIStyle& Style)
{
    for (const FString& Token : Data.TokenOriginals.GetKeys())
    {
        ResetToken(Data, Style, Token);
    }
}

bool FUIInspector::ApplyTokenEdits(const FUIInspectorData& Data, FUIStyle& Style)
{
    bool bChanged = false;
    for (const auto& [Token, Text] : Data.TokenEdits)
    {
        const TOptional<FString> Before = GetTokenText(Style, Token);
        if (SetToken(Style, Token, Text))
        {
            bChanged |= !(GetTokenText(Style, Token) == Before);
        }
    }
    return bChanged;
}

void* FUIInspector::FindToken(FUIStyle& Style, FStringView Token, EPropertyType& OutType)
{
    if (const FPropertyInfo* const Color = FReflection::FindProperty(FReflection::GetStruct<FUIColors>(), Token))
    {
        OutType = Color->Type;
        return Color->GetAddress(&Style.Colors);
    }
    if (const FPropertyInfo* const Size = FReflection::FindProperty(FReflection::GetStruct<FUIMetrics>(), Token))
    {
        OutType = Size->Type;
        return Size->GetAddress(&Style.Metrics);
    }
    return nullptr;
}

TOptional<float> FUIInspector::ParseSize(FStringView Text)
{
    const TOptional<float> Size = Text.TrimStartAndEnd().ToFloat();
    if (!Size.IsSet() || Size.GetValue() < 0.0f || Size.GetValue() > 120.0f)
    {
        return {};
    }
    return Size;
}
