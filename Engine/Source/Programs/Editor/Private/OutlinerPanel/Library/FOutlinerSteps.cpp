#include "OutlinerPanel/Library/FOutlinerSteps.h"

#include "Application/MApplication.h"
#include "Commands/Library/FWorldCommands.h"
#include "Components/Data/Components.h"
#include "MEditor.h"
#include "Prefabs/MPrefabLibrary.h"
#include "SceneEditing/MSceneDocument.h"

void FOutlinerSteps::SortRows(FOutlinerList& List, const TArray<FString>& SortNames, bool bDescending)
{
    // Sorted through their places, so each name is lowered once
    TArray<int32> Order;
    for (int32 Index = 0; Index < List.Rows.Num(); ++Index)
    {
        Order.Add(Index);
    }
    Order.Sort(
        [&List, &SortNames, bDescending](int32 Left, int32 Right)
    {
        if (SortNames[Left] != SortNames[Right])
        {
            return bDescending ? SortNames[Left] > SortNames[Right] : SortNames[Left] < SortNames[Right];
        }
        return List.Rows[Left].Entity.GetNumber() < List.Rows[Right].Entity.GetNumber();
    });
    TArray<FOutlinerRow> Sorted;
    for (const int32 Index : Order)
    {
        Sorted.Add(MoveTemp(List.Rows[Index]));
    }
    List.Rows = MoveTemp(Sorted);
}

TMap<uint32, FString> FOutlinerSteps::GetProblems(MEditor& Editor)
{
    TMap<uint32, FString> Problems;
    for (const FSceneProblem& Problem : Editor.GetProblems())
    {
        if (Problem.Entity.IsValid() && Problems.Find(Problem.Entity.GetNumber()) == nullptr)
        {
            Problems.Add(Problem.Entity.GetNumber(), FString::Format("{} {}", Problem.Path, Problem.Message));
        }
    }
    return Problems;
}

void FOutlinerSteps::MarkRows(const FOutlinerData& Data, MEditor& Editor, FOutlinerList& List)
{
    const TMap<uint32, FString> Problems = GetProblems(Editor);
    for (FOutlinerRow& Row : List.Rows)
    {
        Row.bUnsaved = !Editor.IsPlaying() && Editor.GetActiveFile().IsUnsaved(Row.Entity);
        if (const FString* const Problem = Problems.Find(Row.Entity.GetNumber()))
        {
            Row.Problem = *Problem;
        }
        Row.bMatches = Matches(Data, Row);
        List.Shown += Row.bMatches ? 1 : 0;
        List.Unsaved += Row.bUnsaved ? 1 : 0;
    }
}

bool FOutlinerSteps::Matches(const FOutlinerData& Data, const FOutlinerRow& Row)
{
    const FString Text = FString::Format("{} {} {}", Row.Entity.GetName(), Row.Kind, Row.Entity.GetId().IsValid() ? Row.Entity.GetId().ToString() : FString());
    return (Data.Search.IsEmpty() || Text.Contains(Data.Search, ECaseSensitivity::Insensitive)) && (!Data.bOnlyUnsaved || Row.bUnsaved) && (!Data.bOnlyProblems || !Row.Problem.IsEmpty())
        && (!Data.bOnlyPrefabs || Row.Entity.Has<FPrefabLinkComponent>()) && !Data.HiddenKinds.Contains(FString(Row.Kind));
}

void FOutlinerSteps::LinkRows(FOutlinerList& List)
{
    TMap<uint32, int32> Places;
    for (int32 Index = 0; Index < List.Rows.Num(); ++Index)
    {
        Places.Add(List.Rows[Index].Entity.GetNumber(), Index);
    }

    // The children of each row, and the rows needed to reach a match, marked up from each match
    for (int32 Index = 0; Index < List.Rows.Num(); ++Index)
    {
        const FOutlinerRow& Row = List.Rows[Index];
        if (Row.Parent.IsValid())
        {
            List.Children.FindOrAdd(Row.Parent.GetNumber()).Add(Index);
        }
        for (int32 Up = Index; Up != IndexNone && Row.bMatches && !List.Rows[Up].bNeeded;)
        {
            List.Rows[Up].bNeeded = true;
            const MEntity Parent = List.Rows[Up].Parent;
            const int32* const Place = Parent.IsValid() ? Places.Find(Parent.GetNumber()) : nullptr;
            Up = Place != nullptr ? *Place : IndexNone;
        }
    }
}

TArray<FString> FOutlinerSteps::GetRootFolders(const FOutlinerList& List)
{
    TArray<FString> Folders;
    for (const FOutlinerRow& Row : List.Rows)
    {
        const FString Folder(Row.Entity.GetFolder());
        if (!Row.Parent.IsValid() && !Folder.IsEmpty())
        {
            Folders.AddUnique(Folder);
        }
    }
    Folders.Sort();
    return Folders;
}

TMap<FString, TArray<int32>> FOutlinerSteps::GetFolderRoots(const FOutlinerList& List)
{
    TMap<FString, TArray<int32>> FolderRoots;
    for (int32 Index = 0; Index < List.Rows.Num(); ++Index)
    {
        if (!List.Rows[Index].Parent.IsValid() && !List.Rows[Index].Entity.GetFolder().IsEmpty())
        {
            FolderRoots.FindOrAdd(FString(List.Rows[Index].Entity.GetFolder())).Add(Index);
        }
    }
    return FolderRoots;
}

int32 FOutlinerSteps::CountKind(const FOutlinerList& List, FStringView Kind)
{
    int32 Count = 0;
    for (const FOutlinerRow& Row : List.Rows)
    {
        Count += Row.Kind == Kind ? 1 : 0;
    }
    return Count;
}

void FOutlinerSteps::AddLine(TArray<FOutlinerLine>& Lines, FOutlinerData& Data, MEditor& Editor, const FOutlinerRow& Row, const FOutlinerList& List, int32 Depth, bool bTree)
{
    if (bTree ? !Row.bNeeded : !Row.bMatches)
    {
        return;
    }
    const TArray<int32>* const Children = bTree ? List.Children.Find(Row.Entity.GetNumber()) : nullptr;
    FOutlinerLine Line{.bFolder = false, .Depth = Depth};
    Line.Entity = DescribeEntity(Data, Editor, Row, Children != nullptr);
    Data.RowOrder.Add(Row.Entity);
    const bool bFolded = Line.Entity.bFolded;
    Lines.Add(MoveTemp(Line));
    if (!bTree || bFolded || Children == nullptr)
    {
        return;
    }
    for (const int32 Child : *Children)
    {
        AddLine(Lines, Data, Editor, List.Rows[Child], List, Depth + 1, true);
    }
}

FOutlinerEntityView FOutlinerSteps::DescribeEntity(const FOutlinerData& Data, MEditor& Editor, const FOutlinerRow& Row, bool bHasChildren)
{
    const MEntity Entity = Row.Entity;
    FOutlinerEntityView View{.Entity = Entity, .Name = FString(Entity.GetName()), .Kind = Row.Kind};
    View.Icon = Row.Kind == "Prefab" ? EUIIcon::Prefab : (Row.Kind == "Camera" ? EUIIcon::Scene : (Row.Kind == "Sprite" ? EUIIcon::Sprite : EUIIcon::Entity));
    View.bSelected = Editor.IsSelected(Entity);
    View.IconTone = View.bSelected ? EUITone::Accent : (Entity.Has<FPrefabLinkComponent>() ? EUITone::Prefab : EUITone::Faint);
    View.bHidden = Editor.IsHiddenInEditor(Entity);
    View.NameTone = View.bHidden ? EUITone::Faint : EUITone::Normal;
    View.bUnsaved = Row.bUnsaved;
    View.bHasChildren = bHasChildren;
    View.bFolded = Data.FoldedEntities.Contains(Entity.GetNumber());
    View.bRenaming = Data.Renaming == Entity;
    View.Problem = Row.Problem;
    View.IdText = Data.bShowIds ? (Entity.GetId().IsValid() ? Entity.GetId().ToString().Left(8) : FString("\xE2\x80\x94")) : FString();
    return View;
}

FString FOutlinerSteps::JoinReferences(TArrayView<const MEntity> Entities)
{
    TArray<FString> References;
    for (const MEntity Entity : Entities)
    {
        References.Add(FWorldCommands::GetReference(Entity));
    }
    return FString::Join(References, ",");
}

TArray<FString> FOutlinerSteps::GetWorldFolders(MEditor& Editor)
{
    TArray<FString> Folders;
    Editor.GetShownWorld().Each<FNameComponent>(
        [&Folders](MEntity Entity, const FNameComponent&)
    {
        if (!Entity.GetFolder().IsEmpty())
        {
            Folders.AddUnique(FString(Entity.GetFolder()));
        }
    });
    Folders.Sort();
    return Folders;
}

void FOutlinerSteps::AddCreateChildItems(TArray<FMenuItem>& Items, MEditor& Editor, FStringView Reference)
{
    Items.Add(FMenus::SubmenuBegin("Create Child", !Editor.IsPlaying()));
    const FString Empty[] = {FString::Format("entity.create --parent={}", Reference)};
    Items.Add(FMenus::Lines(Editor, "entity.create", "Empty Entity", Empty));
    const FString Sprite[] = {FString::Format("entity.create --parent={} --name=Sprite", Reference), FString("component.add --component=Sprite")};
    Items.Add(FMenus::Lines(Editor, "entity.create", "Sprite", Sprite));
    Items.Add(FMenus::SubmenuBegin("From Prefab"));
    FMenus::AddPrefabs(Items, Editor, FString::Format("--parent={}", Reference));
    Items.Add(FMenus::SubmenuEnd());
    Items.Add(FMenus::SubmenuEnd());
}

void FOutlinerSteps::AddMoveToFolderItems(TArray<FMenuItem>& Items, const FOutlinerData& Data, MEditor& Editor, MEntity Entity, FStringView Targets)
{
    // The folders the scene has, out of its folder, or a new one
    Items.Add(FMenus::SubmenuBegin("Move to Folder", !Editor.IsPlaying()));
    for (const FString& Folder : GetWorldFolders(Editor))
    {
        if (Folder != Entity.GetFolder())
        {
            Items.Add(FMenus::Command(Editor, "entity.move", MCommandArguments().Set("entities", Targets).Set("folder", Folder), Folder));
        }
    }
    if (!Entity.GetFolder().IsEmpty())
    {
        Items.Add(FMenus::Command(Editor, "entity.move", MCommandArguments().Set("entities", Targets), "Out of Its Folder"));
    }
    if (Entity.GetParent().IsValid())
    {
        Items.Add(FMenus::Note("A child stays under its parent; only roots show in folders."));
    }
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Note("New folder"));
    Items.Add(FMenus::Field("Enemies", Data.NewFolder, static_cast<int32>(EOutlinerAction::TypeNewFolder)));
    Items.Add(FMenus::Action("Move to New Folder", static_cast<int32>(EOutlinerAction::MoveToNewFolder), false, !Data.NewFolder.IsEmpty()));
    Items.Add(FMenus::SubmenuEnd());
}

void FOutlinerSteps::AddPrefabItems(TArray<FMenuItem>& Items, MEditor& Editor, MEntity Entity, FStringView Reference)
{
    Items.Add(FMenus::SubmenuBegin("Prefab"));
    if (const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>())
    {
        Items.Add(FMenus::Command(Editor, "content.browse", MCommandArguments().Set("asset", Link->Prefab.ToString()), "Select Prefab Asset"));
        Items.Add(FMenus::Command(Editor, "prefab.revert", MCommandArguments().Set("entity", Reference), "Revert Overrides"));
        if (!Editor.GetApplication().GetPrefabs().IsScene(Link->Prefab))
        {
            Items.Add(FMenus::Command(Editor, "prefab.apply", MCommandArguments().Set("entity", Reference)));
        }
        Items.Add(FMenus::Command(Editor, "prefab.unpack", MCommandArguments().Set("entity", Reference), "Unpack"));
    }
    else
    {
        Items.Add(FMenus::Command(Editor, "prefab.create", MCommandArguments().Set("entity", Reference), "Make Prefab from This"));
        const FStringView Why = "This entity is not part of a prefab instance";
        Items.Add(FMenus::Unavailable("Revert Overrides", Why));
        Items.Add(FMenus::Unavailable("Apply Overrides to Prefab", Why));
        Items.Add(FMenus::Unavailable("Unpack", Why));
    }
    Items.Add(FMenus::SubmenuEnd());
}

void FOutlinerSteps::MoveToNewFolder(FOutlinerData& Data, MEditor& Editor)
{
    if (Data.NewFolder.IsEmpty())
    {
        return;
    }
    (void)Editor.RunCommand("entity.move", MCommandArguments().Set("entities", JoinReferences(Data.MoveTargets)).Set("folder", Data.NewFolder));
    Data.NewFolder.Clear();
}

void FOutlinerSteps::ClearFilters(FOutlinerData& Data)
{
    Data.bOnlyUnsaved = false;
    Data.bOnlyProblems = false;
    Data.bOnlyPrefabs = false;
    Data.HiddenKinds.SetNum(0);
    Data.Search.Clear();
}
