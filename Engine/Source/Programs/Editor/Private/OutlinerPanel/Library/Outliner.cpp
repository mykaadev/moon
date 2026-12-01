#include "OutlinerPanel/Library/Outliner.h"

#include "Editor.h"
#include "SceneDocument.h"
#include "World/Components.h"
#include "World/Prefab.h"
#include "WorldCommands.h"

FOutlinerList FOutliner::GatherList(const FOutlinerData& Data, MEditor& Editor)
{
    // Every entity, by label, with whether it passes the search and the filters
    FOutlinerList List;
    Editor.GetShownWorld().Each<FNameComponent>(
        [&List](FEntity Entity, FNameComponent&)
        {
            // The scene's settings show in World Settings, not here
            if (!Entity.Has<FSceneSettingsComponent>())
            {
                List.Rows.Add({.Entity = Entity, .Parent = Entity.GetParent(), .Kind = GetKind(Entity)});
            }
        });
    List.Rows.Sort(
        [&Data](const FOutlinerRow& Left, const FOutlinerRow& Right)
        {
            const FString LeftName = FString(Left.Entity.GetName()).ToLower();
            const FString RightName = FString(Right.Entity.GetName()).ToLower();
            if (LeftName != RightName)
            {
                return Data.bDescending ? LeftName > RightName : LeftName < RightName;
            }
            return Left.Entity.GetNumber() < Right.Entity.GetNumber();
        });
    const TArray<FSceneProblem>& Problems = Editor.GetProblems();
    for (FOutlinerRow& Row : List.Rows)
    {
        const bool bUnsaved = !Editor.IsPlaying() && Editor.GetScene().IsUnsaved(Row.Entity);
        bool bProblem = false;
        for (const FSceneProblem& Problem : Problems)
        {
            bProblem = bProblem || Problem.Entity == Row.Entity;
        }
        const FString Text = FString::Format("{} {} {}", Row.Entity.GetName(), Row.Kind, Row.Entity.GetId().IsValid() ? Row.Entity.GetId().ToString() : FString());
        Row.bMatches = (Data.Search.IsEmpty() || Text.Contains(Data.Search, ECaseSensitivity::Insensitive)) && (!Data.bOnlyUnsaved || bUnsaved) && (!Data.bOnlyProblems || bProblem)
                       && (!Data.bOnlyPrefabs || Row.Entity.Has<FPrefabLinkComponent>()) && !Data.HiddenKinds.Contains(FString(Row.Kind));
        List.Shown += Row.bMatches ? 1 : 0;
        List.Unsaved += bUnsaved ? 1 : 0;
    }

    // The folders of the roots, when they group the list
    if (Data.bShowFolders && !IsFiltered(Data))
    {
        for (const FOutlinerRow& Row : List.Rows)
        {
            const FString Folder(Row.Entity.GetFolder());
            if (!Row.Parent.IsValid() && !Folder.IsEmpty())
            {
                List.Folders.AddUnique(Folder);
            }
        }
        List.Folders.Sort();
    }
    return List;
}

bool FOutliner::IsFiltered(const FOutlinerData& Data)
{
    return !Data.Search.IsEmpty() || CountFilters(Data) > 0;
}

bool FOutliner::IsNeeded(const FOutlinerRow& Row, const TArray<FOutlinerRow>& Rows)
{
    if (Row.bMatches)
    {
        return true;
    }
    for (const FOutlinerRow& Child : Rows)
    {
        if (Child.Parent == Row.Entity && IsNeeded(Child, Rows))
        {
            return true;
        }
    }
    return false;
}

bool FOutliner::HasChildren(FEntity Entity, const TArray<FOutlinerRow>& Rows)
{
    for (const FOutlinerRow& Row : Rows)
    {
        if (Row.Parent == Entity)
        {
            return true;
        }
    }
    return false;
}

int32 FOutliner::CountRootsIn(FStringView Folder, const TArray<FOutlinerRow>& Rows)
{
    int32 Count = 0;
    for (const FOutlinerRow& Row : Rows)
    {
        Count += !Row.Parent.IsValid() && Row.Entity.GetFolder() == Folder ? 1 : 0;
    }
    return Count;
}

int32 FOutliner::CountKind(FStringView Kind, const TArray<FOutlinerRow>& Rows)
{
    int32 Count = 0;
    for (const FOutlinerRow& Row : Rows)
    {
        Count += Row.Kind == Kind ? 1 : 0;
    }
    return Count;
}

FStringView FOutliner::GetKind(FEntity Entity)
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

bool FOutliner::IsOnly(const FOutlinerData& Data, EOutlinerOnly Only)
{
    switch (Only)
    {
    case EOutlinerOnly::Unsaved:
        return Data.bOnlyUnsaved;
    case EOutlinerOnly::Problems:
        return Data.bOnlyProblems;
    case EOutlinerOnly::Prefabs:
        return Data.bOnlyPrefabs;
    }
    return false;
}

void FOutliner::ToggleOnly(FOutlinerData& Data, EOutlinerOnly Only)
{
    switch (Only)
    {
    case EOutlinerOnly::Unsaved:
        Data.bOnlyUnsaved = !Data.bOnlyUnsaved;
        break;
    case EOutlinerOnly::Problems:
        Data.bOnlyProblems = !Data.bOnlyProblems;
        break;
    case EOutlinerOnly::Prefabs:
        Data.bOnlyPrefabs = !Data.bOnlyPrefabs;
        break;
    }
}

void FOutliner::ToggleKind(FOutlinerData& Data, FStringView Kind)
{
    if (Data.HiddenKinds.Remove(FString(Kind)) == 0)
    {
        Data.HiddenKinds.Add(FString(Kind));
    }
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

void FOutliner::ToggleFolded(FOutlinerData& Data, FEntity Entity)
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

void FOutliner::UnfoldAll(FOutlinerData& Data)
{
    Data.FoldedEntities.SetNum(0);
    Data.FoldedFolders.SetNum(0);
}

void FOutliner::BeginRows(FOutlinerData& Data)
{
    Data.LastDrawnRows = MoveTemp(Data.DrawnRows);
    Data.DrawnRows.SetNum(0);
}

void FOutliner::Click(const FOutlinerData& Data, MEditor& Editor, FEntity Entity, bool bCtrl, bool bShift)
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

    // The rows between the primary one and the clicked one, in the order the last frame drew them
    const int32 From = Data.LastDrawnRows.Find(Editor.GetSelection());
    const int32 To = Data.LastDrawnRows.Find(Entity);
    TArray<FEntity> Range;
    if (From != IndexNone && To != IndexNone)
    {
        for (int32 Shown = FMath::Min(From, To); Shown <= FMath::Max(From, To); ++Shown)
        {
            if (Data.LastDrawnRows[Shown] != Entity)
            {
                Range.Add(Data.LastDrawnRows[Shown]);
            }
        }
    }
    Range.Add(Entity);
    Editor.SelectMany(Range);
}

void FOutliner::RightClick(MEditor& Editor, FEntity Entity)
{
    if (!Editor.IsSelected(Entity))
    {
        Editor.Select(Entity);
    }
}

TArray<FEntity> FOutliner::GetMenuTargets(MEditor& Editor, FEntity Entity)
{
    const TArray<FEntity> Selected = Editor.GetSelectedEntities();
    return Selected.Num() > 1 && Editor.IsSelected(Entity) ? Selected : TArray<FEntity>{Entity};
}

FString FOutliner::JoinReferences(TArrayView<const FEntity> Entities)
{
    TArray<FString> References;
    for (const FEntity Entity : Entities)
    {
        References.Add(FWorldCommands::GetReference(Entity));
    }
    return FString::Join(References, ",");
}

void FOutliner::StartRename(FOutlinerData& Data, MEditor& Editor)
{
    Data.Renaming = Editor.GetSelection();
    Data.RenameDraft = FString(Data.Renaming.IsValid() ? Data.Renaming.GetName() : FStringView());
    Data.bRenameFocus = Data.Renaming.IsValid();
}

bool FOutliner::TakeRenameFocus(FOutlinerData& Data)
{
    const bool bFocus = Data.bRenameFocus;
    Data.bRenameFocus = false;
    return bFocus;
}

void FOutliner::EndRename(FOutlinerData& Data, MEditor& Editor, bool bSubmitted)
{
    const FEntity Entity = Data.Renaming;
    Data.Renaming = FEntity();
    if (bSubmitted && Entity.IsValid() && !Data.RenameDraft.IsEmpty() && Data.RenameDraft != Entity.GetName())
    {
        (void)Editor.RunCommand("entity.rename", FCommandArguments().Set("entity", FWorldCommands::GetReference(Entity)).Set("name", Data.RenameDraft));
    }
}

bool FOutliner::MoveToNewFolder(FOutlinerData& Data, MEditor& Editor, TArrayView<const FEntity> Entities)
{
    if (Data.NewFolder.IsEmpty())
    {
        return false;
    }
    (void)Editor.RunCommand("entity.move", FCommandArguments().Set("entities", JoinReferences(Entities)).Set("folder", Data.NewFolder));
    Data.NewFolder.Clear();
    return true;
}
