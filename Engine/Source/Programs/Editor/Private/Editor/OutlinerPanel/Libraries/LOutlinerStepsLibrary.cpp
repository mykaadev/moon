#include "Editor/OutlinerPanel/Libraries/LOutlinerStepsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ProblemsPanel/Tools/MProblemsTool.h"
#include "World/Components/CNameComponent.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"

void LOutlinerStepsLibrary::KeepSortNames(FOutlinerList& List, const FOutlinerList& Last)
{
    TMap<uint32, const FString*> Names;
    for (const FOutlinerRow& Row : Last.Rows)
    {
        Names.Add(Row.Entity.GetNumber(), &Row.SortName);
    }
    for (FOutlinerRow& Row : List.Rows)
    {
        const FString* const* const Name = Names.Find(Row.Entity.GetNumber());
        Row.SortName = Name != nullptr ? **Name : Row.SortName;
    }
}

void LOutlinerStepsLibrary::SortRows(FOutlinerList& List, const FOutlinerList& Last)
{
    const auto IsBefore = [&List](int32 Left, int32 Right)
    {
        if (List.Rows[Left].SortName != List.Rows[Right].SortName)
        {
            return List.Rows[Left].SortName < List.Rows[Right].SortName;
        }
        return List.Rows[Left].Entity.GetNumber() < List.Rows[Right].Entity.GetNumber();
    };

    // The order of the last list is nearly always right still, which one look at each row tells
    List.Order = Last.Order;
    bool bSorted = List.Order.Num() == List.Rows.Num();
    for (int32 Index = 1; bSorted && Index < List.Order.Num(); ++Index)
    {
        bSorted = IsBefore(List.Order[Index - 1], List.Order[Index]);
    }
    if (!bSorted)
    {
        List.Order.SetNum(0);
        for (int32 Index = 0; Index < List.Rows.Num(); ++Index)
        {
            List.Order.Add(Index);
        }
        List.Order.Sort(IsBefore);
    }

    // Sorted through their places, so each name is lowered once
    TArray<FOutlinerRow> Sorted;
    Sorted.Reserve(List.Rows.Num());
    for (const int32 Index : List.Order)
    {
        Sorted.Add(MoveTemp(List.Rows[Index]));
    }
    List.Rows = MoveTemp(Sorted);
}

TMap<uint32, FString> LOutlinerStepsLibrary::GetProblems(MEditor& Editor)
{
    TMap<uint32, FString> Problems;
    for (const FSceneProblem& Problem : Editor.GetTool<MProblemsTool>().Get())
    {
        if (Problem.Entity.IsValid() && Problems.Find(Problem.Entity.GetNumber()) == nullptr)
        {
            Problems.Add(Problem.Entity.GetNumber(), FString::Format("{} {}", Problem.Path, Problem.Message));
        }
    }
    return Problems;
}

void LOutlinerStepsLibrary::MarkRows(const FOutlinerData& Data, MEditor& Editor, FOutlinerList& List)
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

bool LOutlinerStepsLibrary::Matches(const FOutlinerData& Data, const FOutlinerRow& Row)
{
    const bool bPasses = (!Data.bOnlyUnsaved || Row.bUnsaved) && (!Data.bOnlyProblems || !Row.Problem.IsEmpty())
        && (!Data.bOnlyPrefabs || Row.Entity.HasComponent<CPrefabLinkComponent>())
        && !Data.HiddenTypes.Contains(FString(Row.Type));
    if (!bPasses || Data.Search.IsEmpty())
    {
        return bPasses;
    }

    // Every entity comes here, so the text of its id is made only when needed. The id counts alone, as most
    // ids hold the 2 of "Crate 2"
    return LTextSearchLibrary::Matches(Data.Search, {Row.Entity.GetName(), Row.Type})
        || (Row.Entity.GetId().IsValid() && LTextSearchLibrary::Matches(Data.Search, {Row.Entity.GetId().ToString()}));
}

void LOutlinerStepsLibrary::LinkRows(FOutlinerList& List)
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
            const FEntity Parent = List.Rows[Up].Parent;
            const int32* const Place = Parent.IsValid() ? Places.Find(Parent.GetNumber()) : nullptr;
            Up = Place != nullptr ? *Place : IndexNone;
        }
    }
}

TArray<FString> LOutlinerStepsLibrary::GetRootFolders(const FOutlinerList& List)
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

TMap<FString, TArray<int32>> LOutlinerStepsLibrary::GetFolderRoots(const FOutlinerList& List)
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

int32 LOutlinerStepsLibrary::CountType(const FOutlinerList& List, FStringView Type)
{
    int32 Count = 0;
    for (const FOutlinerRow& Row : List.Rows)
    {
        Count += Row.Type == Type ? 1 : 0;
    }
    return Count;
}

void LOutlinerStepsLibrary::FoldAll(FOutlinerData& Data)
{
    // Every parent and every folder of a root, hidden folders too
    Data.FoldedEntities.Clear();
    Data.OpenPrefabs.Clear();
    for (const FOutlinerRow& Row : Data.List.Rows)
    {
        if (Data.List.Children.Find(Row.Entity.GetNumber()) != nullptr)
        {
            Data.FoldedEntities.Add(Row.Entity.GetNumber());
        }
    }
    Data.FoldedFolders = GetRootFolders(Data.List);
}

bool LOutlinerStepsLibrary::IsInstanceRoot(FEntity Entity)
{
    const CPrefabLinkComponent* const Link = Entity.FindComponent<CPrefabLinkComponent>();
    return Link != nullptr && Link->Path.IsEmpty();
}

bool LOutlinerStepsLibrary::IsFolded(const FOutlinerData& Data, FEntity Entity)
{
    return IsInstanceRoot(Entity) ? !Data.OpenPrefabs.Contains(Entity.GetNumber()) : Data.FoldedEntities.Contains(Entity.GetNumber());
}

void LOutlinerStepsLibrary::SetFolded(FOutlinerData& Data, FEntity Entity, bool bFolded)
{
    if (IsFolded(Data, Entity) == bFolded)
    {
        return;
    }
    Data.ListKey.Reset();
    const bool bPrefab = IsInstanceRoot(Entity);
    TSet<uint32>& Listed = bPrefab ? Data.OpenPrefabs : Data.FoldedEntities;
    if (bFolded != bPrefab)
    {
        Listed.Add(Entity.GetNumber());
    }
    else
    {
        Listed.Remove(Entity.GetNumber());
    }
}

void LOutlinerStepsLibrary::AddLine(const FOutlinerData& Data, FOutlinerList& List, int32 Index, int32 Depth, bool bTree)
{
    const FOutlinerRow& Row = List.Rows[Index];
    if (bTree ? !Row.bNeeded : !Row.bMatches)
    {
        return;
    }
    const TArray<int32>* const Children = bTree ? List.Children.Find(Row.Entity.GetNumber()) : nullptr;
    const bool bFolded = IsFolded(Data, Row.Entity);
    FOutlinerLine Line;
    Line.Depth = Depth;
    Line.Index = Index;
    Line.bHasChildren = Children != nullptr;
    Line.bFolded = bFolded;
    List.Lines.Add(Line);
    if (!bTree || bFolded || Children == nullptr)
    {
        return;
    }
    for (const int32 Child : *Children)
    {
        AddLine(Data, List, Child, Depth + 1, true);
    }
}

FString LOutlinerStepsLibrary::JoinReferences(TArrayView<const FEntity> Entities)
{
    const TArray<FString> References = LWorldCommandsLibrary::GetReferences(Entities);
    return FString::Join(References, ",");
}

TArray<FString> LOutlinerStepsLibrary::GetWorldFolders(MEditor& Editor)
{
    TArray<FString> Folders;
    Editor.GetShownWorld().Each<CNameComponent>(
        [&Folders](FEntity Entity, const CNameComponent&)
    {
        if (!Entity.GetFolder().IsEmpty())
        {
            Folders.AddUnique(FString(Entity.GetFolder()));
        }
    });
    Folders.Sort();
    return Folders;
}

void LOutlinerStepsLibrary::AddMoveToFolderItems(
    TArray<FMenuItem>& Items, const FOutlinerData& Data, MEditor& Editor, FEntity Entity, FStringView Targets)
{
    // The folders the scene has, out of its folder, or a new one
    Items.Add(LMenusLibrary::SubmenuBegin("Move to Folder", !Editor.IsPlaying()));
    for (const FString& Folder : GetWorldFolders(Editor))
    {
        if (Folder != Entity.GetFolder())
        {
            Items.Add(LMenusLibrary::Command(Editor, "entity.move", FCommandArguments().SetArgument("entities", Targets).SetArgument("folder", Folder), Folder));
        }
    }
    if (!Entity.GetFolder().IsEmpty())
    {
        Items.Add(LMenusLibrary::Command(Editor, "entity.move", FCommandArguments().SetArgument("entities", Targets), "Out of Its Folder"));
    }
    if (Entity.GetParent().IsValid())
    {
        Items.Add(LMenusLibrary::Note("A child stays under its parent; only roots show in folders."));
    }
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::Note("New folder"));
    Items.Add(LMenusLibrary::Field("Enemies", Data.NewFolder, EOutlinerAction::TypeNewFolder));
    Items.Add(LMenusLibrary::Action("Move to New Folder", EOutlinerAction::MoveToNewFolder, false, !Data.NewFolder.IsEmpty()));
    Items.Add(LMenusLibrary::SubmenuEnd());
}

void LOutlinerStepsLibrary::MoveToNewFolder(FOutlinerData& Data, MEditor& Editor)
{
    if (Data.NewFolder.IsEmpty())
    {
        return;
    }
    (void)Editor.RunCommand("entity.move",
        FCommandArguments().SetArgument("entities", JoinReferences(Data.MoveTargets)).SetArgument("folder", Data.NewFolder));
    Data.NewFolder.Clear();
}
