#include "OutlinerPanel/Library/FOutliner.h"

#include "Commands/Library/FWorldCommands.h"
#include "Components/Data/Components.h"
#include "MEditor.h"
#include "OutlinerPanel/Library/FOutlinerSteps.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "SceneEditing/MSceneDocument.h"
#include "UI/Widgets/SUI.h"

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

    // The folders of the roots, when they group the list
    if (Data.bShowFolders && !HasFilters(Data) && Data.Search.IsEmpty())
    {
        List.Folders = FOutlinerSteps::GetRootFolders(List);
    }
    return List;
}

TArray<FOutlinerLine> FOutliner::BuildLines(FOutlinerData& Data, MEditor& Editor, const FOutlinerList& List)
{
    TArray<FOutlinerLine> Lines;
    Data.RowOrder.SetNum(0);
    if (HasFilters(Data) || !Data.Search.IsEmpty())
    {
        // A search or a filter shows the matching entities in one flat list
        for (const FOutlinerRow& Row : List.Rows)
        {
            FOutlinerSteps::AddLine(Lines, Data, Editor, Row, List, 0, false);
        }
        return Lines;
    }

    // Folders first, with their roots; then the roots outside any folder, each with its children below
    const TMap<FString, TArray<int32>> FolderRoots = FOutlinerSteps::GetFolderRoots(List);
    for (const FString& Folder : List.Folders)
    {
        const TArray<int32>* const Roots = FolderRoots.Find(Folder);
        FOutlinerLine Line{.bFolder = true, .Depth = 0};
        Line.Folder = {.Folder = Folder, .Count = Roots != nullptr ? Roots->Num() : 0, .bSelected = Editor.GetSelectedFolder() == Folder, .bFolded = Data.FoldedFolders.Contains(Folder)};
        const bool bFolded = Line.Folder.bFolded;
        Lines.Add(MoveTemp(Line));
        if (bFolded || Roots == nullptr)
        {
            continue;
        }
        for (const int32 Root : *Roots)
        {
            FOutlinerSteps::AddLine(Lines, Data, Editor, List.Rows[Root], List, 1, true);
        }
    }
    for (const FOutlinerRow& Row : List.Rows)
    {
        if (!Row.Parent.IsValid() && (!Data.bShowFolders || Row.Entity.GetFolder().IsEmpty()))
        {
            FOutlinerSteps::AddLine(Lines, Data, Editor, Row, List, 0, true);
        }
    }
    return Lines;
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
    return FString(Editor.IsPlaying() ? FStringView("The game's world is empty.") : FStringView("The edit world is empty. Add an entity with +, or press Play to run the game."));
}

FOutliner::FFoot FOutliner::DescribeFoot(MEditor& Editor, const FOutlinerList& List)
{
    const int32 Selected = Editor.GetSelectedEntities().Num();
    return {
        .Left = FString::Format("{} of {} entities \xC2\xB7 {} unsaved", List.Shown, List.Rows.Num(), List.Unsaved),
        .Right = Selected > 0 ? FString::Format("{} selected", Selected) : (!Editor.GetSelectedFolder().IsEmpty() ? FString("1 selected") : FString("none selected")),
    };
}

FString FOutliner::GetFilterLabel(const FOutlinerData& Data)
{
    const int32 On = (Data.bOnlyUnsaved ? 1 : 0) + (Data.bOnlyProblems ? 1 : 0) + (Data.bOnlyPrefabs ? 1 : 0) + Data.HiddenKinds.Num();
    return On > 0 ? FString::Format("{}  Filter {}", SUI::IconText(EUIIcon::Filter), On) : FString::Format("{}  Filter", SUI::IconText(EUIIcon::Filter));
}

bool FOutliner::HasFilters(const FOutlinerData& Data)
{
    return Data.bOnlyUnsaved || Data.bOnlyProblems || Data.bOnlyPrefabs || !Data.HiddenKinds.IsEmpty();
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
    return Editor.IsPlaying() ? FStringView("Play world") : (Editor.GetActiveFile().IsPrefab() ? FStringView("Prefab") : FStringView("Edit world"));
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

void FOutliner::Click(const FOutlinerData& Data, MEditor& Editor, MEntity Entity, bool bCtrl, bool bShift)
{
    if (bCtrl)
    {
        Editor.ToggleSelected(Entity);
        return;
    }
    if (!bShift || !Editor.GetSelection().IsValid())
    {
        Editor.Select(Entity);
        return;
    }

    // The rows between the primary one and the clicked one, in the order they are drawn
    const int32 From = Data.RowOrder.Find(Editor.GetSelection());
    const int32 To = Data.RowOrder.Find(Entity);
    TArray<MEntity> Range;
    if (From != IndexNone && To != IndexNone)
    {
        for (int32 Shown = FMath::Min(From, To); Shown <= FMath::Max(From, To); ++Shown)
        {
            if (Data.RowOrder[Shown] != Entity)
            {
                Range.Add(Data.RowOrder[Shown]);
            }
        }
    }
    Range.Add(Entity);
    Editor.SelectMany(Range);
}

void FOutliner::RightClick(MEditor& Editor, MEntity Entity)
{
    if (!Editor.IsSelected(Entity))
    {
        Editor.Select(Entity);
    }
}

void FOutliner::ClickFolder(MEditor& Editor, FStringView Folder)
{
    Editor.SelectFolder(Folder);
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
        (void)Editor.RunCommand("entity.rename", MCommandArguments().Set("entity", FWorldCommands::GetReference(Entity)).Set("name", Data.RenameDraft));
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
    return FString::Format("{} {} in Content/Scenes", Scenes.Num(), Scenes.Num() == 1 ? "scene" : "scenes");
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
