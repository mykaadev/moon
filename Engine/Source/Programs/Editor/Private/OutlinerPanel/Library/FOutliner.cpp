#include "OutlinerPanel/Library/FOutliner.h"

#include "Commands/Library/FWorldCommands.h"
#include "Components/Data/Components.h"
#include "MEditor.h"
#include "OutlinerPanel/Library/FOutlinerSteps.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "SceneEditing/MSceneDocument.h"

void FOutliner::RegisterCommands(FOutlinerData& Data, MEditor& Editor)
{
    Editor.GetCommands().Register({
        .Id = "outliner.rename",
        .Title = "Rename",
        .Category = "Entity",
        .Description = "Renames the selected entity in place, in the Outliner.",
        .Shortcut = "F2",
        .CanRun = [&Editor]()
    {
        return CanRename(Editor);
    },
        .Run = [&Data, &Editor](const MCommandArguments&) -> TResult<FCommandResult>
    {
        StartRename(Data, Editor);
        return FCommandResult{};
    },
    });
}

void FOutliner::UnregisterCommands(MEditor& Editor)
{
    Editor.GetCommands().Unregister("outliner.rename");
}

FOutlinerList FOutliner::GatherList(const FOutlinerData& Data, MEditor& Editor)
{
    // Every entity, by label, with whether it passes the search and the filters
    FOutlinerList List;
    TArray<FString> SortNames;
    Editor.GetShownWorld().Each<FNameComponent>(
        [&List, &SortNames](MEntity Entity, const FNameComponent& Name)
    {
        // The scene's settings show in World Settings, not here, and generated entities nowhere
        if (!Entity.Has<FSceneSettingsComponent>() && !Entity.Has<FGeneratedComponent>())
        {
            List.Rows.Add({.Entity = Entity, .Parent = Entity.GetParent(), .Kind = GetKind(Entity), .bMatches = true});
            SortNames.Add(Name.Name.ToLower());
        }
    });

    FOutlinerSteps::SortRows(List, SortNames, Data.bDescending);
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

    // Folders first, with their roots; then the roots outside any folder, each with its children below
    const TMap<FString, TArray<int32>> FolderRoots = FOutlinerSteps::GetFolderRoots(List);
    for (int32 Folder = 0; Folder < List.Folders.Num(); ++Folder)
    {
        const TArray<int32>* const Roots = FolderRoots.Find(List.Folders[Folder]);
        const bool bFolded = Data.FoldedFolders.Contains(List.Folders[Folder]);
        List.Lines.Add({
            .bFolder = true,
            .Index = Folder,
            .bHasChildren = Roots != nullptr,
            .bFolded = bFolded,
        });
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

void FOutliner::Refresh(FOutlinerData& Data, MEditor& Editor)
{
    // A new selection unfolds the way to its primary entity once; the user may fold or scroll away after
    const MEntity Primary = Editor.GetSelection();
    const bool bFollow = Follow(Data, Editor.GetSelectionSerial(), Primary);
    Data.List = GatherList(Data, Editor);
    Data.RevealLine = bFollow ? FindSelectionLine(Data.List, Primary, Editor.GetSelectedFolder()) : IndexNone;
}

bool FOutliner::Follow(FOutlinerData& Data, uint64 Serial, MEntity Primary)
{
    if (Serial == Data.SeenSelection)
    {
        return false;
    }
    Data.SeenSelection = Serial;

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
        Data.FoldedEntities.Remove(Parent.GetNumber());
        Root = Parent;
    }
    if (Data.bShowFolders)
    {
        Data.FoldedFolders.Remove(FString(Root.GetFolder()));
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

FOutlinerEntityView FOutliner::DescribeEntity(const FOutlinerData& Data, MEditor& Editor, const FOutlinerLine& Line)
{
    const FOutlinerRow& Row = Data.List.Rows[Line.Index];
    const MEntity Entity = Row.Entity;
    FOutlinerEntityView View{.Entity = Entity, .Name = FString(Entity.GetName()), .Kind = Row.Kind};
    View.Icon = Row.Kind == "Prefab"
        ? EUIIcon::Prefab
        : (Row.Kind == "Camera" ? EUIIcon::Scene : (Row.Kind == "Sprite" ? EUIIcon::Sprite : EUIIcon::Entity));
    View.bSelected = Editor.IsSelected(Entity);
    View.IconTone = View.bSelected ? EUITone::Accent : (Entity.Has<FPrefabLinkComponent>() ? EUITone::Prefab : EUITone::Faint);
    View.bHidden = Editor.IsHiddenInEditor(Entity);
    View.NameTone = View.bHidden ? EUITone::Faint : EUITone::Normal;
    View.bUnsaved = Row.bUnsaved;
    View.bHasChildren = Line.bHasChildren;
    View.bFolded = Line.bFolded;
    View.bRenaming = Data.Renaming == Entity;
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
    return {
        .Folder = Folder,
        .bSelected = Editor.GetSelectedFolder() == Folder,
        .bFolded = Line.bFolded,
    };
}

FStringView FOutliner::GetKind(MEntity Entity)
{
    if (const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>(); Link != nullptr && Link->Path.IsEmpty())
    {
        return "Prefab";
    }
    if (Entity.Has<FCameraComponent>())
    {
        return "Camera";
    }
    return Entity.Has<FSpriteComponent>() ? FStringView("Sprite") : FStringView("Entity");
}

FString FOutliner::GetEmptyMessage(MEditor& Editor, const FOutlinerList& List)
{
    if (!List.Rows.IsEmpty())
    {
        return {};
    }
    return FString(Editor.IsPlaying()
            ? FStringView("The game's world is empty.")
            : FStringView("The edit world is empty. Add an entity with +, or press Play to run the game."));
}

FOutlinerFootView FOutliner::DescribeFoot(MEditor& Editor, const FOutlinerList& List)
{
    const int32 Entities = Editor.GetSelectedEntities().Num();
    const int32 Selected = Entities > 0 ? Entities : (Editor.GetSelectedFolder().IsEmpty() ? 0 : 1);
    return {
        .Left = FString::Format("{} of {} entities \xC2\xB7 {} unsaved", List.Shown, List.Rows.Num(), List.Unsaved),
        .Right = Selected > 0 ? FString::Format("{} selected", Selected) : FString("none selected"),
    };
}

int32 FOutliner::CountFilters(const FOutlinerData& Data)
{
    return (Data.bOnlyUnsaved ? 1 : 0) + (Data.bOnlyProblems ? 1 : 0) + (Data.bOnlyPrefabs ? 1 : 0) + Data.HiddenKinds.Num();
}

void FOutliner::ClearFilters(FOutlinerData& Data)
{
    Data.bOnlyUnsaved = false;
    Data.bOnlyProblems = false;
    Data.bOnlyPrefabs = false;
    Data.HiddenKinds.SetNum(0);
    Data.Search.Clear();
}

FStringView FOutliner::GetWorldTag(MEditor& Editor)
{
    return Editor.IsPlaying() ? FStringView("Play world")
                              : (Editor.GetActiveFile().IsPrefab() ? FStringView("Prefab") : FStringView());
}

EUITone FOutliner::GetWorldTagTone(MEditor& Editor)
{
    return Editor.IsPlaying() ? EUITone::Warning : EUITone::Muted;
}

TArray<FMenuItem> FOutliner::GetChips(const FOutlinerData& Data)
{
    TArray<FMenuItem> Chips;
    if (!HasFilters(Data))
    {
        return Chips;
    }
    if (Data.bOnlyUnsaved)
    {
        Chips.Add(FMenus::Action("Unsaved \xC3\x97", EOutlinerAction::ToggleOnlyUnsaved));
    }
    if (Data.bOnlyProblems)
    {
        Chips.Add(FMenus::Action("Problems \xC3\x97", EOutlinerAction::ToggleOnlyProblems));
    }
    if (Data.bOnlyPrefabs)
    {
        Chips.Add(FMenus::Action("Prefab Instances \xC3\x97", EOutlinerAction::ToggleOnlyPrefabs));
    }
    for (const FString& Kind : Data.HiddenKinds)
    {
        Chips.Add(FMenus::Action(FString::Format("No {} \xC3\x97", Kind), EOutlinerAction::ToggleKind, false, true, Kind));
    }
    Chips.Add(FMenus::Action("Clear All", EOutlinerAction::ClearFilters));
    return Chips;
}

FStringView FOutliner::GetLabelHeader(const FOutlinerData& Data)
{
    return Data.bDescending ? FStringView("Label \xE2\x96\xBC") : FStringView("Label \xE2\x96\xB2");
}

void FOutliner::AddEntity(MEditor& Editor)
{
    Editor.AddEntity(Editor.GetViewCenter());
}

void FOutliner::Click(FOutlinerData& Data, MEditor& Editor, MEntity Entity, bool bCtrl, bool bShift)
{
    // The Outliner made this change, so it does not scroll to it
    if (bCtrl)
    {
        Editor.ToggleSelected(Entity);
    }
    else if (!bShift || !Editor.GetSelection().IsValid())
    {
        Editor.Select(Entity);
    }
    else
    {
        const TArray<MEntity> Range = GetRange(Data.List, Editor.GetSelection(), Entity);
        Editor.SelectMany(Range);
    }
    Data.SeenSelection = Editor.GetSelectionSerial();
}

void FOutliner::RightClick(FOutlinerData& Data, MEditor& Editor, MEntity Entity)
{
    if (!Editor.IsSelected(Entity))
    {
        Editor.Select(Entity);
    }
    Data.SeenSelection = Editor.GetSelectionSerial();
}

void FOutliner::ClickFolder(FOutlinerData& Data, MEditor& Editor, FStringView Folder)
{
    Editor.SelectFolder(Folder);
    Data.SeenSelection = Editor.GetSelectionSerial();
}

void FOutliner::ToggleHidden(MEditor& Editor, MEntity Entity)
{
    Editor.ToggleHiddenInEditor(Entity);
}

void FOutliner::ToggleFolded(FOutlinerData& Data, MEntity Entity)
{
    if (Data.FoldedEntities.Remove(Entity.GetNumber()) == 0)
    {
        Data.FoldedEntities.Add(Entity.GetNumber());
    }
}

void FOutliner::ToggleFolded(FOutlinerData& Data, FStringView Folder)
{
    if (Data.FoldedFolders.Remove(FString(Folder)) == 0)
    {
        Data.FoldedFolders.Add(FString(Folder));
    }
}

void FOutliner::StartRename(FOutlinerData& Data, MEditor& Editor)
{
    Data.Renaming = Editor.GetSelection();
    Data.RenameDraft = FString(Data.Renaming.IsValid() ? Data.Renaming.GetName() : FStringView());
    Data.bRenameFocus = Data.Renaming.IsValid();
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

void FOutliner::EndRename(FOutlinerData& Data, MEditor& Editor, bool bSubmitted)
{
    const MEntity Entity = Data.Renaming;
    Data.Renaming = MEntity();
    if (bSubmitted && Entity.IsValid() && !Data.RenameDraft.IsEmpty() && Data.RenameDraft != Entity.GetName())
    {
        (void)Editor.RunCommand("entity.rename",
            MCommandArguments().Set("entity", FWorldCommands::GetReference(Entity)).Set("name", Data.RenameDraft));
    }
}

TArray<FOutlinerScene> FOutliner::GetScenes(MEditor& Editor)
{
    MSceneDocument& Scene = Editor.GetActiveFile();
    TArray<FOutlinerScene> Scenes;
    for (const FString& Reference : Scene.ListScenes())
    {
        Scenes.Add({.Reference = Reference, .bOpen = Reference == Scene.GetReference()});
    }
    return Scenes;
}

FString FOutliner::DescribeScenes(TArrayView<const FOutlinerScene> Scenes)
{
    return FString::Format("{} in Content/Scenes", FString::FormatCount(Scenes.Num(), "scene", "scenes"));
}

FStringView FOutliner::GetScenesNote(MEditor& Editor)
{
    return Editor.GetActiveFile().IsUntitled() ? FStringView("The open scene is not saved yet.") : FStringView();
}

bool FOutliner::CanChangeScene(MEditor& Editor)
{
    return !Editor.IsPlaying();
}

void FOutliner::OpenScene(MEditor& Editor, FStringView Reference)
{
    if (Reference != Editor.GetActiveFile().GetReference())
    {
        FSceneDialogs::Open(Editor, Reference);
    }
}

void FOutliner::NewScene(MEditor& Editor)
{
    FSceneDialogs::New(Editor);
}

void FOutliner::SaveSceneAs(MEditor& Editor)
{
    FSceneDialogs::ShowSaveAs(Editor);
}
