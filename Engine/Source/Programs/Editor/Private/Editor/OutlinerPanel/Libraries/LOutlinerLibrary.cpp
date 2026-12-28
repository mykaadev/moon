#include "Editor/OutlinerPanel/Libraries/LOutlinerLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Editor/Common/Libraries/LEntityIconsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/OutlinerPanel/Libraries/LOutlinerStepsLibrary.h"
#include "Editor/SceneDialogs/Tools/MSceneDialogsTool.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "UI/Objects/MUIContext.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CNameComponent.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Objects/MWorld.h"

void LOutlinerLibrary::RegisterCommands(MEditorTool& Tool, FOutlinerData& Data, MEditor& Editor)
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
    Rename.Run = [&Data, &Editor](const FCommandArguments&) -> TResult<FCommandResult>
    {
        StartRename(Data, Editor);
        return FCommandResult();
    };
    Tool.RegisterCommand(MoveTemp(Rename));
}

FOutlinerList LOutlinerLibrary::GatherList(const FOutlinerData& Data, MEditor& Editor, bool bKeepOrder)
{
    // Every entity, by label, with whether it passes the search and the filters
    FOutlinerList List;
    Editor.GetShownWorld().Each<CNameComponent>(
        [&List, &Editor](FEntity Entity, const CNameComponent& Name)
    {
        // The scene's settings show in Details with nothing selected; generated ones nowhere
        if (!Entity.HasComponent<CSceneSettingsComponent>() && !Entity.HasComponent<CGeneratedComponent>())
        {
            FOutlinerRow Row;
            Row.Entity = Entity;
            Row.Parent = Entity.GetParent();
            Row.Type = LEntityIconsLibrary::GetName(Editor, Entity);
            Row.SortName = Name.Name.ToLower();
            List.Rows.Add(MoveTemp(Row));
        }
    });
    if (bKeepOrder)
    {
        LOutlinerStepsLibrary::KeepSortNames(List, Data.List);
    }
    LOutlinerStepsLibrary::SortRows(List, Data.List);
    LOutlinerStepsLibrary::MarkRows(Data, Editor, List);
    LOutlinerStepsLibrary::LinkRows(List);

    // The folders of the roots, when they group the list, then the lines to draw
    if (Data.bShowFolders && IsTree(Data))
    {
        List.Folders = LOutlinerStepsLibrary::GetRootFolders(List);
    }
    BuildLines(Data, List);
    return List;
}

void LOutlinerLibrary::BuildLines(const FOutlinerData& Data, FOutlinerList& List)
{
    List.Lines.SetNum(0);
    if (!IsTree(Data))
    {
        // A search or a filter shows the matching entities in one flat list
        for (int32 Index = 0; Index < List.Rows.Num(); ++Index)
        {
            LOutlinerStepsLibrary::AddLine(Data, List, Index, 0, false);
        }
        return;
    }

    // Folders first, with their roots; then the roots outside any folder
    const TMap<FString, TArray<int32>> FolderRoots = LOutlinerStepsLibrary::GetFolderRoots(List);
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
            LOutlinerStepsLibrary::AddLine(Data, List, Root, 1, true);
        }
    }
    for (int32 Index = 0; Index < List.Rows.Num(); ++Index)
    {
        const FOutlinerRow& Row = List.Rows[Index];
        if (!Row.Parent.IsValid() && (!Data.bShowFolders || Row.Entity.GetFolder().IsEmpty()))
        {
            LOutlinerStepsLibrary::AddLine(Data, List, Index, 0, true);
        }
    }
}

void LOutlinerLibrary::Refresh(FOutlinerData& Data, MEditor& Editor, bool bPressed)
{
    // A new selection unfolds the way to its primary entity once
    const FEntity Primary = Editor.GetSelection();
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

bool LOutlinerLibrary::Follow(FOutlinerData& Data, uint64 Serial, FEntity Primary)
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

void LOutlinerLibrary::UnfoldTo(FOutlinerData& Data, FEntity Entity)
{
    if (!Entity.IsValid())
    {
        return;
    }
    FEntity Root = Entity;
    for (FEntity Parent = Entity.GetParent(); Parent.IsValid(); Parent = Parent.GetParent())
    {
        LOutlinerStepsLibrary::SetFolded(Data, Parent, false);
        Root = Parent;
    }
    if (Data.bShowFolders && Data.FoldedFolders.Remove(FString(Root.GetFolder())) > 0)
    {
        Data.ListKey.Reset();
    }
}

int32 LOutlinerLibrary::FindLine(const FOutlinerList& List, FEntity Entity)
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

int32 LOutlinerLibrary::FindSelectionLine(const FOutlinerList& List, FEntity Primary, FStringView Folder)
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

TArray<FEntity> LOutlinerLibrary::GetRange(const FOutlinerList& List, FEntity From, FEntity To)
{
    // The entities' lines between the two, in the order they are drawn, with To last
    const int32 FromLine = FindLine(List, From);
    const int32 ToLine = FindLine(List, To);
    TArray<FEntity> Range;
    if (FromLine != IndexNone && ToLine != IndexNone)
    {
        for (int32 Line = LMathLibrary::Min(FromLine, ToLine); Line <= LMathLibrary::Max(FromLine, ToLine); ++Line)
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

bool LOutlinerLibrary::TakeReveal(FOutlinerData& Data, int32 Line)
{
    if (Line != Data.RevealLine)
    {
        return false;
    }
    Data.RevealLine = IndexNone;
    return true;
}

bool LOutlinerLibrary::IsRenaming(const FOutlinerData& Data, const FOutlinerLine& Line)
{
    return !Line.bFolder && Data.List.Rows[Line.Index].Entity == Data.Renaming;
}

FOutlinerEntityView LOutlinerLibrary::DescribeEntity(const FOutlinerData& Data, MEditor& Editor, const FOutlinerLine& Line)
{
    const FOutlinerRow& Row = Data.List.Rows[Line.Index];
    const FEntity Entity = Row.Entity;
    FOutlinerEntityView View;
    View.Entity = Entity;
    View.Name = FString(Entity.GetName());
    View.Type = Row.Type;
    View.Icon = LEntityIconsLibrary::GetIcon(Editor, Entity);
    View.IconColor = LEntityIconsLibrary::GetColor(Editor, Entity);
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

FOutlinerFolderView LOutlinerLibrary::DescribeFolder(const FOutlinerData& Data, MEditor& Editor, const FOutlinerLine& Line)
{
    const FString& Folder = Data.List.Folders[Line.Index];
    FOutlinerFolderView View;
    View.Folder = Folder;
    View.bSelected = Editor.GetSelectedFolder() == Folder;
    View.bFolded = Line.bFolded;
    return View;
}

FString LOutlinerLibrary::GetEmptyMessage(MEditor& Editor, const FOutlinerList& List)
{
    if (!List.Rows.IsEmpty())
    {
        return {};
    }
    return FString(Editor.IsPlaying()
            ? FStringView("The game's world is empty.")
            : FStringView("Add an entity with +."));
}

FString LOutlinerLibrary::GetNoMatchMessage(const FOutlinerData& Data)
{
    return Data.Search.IsEmpty() ? FString("No entity passes the filters.") : FString::Format("No match for \"{}\".", Data.Search);
}

FString LOutlinerLibrary::GetFootText(const FOutlinerData& Data, const FOutlinerList& List)
{
    if (Data.Search.IsEmpty() && !HasFilters(Data))
    {
        return {};
    }
    return FString::Format("{} of {}", List.Shown, List.Rows.Num());
}

int32 LOutlinerLibrary::CountFilters(const FOutlinerData& Data)
{
    return (Data.bOnlyUnsaved ? 1 : 0) + (Data.bOnlyProblems ? 1 : 0) + (Data.bOnlyPrefabs ? 1 : 0) + Data.HiddenTypes.Num();
}

void LOutlinerLibrary::SetSearch(FOutlinerData& Data, FStringView Text)
{
    Data.Search = FString(Text);
    Data.ListKey.Reset();
}

void LOutlinerLibrary::ClearFilters(FOutlinerData& Data)
{
    Data.bOnlyUnsaved = false;
    Data.bOnlyProblems = false;
    Data.bOnlyPrefabs = false;
    Data.HiddenTypes.SetNum(0);
    Data.Search.Clear();
    Data.ListKey.Reset();
}

void LOutlinerLibrary::AddEntity(MEditor& Editor)
{
    Editor.AddEntity(Editor.GetViewCenter());
}

void LOutlinerLibrary::Click(FOutlinerData& Data, MEditor& Editor, FEntity Entity, bool bCtrl, bool bShift)
{
    // A range starts where the last click without Shift was
    if (bShift && !bCtrl && Data.Anchor.IsValid())
    {
        const TArray<FEntity> Range = GetRange(Data.List, Data.Anchor, Entity);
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

void LOutlinerLibrary::RightClick(FOutlinerData& Data, MEditor& Editor, FEntity Entity)
{
    if (!Editor.IsSelected(Entity))
    {
        Editor.Select(Entity);
        Data.Anchor = Entity;
    }
    Data.SeenSelection = Editor.GetSelectionSerial();
}

void LOutlinerLibrary::ClickFolder(FOutlinerData& Data, MEditor& Editor, FStringView Folder)
{
    Editor.SelectFolder(Folder);
    Data.Anchor = FEntity();
    Data.SeenSelection = Editor.GetSelectionSerial();
}

void LOutlinerLibrary::ToggleHidden(MEditor& Editor, FEntity Entity)
{
    Editor.SetHiddenInEditor(Entity, !Editor.IsHiddenInEditor(Entity));
}

void LOutlinerLibrary::ToggleFolded(FOutlinerData& Data, FEntity Entity)
{
    LOutlinerStepsLibrary::SetFolded(Data, Entity, !LOutlinerStepsLibrary::IsFolded(Data, Entity));
}

void LOutlinerLibrary::ToggleFolded(FOutlinerData& Data, FStringView Folder)
{
    if (Data.FoldedFolders.Remove(FString(Folder)) == 0)
    {
        Data.FoldedFolders.Add(FString(Folder));
    }
    Data.ListKey.Reset();
}

void LOutlinerLibrary::StartRename(FOutlinerData& Data, MEditor& Editor)
{
    Data.Renaming = Editor.GetSelection();
    Data.bRenameFocus = Data.Renaming.IsValid();

    // The name field is in the Outliner's row, so the Outliner comes to the front
    if (Data.Renaming.IsValid())
    {
        Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::Outliner);
    }
}

bool LOutlinerLibrary::CanRename(MEditor& Editor)
{
    return !Editor.IsPlaying() && Editor.GetSelection().IsValid();
}

bool LOutlinerLibrary::TakeRenameFocus(FOutlinerData& Data)
{
    const bool bFocus = Data.bRenameFocus;
    Data.bRenameFocus = false;
    return bFocus;
}

void LOutlinerLibrary::EndRename(FOutlinerData& Data, MEditor& Editor, FStringView Name)
{
    const FEntity Entity = Data.Renaming;
    Data.Renaming = FEntity();
    if (Entity.IsValid() && Name != Entity.GetName())
    {
        (void)Editor.RunCommand("entity.rename",
            FCommandArguments().SetArgument("entity", LWorldCommandsLibrary::GetReference(Entity)).SetArgument("name", Name));
    }
}

FString LOutlinerLibrary::DescribeScenes(TArrayView<const FSceneChoice> Scenes)
{
    return FString::Format("{} in Content/Scenes", FString::FormatCount(Scenes.Num(), "scene", "scenes"));
}

FStringView LOutlinerLibrary::GetScenesNote(MEditor& Editor)
{
    return Editor.GetSceneDocument().IsUntitled() ? FStringView("The open scene is not saved yet.") : FStringView();
}

bool LOutlinerLibrary::CanChangeScene(MEditor& Editor)
{
    return !Editor.IsPlaying();
}

void LOutlinerLibrary::OpenScene(MEditor& Editor, FAssetId Scene)
{
    // The open scene may be behind a prefab's tab, and opening it again would lose its unsaved work
    if (Scene == Editor.GetSceneDocument().GetAssetId())
    {
        LViewportLibrary::ActivateDocument(Editor, 0);
        return;
    }
    (void)Editor.GetTool<MSceneDialogsTool>().Open(Scene.ToString());
}
