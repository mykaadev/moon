#include "Developer/UIInspector/Library/FUIInspector.h"

#include "UI/Data/FUIStyle.h"
#include "UI/MUIContext.h"

#include <imgui.h>

MUIWidgetRecorder* FUIInspector::FindRecorder()
{
    if (ImGui::GetCurrentContext() == nullptr || ImGui::GetIO().UserData == nullptr)
    {
        return nullptr;
    }
    return &MUIContext::Get().GetRecorder();
}

TArray<int32> FUIInspector::FindPathAt(TArrayView<const FUIWidgetRecord> Widgets, FVector2 Point)
{
    // Each widget's outermost container comes before it, so one pass finds every widget's layer
    TArray<int32> Layers;
    Layers.Reserve(Widgets.Num());
    int32 Found = -1;
    float FoundArea = 0.0f;
    for (int32 Index = 0; Index < Widgets.Num(); ++Index)
    {
        const FUIWidgetRecord& Widget = Widgets[Index];
        const int32 Layer = Widget.Parent == -1 ? Widget.Layer : Layers[Widget.Parent];
        Layers.Add(Layer);
        const bool bInside = Point.X >= Widget.Min.X && Point.X < Widget.Max.X && Point.Y >= Widget.Min.Y && Point.Y < Widget.Max.Y;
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
    FString Text = FString::Format("{} '{}'", Widget.Kind, Widget.Id);
    for (int32 Depth = 0; Depth + 1 < Path.Num(); ++Depth)
    {
        const FUIWidgetRecord& Container = Widgets[Path[Depth]];
        Text.Append(Depth == 0 ? " in " : " › ").Append(FString::Format("{} '{}'", Container.Kind, Container.Id));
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
        Text.Append(FString::Format("{}{} '{}'\n", Indent, Widget.Kind, Widget.Id));
        Text.Append(FString::Format("{}  Box     {:.0f}, {:.0f} · {:.0f} × {:.0f}\n", Indent, Widget.Min.X, Widget.Min.Y,
            Widget.Max.X - Widget.Min.X, Widget.Max.Y - Widget.Min.Y));
        Text.Append(FString::Format("{}  State   {}\n", Indent, DescribeState(Widget)));
        Text.Append(FString::Format("{}  Style   {}\n", Indent, Widget.Tokens.IsEmpty() ? FStringView("-") : Widget.Tokens));
        Text.Append(FString::Format("{}  Code    {}:{}\n", Indent, GetShortFile(Widget.Site.File), Widget.Site.Line));
    }
    return Text;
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
    return FString::Format("{} '{}' {}:{}", Widget.Kind, Widget.Id, GetShortFile(Widget.Site.File), Widget.Site.Line);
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
            if (Widget.Parent == Parent && Key.StartsWith(Widget.Kind) && GetWidgetKey(Widget) == Key)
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
        FUIInspectorRow Row{
            .Widget = Index,
            .Depth = Depth,
            .bHasChildren = !Children[Index].IsEmpty(),
            .bSelected = !Picked.IsEmpty() && Picked[Picked.Num() - 1] == Index,
            .PathKey = FString::Format("{}/{}", ParentKey, GetWidgetKey(Widgets[Index])),
        };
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

EUIIcon FUIInspector::GetKindIcon(FStringView Kind)
{
    if (Kind == "Window" || Kind == "Screen")
    {
        return EUIIcon::LayoutTemplate;
    }
    if (Kind == "Panel" || Kind == "Properties" || Kind == "Table" || Kind == "Region")
    {
        return EUIIcon::LayoutPanelTop;
    }
    if (Kind == "Text" || Kind == "Heading" || Kind == "Property")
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
    if (Token == "WindowPadding")
    {
        return Metrics.WindowPadding;
    }
    if (Token == "FramePadding")
    {
        return Metrics.FramePadding;
    }
    return Metrics.CellPadding;
}
