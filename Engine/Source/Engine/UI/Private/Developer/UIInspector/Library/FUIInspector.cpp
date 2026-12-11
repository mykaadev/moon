#include "Developer/UIInspector/Library/FUIInspector.h"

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
    int32 Found = -1;
    float FoundArea = 0.0f;
    for (int32 Index = 0; Index < Widgets.Num(); ++Index)
    {
        const FUIWidgetRecord& Widget = Widgets[Index];
        const bool bInside = Point.X >= Widget.Min.X && Point.X < Widget.Max.X && Point.Y >= Widget.Min.Y && Point.Y < Widget.Max.Y;
        if (!bInside)
        {
            continue;
        }
        const float Area = (Widget.Max.X - Widget.Min.X) * (Widget.Max.Y - Widget.Min.Y);
        if (Found == -1 || Area <= FoundArea)
        {
            Found = Index;
            FoundArea = Area;
        }
    }

    TArray<int32> Path;
    for (int32 Index = Found; Index != -1; Index = Widgets[Index].Parent)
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
