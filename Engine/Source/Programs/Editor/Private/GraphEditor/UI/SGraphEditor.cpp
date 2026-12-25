#include "GraphEditor/UI/SGraphEditor.h"

#include "Common/Library/FEditorFields.h"
#include "GraphEditor/Library/FGraphEditor.h"
#include "Graphs/Library/FGraphLevels.h"
#include "Graphs/UI/SGraph.h"
#include "MEditor.h"
#include "Menus/UI/SMenuList.h"
#include "Properties/Library/FProperties.h"
#include "Properties/UI/SPropertyGrid.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUIScopes.h"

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

SGraphEditor::SGraphEditor(MEditor& InEditor, FGraphEditorData& InData)
    : Editor(InEditor), Data(InData)
{
}

void SGraphEditor::Draw(FVector2 Size)
{
    SUI::BeginRegion("GraphEditor", Size);
    if (!Data.Problem.IsEmpty())
    {
        SUI::TextWrapped(FString::Format("The file cannot be read. {}", Data.Problem), EUITone::Error);
        SUI::EndRegion();
        return;
    }
    const bool bPane = Data.bShowPane && Data.Panes.IsValidIndex(Data.Pane);
    if (bPane)
    {
        const float Scale = SUI::Scaled(1.0f);
        const float Most = FMath::Max(FMath::Min(MostPane * Scale, Size.X * 0.45f), LeastPane * Scale);
        float Width = FMath::Clamp(Data.PaneWidth * Scale, LeastPane * Scale, Most);
        DrawPanes(FVector2(Width, Size.Y));
        SUI::SameLine(0.0f);
        (void)SUI::Splitter("GraphEditor.PaneWidth", Width, LeastPane * Scale, Most, Size.Y);
        Data.PaneWidth = Width / Scale;
        SUI::SameLine(0.0f);
    }
    DrawGraph(SUI::GetAvailableSize());
    SUI::EndRegion();
}

void SGraphEditor::DrawPanes(FVector2 Size)
{
    SUI::BeginRegion("GraphEditor.Panes", Size);
    if (Data.Panes.Num() > 1)
    {
        TArray<FStringView> Titles;
        for (const FGraphEditorPane& Each : Data.Panes)
        {
            Titles.Add(Each.Title);
        }
        (void)SUI::Segmented("GraphEditor.Pane", Titles, Data.Pane, {}, Size.X);
    }
    Data.Panes[Data.Pane].Pane->Draw(SUI::GetAvailableSize());
    SUI::EndRegion();
}

void SGraphEditor::DrawGraph(FVector2 Size)
{
    SUI::BeginRegion("GraphEditor.Graph", Size);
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
        return FGraphEditor::CheckLink(Data, Link);
    };
    Editing.DrawField = [this](const FGraphNodeView& Node, FStringView Field, FStringView Hint, float Width)
    {
        DrawField(Node, Field, Hint, Width);
    };

    // Only now, as the bar can go to another level
    Shown = Data.Picture;
    for (const FGraphEditorPane& Each : Data.Panes)
    {
        Each.Pane->Choose(Data.View.Chosen);
        Each.Pane->Update(Shown, Data.Level);
    }
    const FGraphEvent Event = SGraph::Edit(Shown, Data.View, SUI::GetAvailableSize(), Editing);
    FGraphEditor::Handle(Data, Editor, Event);
    RunKeys();
    DrawMenu();
    SUI::EndRegion();
}

void SGraphEditor::DrawField(const FGraphNodeView& Node, FStringView Field, FStringView Hint, float Width)
{
    const TResult<FGraphPart> Part = FGraphEditor::GetGraph(Data).FindPart(Node.Id);
    if (Part.IsError())
    {
        return;
    }
    FPropertyGridContext Context = FEditorFields::MakeContext(Editor);
    Context.WholeStruct = Data.Kind->Struct;
    Context.Whole = Data.Values.Get();
    Context.bCompact = true;
    Context.Hint = Hint;
    const TOptional<FPropertyRowView> Row = FProperties::BuildRow("Field", *Part->Struct, Part->Object, Field, Context);
    if (Row.IsSet() && Row->Type == EPropertyRow::Value && SPropertyGrid::DrawValue(*Row, Context, Width, {}))
    {
        Data.bChanged = true;
        (void)Data.Edited.AddUnique(Node.Id);
    }
}

void SGraphEditor::DrawBar()
{
    if (!Data.Panes.IsEmpty())
    {
        if (SUI::IconButton(Data.bShowPane ? EUIIcon::ChevronLeft : EUIIcon::ChevronRight, Data.bShowPane ? "Hide the panel at the left" : "Show the panel at the left"))
        {
            Data.bShowPane = !Data.bShowPane;
        }
        SUI::SameLine();
    }
    {
        const SUIDisabledScope Disabled(Data.bReadOnly);
        if (SUI::Button("Add Node", EUIButton::Secondary, EUIIcon::Plus))
        {
            // In the middle of what shows
            FGraphEvent Event;
            Event.Type = EGraphEvent::Add;
            Event.Place = FVector2(FMath::Round(Data.View.View.Center.X), FMath::Round(Data.View.View.Center.Y));
            FGraphEditor::OpenAddMenu(Data, Editor, Event);
        }
        SUI::Tooltip("Add Node  (Tab)\nA right click or a double click on the graph adds a node there.");
        SUI::SameLine();
        if (SUI::Button("Tidy"))
        {
            FGraphEditor::Run(Data, Editor, EGraphEditorAction::Tidy);
        }
        SUI::Tooltip("Tidy\nPlaces the nodes in columns, each one to the right of those that link to it.");
    }
    SUI::SameLine();
    if (SUI::IconButton(EUIIcon::Maximize, "Show All  (F)"))
    {
        FGraphEditor::Run(Data, Editor, EGraphEditorAction::ShowAll);
    }

    // The way from the top to what shows
    if (!Data.Level.IsEmpty())
    {
        const MGraph Graph = FGraphEditor::GetGraph(Data);
        TOptional<FString> Chosen;
        SUI::SameLine(12.0f);
        SUI::AlignToFields();
        if (SUI::Link(Data.Kind->Struct->DisplayName, EUIFont::Text))
        {
            Chosen = FString();
        }
        for (const FString& Level : FGraphLevels::GetPath(Graph, Data.Level))
        {
            const SUIIdScope Scope(Level);
            SUI::SameLine();
            SUI::Text("\xE2\x80\xBA", EUITone::Faint);
            SUI::SameLine();
            const FString Name = FGraphLevels::GetName(Graph, Level);
            if (Level == Data.Level)
            {
                SUI::Text(Name);
            }
            else if (SUI::Link(Name, EUIFont::Text))
            {
                Chosen = Level;
            }
        }
        if (Chosen.IsSet())
        {
            FGraphEditor::GoTo(Data, *Chosen);
        }
    }
    if (!Data.Problems.IsEmpty())
    {
        SUI::SameLine(12.0f);
        if (SUI::Button(FString::Format("{} {}", Data.Problems.Num(), Data.Problems.Num() == 1 ? "Problem" : "Problems"), EUIButton::Ghost, EUIIcon::TriangleAlert))
        {
            SMenuList::Notify(ShowProblem());
        }
        TArray<FString> Lines;
        for (const FGraphProblem& Problem : Data.Problems)
        {
            Lines.Add(Problem.Message);
        }
        SUI::Tooltip(FString::Join(Lines, "\n"));
    }
    SUI::SameLine(12.0f);
    SGraph::DrawFind(Data.Picture, Data.View, SUI::Scaled(FindWidth));
}

TResult<FString> SGraphEditor::ShowProblem()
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
        ENGINE_RETURN_IF_ERROR(FGraphEditor::Select(Data, Part));
    }
    return Data.Problems[Next].Message;
}

void SGraphEditor::DrawMenu()
{
    if (Data.bOpenMenu)
    {
        SUI::OpenPopupMenu(MenuId);
        Data.bOpenMenu = false;
    }
    if (!SUI::BeginPopupMenu(MenuId))
    {
        Data.View.Dropped.Reset();
        return;
    }
    const FMenuChoice Choice = Data.bSearchMenu ? SMenuList::DrawSearched(Data.Menu, "Search nodes") : SMenuList::Draw(Data.Menu);
    if (Choice.IsSet())
    {
        const FMenuItem Item = Data.Menu[Choice.Index];
        SMenuList::Notify(FGraphEditor::RunItem(Data, Editor, Item));
    }
    SUI::EndPopupMenu();
}

void SGraphEditor::RunKeys()
{
    if (!SUI::IsPanelFocused() || Data.View.Drag != EGraphDrag::None)
    {
        return;
    }
    SUI::HoldShortcut("Tab");
    if (SUI::IsShortcutPressed("Tab"))
    {
        FGraphEvent Event;
        Event.Type = EGraphEvent::Add;
        Event.Place = FVector2(FMath::Round(Data.View.DragEnd.X), FMath::Round(Data.View.DragEnd.Y));
        FGraphEditor::OpenAddMenu(Data, Editor, Event);
    }
    for (const FGraphKey& Key : Keys)
    {
        SUI::HoldShortcut(Key.Shortcut);
        if (SUI::IsShortcutPressed(Key.Shortcut))
        {
            // A paste or a comment goes to the mouse
            Data.Pending = FGraphEvent();
            Data.Pending.Place = FVector2(FMath::Round(Data.View.DragEnd.X), FMath::Round(Data.View.DragEnd.Y));
            FGraphEditor::Run(Data, Editor, Key.Action);
        }
    }
}
