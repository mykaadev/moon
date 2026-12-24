#include "OutlinerPanel/Library/FOutliner.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FWorldCommands.h"
#include "Common/Library/FEntityIcons.h"
#include "Components/Data/Components.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "OutlinerPanel/Library/FOutlinerSteps.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "SceneEditing/MSceneDocument.h"
#include "UI/MUIContext.h"
#include "ViewportPanel/Library/FViewport.h"

void FOutliner::RegisterCommands(MEditorTool& Tool, FOutlinerData& Data, MEditor& Editor)
{
    FCommandDesc Rename = FCommandDesc("outliner.rename", "Rename");
    Rename.Category = "Entity";
    Rename.Description = "Renames the selected entity in place, in the Outliner.";
    Rename.Shortcut = "F2";
    Rename.RunsWhen = "while one entity is selected and the game is stopped";
    Rename.CanRun = [&Editor]()
    {
        return CanRename(Editor);
    };
    Rename.Run = [&Data, &Editor](const MCommandArguments&) -> TResult<FCommandResult>
    {
        StartRename(Data, Editor);
        return FCommandResult();
    };
    Tool.RegisterCommand(MoveTemp(Rename));
}

FOutlinerList FOutliner::GatherList(const FOutlinerData& Data, MEditor& Editor, bool bKeepOrder)
{
    // Every entity, by label, with whether it passes the search and the filters
    FOutlinerList List;
    Editor.GetShownWorld().Each<FNameComponent>(
        [&List](MEntity Entity, const FNameComponent& Name)
    {
        // The scene's settings show in Details with nothing selected; generated ones nowhere
        if (!Entity.HasComponent<FSceneSettingsComponent>() && !Entity.HasComponent<FGeneratedComponent>())
        {
            FOutlinerRow Row;
            Row.Entity = Entity;
            Row.Parent = Entity.GetParent();
            Row.Type = FEntityIcons::GetName(FEntityIcons::GetType(Entity));
            Row.SortName = Name.Name.ToLower();
            List.Rows.Add(MoveTemp(Row));
        }
    });
    if (bKeepOrder)
    {
        FOutlinerSteps::KeepSortNames(List, Data.List);
    }
    FOutlinerSteps::SortRows(List, Data.List);
    FOutlinerSteps::MarkRows(Data, Editor, List);
    FOutlinerSteps::LinkRows(List);

    // The folders of the roots, when they group the list, then the lines to draw
    if (Data.bShowFolders && IsTree(Data))
    {
        List.Folders = FOutlinerSteps::GetRootFolders(List);
    }
    BuildLines(Data, List);
    return List;
}

void FOutliner::BuildLines(const FOutlinerData& Data, FOutlinerList& List)
{
    List.Lines.SetNum(0);
    if (!IsTree(Data))
    {
        // A search or a filter shows the matching entities in one flat list
        for (int32 Index = 0; Index < List.Rows.Num(); ++Index)
        {
            FOutlinerSteps::AddLine(Data, List, Index, 0, false);
        }
        return;
    }

    // Folders first, with their roots; then the roots outside any folder
    const TMap<FString, TArray<int32>> FolderRoots = FOutlinerSteps::GetFolderRoots(List);
    for (int32 Folder = 0; Folder < List.Folders.Num(); ++Folder)
    {
        const TArray<int32>* const Roots = FolderRoots.Find(List.Folders[Folder]);
        const bool bFolded = Data.FoldedFolders.Contains(List.Folders[Folder]);
        FOutlinerLine Line;
        Line.bFolder = true;
        Line.Index = Folder;
        Line.bHasChildren = Roots != nullptr;
        Line.bFolded = bFolded;
        List.Lines.Add(Line);
        if (bFolded || Roots == nullptr)
        {
            continue;
        }
        for (const int32 Root : *Roots)
        {
            FOutlinerSteps::AddLine(Data, List, Root, 1, true);
        }
    }
    for (int32 Index = 0; Index < List.Rows.Num(); ++Index)
    {
        const FOutlinerRow& Row = List.Rows[Index];
        if (!Row.Parent.IsValid() && (!Data.bShowFolders || Row.Entity.GetFolder().IsEmpty()))
        {
            FOutlinerSteps::AddLine(Data, List, Index, 0, true);
        }
    }
}

void FOutliner::Refresh(FOutlinerData& Data, MEditor& Editor, bool bPressed)
{
    // A new selection unfolds the way to its primary entity once
    const MEntity Primary = Editor.GetSelection();
    const bool bFollow = Follow(Data, Editor.GetSelectionSerial(), Primary);

    // A game changes its world in any frame, and so does a change that is still being made
    FOutlinerKey Key;
    Key.Scene = Editor.GetActiveFile().MakeKey(Editor.GetApplication().GetSubsystem<MAssetRegistry>());
    Key.bPressed = bPressed;
    const bool bChanging = Editor.IsPlaying() || Key.Scene.bChanging;
    if (bChanging || Data.ListKey != Key)
    {
        Data.List = GatherList(Data, Editor, bPressed);
        Data.ListKey = bChanging ? TOptional<FOutlinerKey>() : TOptional<FOutlinerKey>(Key);
    }
    Data.RevealLine = bFollow ? FindSelectionLine(Data.List, Primary, Editor.GetSelectedFolder()) : IndexNone;
}

bool FOutliner::Follow(FOutlinerData& Data, uint64 Serial, MEntity Primary)
{
    if (Serial == Data.SeenSelection)
    {
        return false;
    }
    Data.SeenSelection = Serial;
    Data.Anchor = Primary;

    // A flat list keeps the user's folds: unfolding there would show nothing and lose them
    if (IsTree(Data))
    {
        UnfoldTo(Data, Primary);
    }
    return true;
}

void FOutliner::UnfoldTo(FOutlinerData& Data, MEntity Entity)
{
    if (!Entity.IsValid())
    {
        return;
    }
    MEntity Root = Entity;
    for (MEntity Parent = Entity.GetParent(); Parent.IsValid(); Parent = Parent.GetParent())
    {
        FOutlinerSteps::SetFolded(Data, Parent, false);
        Root = Parent;
    }
    if (Data.bShowFolders && Data.FoldedFolders.Remove(FString(Root.GetFolder())) > 0)
    {
        Data.ListKey.Reset();
    }
}

int32 FOutliner::FindLine(const FOutlinerList& List, MEntity Entity)
{
    for (int32 Line = 0; Line < List.Lines.Num(); ++Line)
    {
        if (!List.Lines[Line].bFolder && List.Rows[List.Lines[Line].Index].Entity == Entity)
        {
            return Line;
        }
    }
    return IndexNone;
}

int32 FOutliner::FindSelectionLine(const FOutlinerList& List, MEntity Primary, FStringView Folder)
{
    if (Primary.IsValid() || Folder.IsEmpty())
    {
        return FindLine(List, Primary);
    }
    for (int32 Line = 0; Line < List.Lines.Num(); ++Line)
    {
        if (List.Lines[Line].bFolder && List.Folders[List.Lines[Line].Index] == Folder)
        {
            return Line;
        }
    }
    return IndexNone;
}

TArray<MEntity> FOutliner::GetRange(const FOutlinerList& List, MEntity From, MEntity To)
{
    // The entities' lines between the two, in the order they are drawn, with To last
    const int32 FromLine = FindLine(List, From);
    const int32 ToLine = FindLine(List, To);
    TArray<MEntity> Range;
    if (FromLine != IndexNone && ToLine != IndexNone)
    {
        for (int32 Line = FMath::Min(FromLine, ToLine); Line <= FMath::Max(FromLine, ToLine); ++Line)
        {
            const FOutlinerLine& Shown = List.Lines[Line];
            if (!Shown.bFolder && List.Rows[Shown.Index].Entity != To)
            {
                Range.Add(List.Rows[Shown.Index].Entity);
            }
        }
    }
    Range.Add(To);
    return Range;
}

bool FOutliner::TakeReveal(FOutlinerData& Data, int32 Line)
{
    if (Line != Data.RevealLine)
    {
        return false;
    }
    Data.RevealLine = IndexNone;
    return true;
}

bool FOutliner::IsRenaming(const FOutlinerData& Data, const FOutlinerLine& Line)
{
    return !Line.bFolder && Data.List.Rows[Line.Index].Entity == Data.Renaming;
}

FOutlinerEntityView FOutliner::DescribeEntity(const FOutlinerData& Data, MEditor& Editor, const FOutlinerLine& Line)
{
    const FOutlinerRow& Row = Data.List.Rows[Line.Index];
    const MEntity Entity = Row.Entity;
    FOutlinerEntityView View;
    View.Entity = Entity;
    View.Name = FString(Entity.GetName());
    View.Type = Row.Type;
    View.Icon = FEntityIcons::GetIcon(Entity);
    View.IconColor = FEntityIcons::GetColor(Entity);
    View.bSelected = Editor.IsSelected(Entity);
    View.bHidden = Editor.IsHiddenInEditor(Entity);
    View.bLocked = Editor.IsLockedInEditor(Entity);
    View.NameTone = View.bHidden ? EUITone::Quiet : EUITone::Normal;
    View.bUnsaved = Row.bUnsaved;
    View.bHasChildren = Line.bHasChildren;
    View.bFolded = Line.bFolded;
    View.bRenaming = IsRenaming(Data, Line);
    View.Problem = Row.Problem;
    if (Data.bShowIds)
    {
        View.IdText = Entity.GetId().IsValid() ? Entity.GetId().ToString().Left(8) : FString("\xE2\x80\x94");
    }
    return View;
}

FOutlinerFolderView FOutliner::DescribeFolder(const FOutlinerData& Data, MEditor& Editor, const FOutlinerLine& Line)
{
    const FString& Folder = Data.List.Folders[Line.Index];
    FOutlinerFolderView View;
    View.Folder = Folder;
    View.bSelected = Editor.GetSelectedFolder() == Folder;
    View.bFolded = Line.bFolded;
    return View;
}

FString FOutliner::GetEmptyMessage(MEditor& Editor, const FOutlinerList& List)
{
    if (!List.Rows.IsEmpty())
    {
        return {};
    }
    return FString(Editor.IsPlaying()
            ? FStringView("The game's world is empty.")
            : FStringView("Add an entity with +."));
}

FString FOutliner::GetNoMatchMessage(const FOutlinerData& Data)
{
    return Data.Search.IsEmpty() ? FString("No entity passes the filters.") : FString::Format("No match for \"{}\".", Data.Search);
}

FString FOutliner::GetFootText(const FOutlinerData& Data, const FOutlinerList& List)
{
    if (Data.Search.IsEmpty() && !HasFilters(Data))
    {
        return {};
    }
    return FString::Format("{} of {}", List.Shown, List.Rows.Num());
}

int32 FOutliner::CountFilters(const FOutlinerData& Data)
{
    return (Data.bOnlyUnsaved ? 1 : 0) + (Data.bOnlyProblems ? 1 : 0) + (Data.bOnlyPrefabs ? 1 : 0) + Data.HiddenTypes.Num();
}

void FOutliner::SetSearch(FOutlinerData& Data, FStringView Text)
{
    Data.Search = FString(Text);
    Data.ListKey.Reset();
}

void FOutliner::ClearFilters(FOutlinerData& Data)
{
    Data.bOnlyUnsaved = false;
    Data.bOnlyProblems = false;
    Data.bOnlyPrefabs = false;
    Data.HiddenTypes.SetNum(0);
    Data.Search.Clear();
    Data.ListKey.Reset();
}

void FOutliner::AddEntity(MEditor& Editor)
{
    Editor.AddEntity(Editor.GetViewCenter());
}

void FOutliner::Click(FOutlinerData& Data, MEditor& Editor, MEntity Entity, bool bCtrl, bool bShift)
{
    // A range starts where the last click without Shift was
    if (bShift && !bCtrl && Data.Anchor.IsValid())
    {
        const TArray<MEntity> Range = GetRange(Data.List, Data.Anchor, Entity);
        Editor.SelectMany(Range);
    }
    else
    {
        if (bCtrl)
        {
            Editor.ToggleSelected(Entity);
        }
        else
        {
            Editor.Select(Entity);
        }
        Data.Anchor = Entity;
    }

    // The Outliner made this change, so it does not scroll to it
    Data.SeenSelection = Editor.GetSelectionSerial();
}

void FOutliner::RightClick(FOutlinerData& Data, MEditor& Editor, MEntity Entity)
{
    if (!Editor.IsSelected(Entity))
    {
        Editor.Select(Entity);
        Data.Anchor = Entity;
    }
    Data.SeenSelection = Editor.GetSelectionSerial();
}

void FOutliner::ClickFolder(FOutlinerData& Data, MEditor& Editor, FStringView Folder)
{
    Editor.SelectFolder(Folder);
    Data.Anchor = MEntity();
    Data.SeenSelection = Editor.GetSelectionSerial();
}

void FOutliner::ToggleHidden(MEditor& Editor, MEntity Entity)
{
    Editor.SetHiddenInEditor(Entity, !Editor.IsHiddenInEditor(Entity));
}

void FOutliner::ToggleFolded(FOutlinerData& Data, MEntity Entity)
{
    FOutlinerSteps::SetFolded(Data, Entity, !FOutlinerSteps::IsFolded(Data, Entity));
}

void FOutliner::ToggleFolded(FOutlinerData& Data, FStringView Folder)
{
    if (Data.FoldedFolders.Remove(FString(Folder)) == 0)
    {
        Data.FoldedFolders.Add(FString(Folder));
    }
    Data.ListKey.Reset();
}

void FOutliner::StartRename(FOutlinerData& Data, MEditor& Editor)
{
    Data.Renaming = Editor.GetSelection();
    Data.bRenameFocus = Data.Renaming.IsValid();

    // The name field is in the Outliner's row, so the Outliner comes to the front
    if (Data.Renaming.IsValid())
    {
        Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::Outliner);
    }
}

bool FOutliner::CanRename(MEditor& Editor)
{
    return !Editor.IsPlaying() && Editor.GetSelection().IsValid();
}

bool FOutliner::TakeRenameFocus(FOutlinerData& Data)
{
    const bool bFocus = Data.bRenameFocus;
    Data.bRenameFocus = false;
    return bFocus;
}

void FOutliner::EndRename(FOutlinerData& Data, MEditor& Editor, FStringView Name)
{
    const MEntity Entity = Data.Renaming;
    Data.Renaming = MEntity();
    if (Entity.IsValid() && Name != Entity.GetName())
    {
        (void)Editor.RunCommand("entity.rename",
            MCommandArguments().SetArgument("entity", FWorldCommands::GetReference(Entity)).SetArgument("name", Name));
    }
}

FString FOutliner::DescribeScenes(TArrayView<const FSceneChoice> Scenes)
{
    return FString::Format("{} in Content/Scenes", FString::FormatCount(Scenes.Num(), "scene", "scenes"));
}

FStringView FOutliner::GetScenesNote(MEditor& Editor)
{
    return Editor.GetSceneDocument().IsUntitled() ? FStringView("The open scene is not saved yet.") : FStringView();
}

bool FOutliner::CanChangeScene(MEditor& Editor)
{
    return !Editor.IsPlaying();
}

void FOutliner::OpenScene(MEditor& Editor, FAssetId Scene)
{
    // The open scene may be behind a prefab's tab, and opening it again would lose its unsaved work
    if (Scene == Editor.GetSceneDocument().GetAssetId())
    {
        FViewport::ActivateDocument(Editor, 0);
        return;
    }
    (void)FSceneDialogs::Open(Editor, Scene.ToString());
}
