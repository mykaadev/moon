#include "Editor/GraphEditor/Widgets/WGraphEditorWidget.h"

#include "Authoring/Graphs/Libraries/LGraphLevelsLibrary.h"
#include "Core/Reflection/Libraries/LPropertyPathsLibrary.h"
#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/GraphEditor/Libraries/LGraphEditorLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Graphs/Widgets/WGraphWidget.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Properties/Libraries/LPropertiesLibrary.h"
#include "EditorFramework/Properties/Widgets/WPropertyGridWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"

// The menu that adds nodes, or that of a part
static constexpr FStringView MenuId = "GraphEditor.Menu";

// The width of the find field, in UI pixels
static constexpr float FindWidth = 170.0f;

// How wide the panes get, in UI pixels
static constexpr float LeastPane = 170.0f;
static constexpr float MostPane = 460.0f;

// A key and what it does
struct FGraphKey final
{
    /** InShortcut does InAction */
    constexpr FGraphKey(FStringView InShortcut, EGraphEditorAction InAction)
        : Shortcut(InShortcut), Action(InAction)
    {
    }

    /** The key */
    FStringView Shortcut;

    /** What it does */
    EGraphEditorAction Action = EGraphEditorAction::ShowAll;
};

static constexpr FGraphKey Keys[] = {
    FGraphKey("Del", EGraphEditorAction::Delete),
    FGraphKey("Ctrl A", EGraphEditorAction::ChooseAll),
    FGraphKey("Escape", EGraphEditorAction::ChooseNone),
    FGraphKey("Ctrl X", EGraphEditorAction::Cut),
    FGraphKey("Ctrl C", EGraphEditorAction::Copy),
    FGraphKey("Ctrl V", EGraphEditorAction::Paste),
    FGraphKey("Ctrl D", EGraphEditorAction::Duplicate),
    FGraphKey("Ctrl G", EGraphEditorAction::Group),
    FGraphKey("Ctrl Shift G", EGraphEditorAction::Ungroup),
    FGraphKey("C", EGraphEditorAction::Comment),
};

WGraphEditorWidget::WGraphEditorWidget(MEditor& InEditor, FGraphEditorData& InData)
    : Editor(InEditor), Data(InData)
{
}

void WGraphEditorWidget::Draw(FVector2 Size)
{
    LUILibrary::BeginRegion("GraphEditor", Size);
    if (!Data.Problem.IsEmpty())
    {
        LUILibrary::TextWrapped(FString::Format("The file cannot be read. {}", Data.Problem), EUITone::Error);
        LUILibrary::EndRegion();
        return;
    }
    const bool bPane = Data.bShowPane && Data.Pane < Data.PanelCount;
    if (bPane)
    {
        const float Scale = LUILibrary::Scaled(1.0f);
        const float Most = LMathLibrary::Max(LMathLibrary::Min(MostPane * Scale, Size.X * 0.45f), LeastPane * Scale);
        float Width = LMathLibrary::Clamp(Data.PaneWidth * Scale, LeastPane * Scale, Most);
        DrawPanes(FVector2(Width, Size.Y));
        LUILibrary::SameLine(0.0f);
        (void)LUILibrary::Splitter("GraphEditor.PaneWidth", Width, LeastPane * Scale, Most, Size.Y);
        Data.PaneWidth = Width / Scale;
        LUILibrary::SameLine(0.0f);
    }
    DrawGraph(LUILibrary::GetAvailableSize());
    LUILibrary::EndRegion();
}

void WGraphEditorWidget::DrawPanes(FVector2 Size)
{
    LUILibrary::BeginRegion("GraphEditor.Panes", Size);
    if (Data.PanelCount > 1)
    {
        TArray<FStringView> Titles;
        for (int32 Index = 0; Index < Data.PanelCount; ++Index)
        {
            Titles.Add(Data.Panes[Index].Title);
        }
        (void)LUILibrary::Segmented("GraphEditor.Pane", Titles, Data.Pane, {}, Size.X);
    }
    Data.Panes[Data.Pane].Pane->Draw(LUILibrary::GetAvailableSize());
    LUILibrary::EndRegion();
}

void WGraphEditorWidget::DrawGraph(FVector2 Size)
{
    LUILibrary::BeginRegion("GraphEditor.Graph", Size);
    DrawBar();
    FGraphEditing Editing;
    for (const FGraphEditorPane& Each : Data.Panes)
    {
        if (!Each.Pane->GetDropType().IsEmpty())
        {
            Editing.DropTypes.Add(FString(Each.Pane->GetDropType()));
        }
    }
    Editing.bReadOnly = Data.bReadOnly;
    Editing.CanLink = [this](const FGraphEvent& Link)
    {
        return LGraphEditorLibrary::CheckLink(Data, Link);
    };
    Editing.DrawField = [this](const FGraphNodeView& Node, FStringView Field, FStringView Hint, float Width)
    {
        DrawField(Node, Field, Hint, Width);
    };

    // Only now, as the bar can go to another level
    Shown = Data.Picture;
    for (const FGraphEditorPane& Each : Data.Panes)
    {
        if (Data.bChanged)
        {
            // A value that is dragged is not in the file yet
            Each.Pane->Read(LGraphEditorLibrary::GetGraph(Data));
        }
        Each.Pane->Choose(Data.View.Chosen);
        Each.Pane->Update(Shown, Data.Level);
    }
    const FGraphEvent Event = WGraphWidget::Edit(Shown, Data.View, LUILibrary::GetAvailableSize(), Editing);
    LGraphEditorLibrary::Handle(Data, Editor, Event);
    RunKeys();
    DrawMenu();
    LUILibrary::EndRegion();
}

void WGraphEditorWidget::DrawField(const FGraphNodeView& Node, FStringView Field, FStringView Hint, float Width)
{
    const TResult<FGraphPart> Part = LGraphEditorLibrary::GetGraph(Data).FindPart(Node.Id);
    const TResult<FPropertyTarget> Target = Part.IsOk() ? LPropertyPathsLibrary::Find(*Part->Struct, Part->Object, Field) : TResult<FPropertyTarget>(Part.GetError());
    if (Target.IsError())
    {
        return;
    }
    FPropertyGridContext Context = LEditorFieldsLibrary::MakeContext(Editor);
    Context.WholeStruct = Data.Kind->Struct;
    Context.Whole = Data.Values.Get();
    Context.bCompact = true;
    Context.Hint = Hint;
    const TOptional<FPropertyRowView> Row = LPropertiesLibrary::BuildRow("Field", *Target->Owner, Target->Object, Target->Property->Name, Context);
    if (Row.IsSet() && Row->Type == EPropertyRow::Value && WPropertyGridWidget::DrawValue(*Row, Context, Width, {}))
    {
        Data.bChanged = true;
        (void)Data.Edited.AddUnique(Node.Id);
    }
}

void WGraphEditorWidget::DrawBar()
{
    if (Data.PanelCount > 0)
    {
        if (LUILibrary::IconButton(Data.bShowPane ? EUIIcon::ChevronLeft : EUIIcon::ChevronRight, Data.bShowPane ? "Hide the panel at the left" : "Show the panel at the left"))
        {
            Data.bShowPane = !Data.bShowPane;
        }
        LUILibrary::SameLine();
    }
    {
        const MUIDisabledScope Disabled(Data.bReadOnly);
        if (LUILibrary::Button("Add Node", EUIButton::Secondary, EUIIcon::Plus))
        {
            // In the middle of what shows
            FGraphEvent Event;
            Event.Type = EGraphEvent::Add;
            Event.Place = FVector2(LMathLibrary::Round(Data.View.View.Center.X), LMathLibrary::Round(Data.View.View.Center.Y));
            LGraphEditorLibrary::OpenAddMenu(Data, Editor, Event);
        }
        LUILibrary::Tooltip("Add Node  (Tab)\nA right click or a double click on the graph adds a node there.");
        LUILibrary::SameLine();
        if (LUILibrary::Button("Tidy"))
        {
            LGraphEditorLibrary::Run(Data, Editor, EGraphEditorAction::Tidy);
        }
        LUILibrary::Tooltip("Tidy\nPlaces the nodes in columns, each one to the right of those that link to it.");
    }
    LUILibrary::SameLine();
    if (LUILibrary::IconButton(EUIIcon::Maximize, "Show All  (F)"))
    {
        LGraphEditorLibrary::Run(Data, Editor, EGraphEditorAction::ShowAll);
    }

    // The way from the top to what shows
    if (!Data.Level.IsEmpty())
    {
        const MGraph Graph = LGraphEditorLibrary::GetGraph(Data);
        TOptional<FString> Chosen;
        LUILibrary::SameLine(12.0f);
        LUILibrary::AlignToFields();
        if (LUILibrary::Link(Data.Kind->Struct->DisplayName, EUIFont::Text))
        {
            Chosen = FString();
        }
        for (const FString& Level : LGraphLevelsLibrary::GetPath(Graph, Data.Level))
        {
            const MUIIdScope Scope(Level);
            LUILibrary::SameLine();
            LUILibrary::Text("\xE2\x80\xBA", EUITone::Faint);
            LUILibrary::SameLine();
            const FString Name = LGraphLevelsLibrary::GetName(Graph, Level);
            if (Level == Data.Level)
            {
                LUILibrary::Text(Name);
            }
            else if (LUILibrary::Link(Name, EUIFont::Text))
            {
                Chosen = Level;
            }
        }
        if (Chosen.IsSet())
        {
            LGraphEditorLibrary::GoTo(Data, *Chosen);
        }
    }
    if (!Data.Problems.IsEmpty())
    {
        LUILibrary::SameLine(12.0f);
        if (LUILibrary::Button(FString::Format("{} {}", Data.Problems.Num(), Data.Problems.Num() == 1 ? "Problem" : "Problems"), EUIButton::Ghost, EUIIcon::TriangleAlert))
        {
            WMenuListWidget::Notify(ShowProblem());
        }
        TArray<FString> Lines;
        for (const FGraphProblem& Problem : Data.Problems)
        {
            Lines.Add(Problem.Message);
        }
        LUILibrary::Tooltip(FString::Join(Lines, "\n"));
    }
    LUILibrary::SameLine(12.0f);
    WGraphWidget::DrawFind(Data.Picture, Data.View, LUILibrary::Scaled(FindWidth));
}

TResult<FString> WGraphEditorWidget::ShowProblem()
{
    // The next one after the part that is chosen
    int32 Next = 0;
    for (int32 Index = 0; Index < Data.Problems.Num(); ++Index)
    {
        if (Data.View.Chosen.Contains(Data.Problems[Index].Part))
        {
            Next = (Index + 1) % Data.Problems.Num();
        }
    }
    const FString Part = Data.Problems[Next].Part;
    if (!Part.IsEmpty())
    {
        ENGINE_RETURN_IF_ERROR(LGraphEditorLibrary::Select(Data, Part));
    }
    return Data.Problems[Next].Message;
}

void WGraphEditorWidget::DrawMenu()
{
    if (Data.bOpenMenu)
    {
        LUILibrary::OpenPopupMenu(MenuId);
        Data.bOpenMenu = false;
    }
    if (!LUILibrary::BeginPopupMenu(MenuId))
    {
        Data.View.Dropped.Reset();
        return;
    }
    const FMenuChoice Choice = Data.bSearchMenu ? WMenuListWidget::DrawSearched(Data.Menu, "Search nodes") : WMenuListWidget::Draw(Data.Menu);
    if (Choice.IsSet())
    {
        const FMenuItem Item = Data.Menu[Choice.Index];
        WMenuListWidget::Notify(LGraphEditorLibrary::RunItem(Data, Editor, Item));
    }
    LUILibrary::EndPopupMenu();
}

void WGraphEditorWidget::RunKeys()
{
    if (!LUILibrary::IsPanelFocused() || Data.View.Drag != EGraphDrag::None)
    {
        return;
    }
    LUILibrary::HoldShortcut("Tab");
    if (LUILibrary::IsShortcutPressed("Tab"))
    {
        FGraphEvent Event;
        Event.Type = EGraphEvent::Add;
        Event.Place = FVector2(LMathLibrary::Round(Data.View.DragEnd.X), LMathLibrary::Round(Data.View.DragEnd.Y));
        LGraphEditorLibrary::OpenAddMenu(Data, Editor, Event);
    }
    for (const FGraphKey& Key : Keys)
    {
        LUILibrary::HoldShortcut(Key.Shortcut);
        if (LUILibrary::IsShortcutPressed(Key.Shortcut))
        {
            // A paste or a comment goes to the mouse
            Data.Pending = FGraphEvent();
            Data.Pending.Place = FVector2(LMathLibrary::Round(Data.View.DragEnd.X), LMathLibrary::Round(Data.View.DragEnd.Y));
            LGraphEditorLibrary::Run(Data, Editor, Key.Action);
        }
    }
}
