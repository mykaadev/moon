#include "Editor/OutlinerPanel/Libraries/LOutlinerStepsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Editor/Common/Libraries/LEntityIconsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ProblemsPanel/Tools/MProblemsTool.h"
#include "World/Components/CEntityFolderComponent.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CNameComponent.h"
#include "World/Components/CParentComponent.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"

bool LOutlinerStepsLibrary::UpdateRows(FOutlinerData& Data, MWorld& World, bool bPressed)
{
    TArray<FEntity> Changed = TakeChanged(Data, World);
    if (!bPressed)
    {
        Changed.Append(MoveTemp(Data.Held));
        Data.Held.Clear();
    }
    if (Changed.IsEmpty())
    {
        return false;
    }

    // The rows of what changed go. A pressed one keeps the name it is sorted under
    TSet<uint32> Numbers;
    for (const FEntity Entity : Changed)
    {
        Numbers.Add(Entity.GetNumber());
    }
    TArray<FOutlinerRow> Kept;
    Kept.Reserve(Data.List.Rows.Num());
    TMap<uint32, FString> OldNames;
    for (FOutlinerRow& Row : Data.List.Rows)
    {
        if (!Numbers.Contains(Row.Entity.GetNumber()))
        {
            Kept.Add(MoveTemp(Row));
        }
        else if (bPressed)
        {
            OldNames.Add(Row.Entity.GetNumber(), MoveTemp(Row.SortName));
        }
    }

    // What is still there gets a new row
    TArray<FOutlinerRow> Made;
    for (const uint32 Number : Numbers)
    {
        const FEntity Entity = World.GetEntity(Number);
        if (!IsListed(Entity))
        {
            continue;
        }
        FOutlinerRow& Row = Made.Emplace();
        Row.Entity = Entity;
        Row.Parent = Entity.GetParent();
        if (FString* const OldName = OldNames.Find(Number))
        {
            Row.SortName = MoveTemp(*OldName);
            Data.Held.Add(Entity);
        }
        else
        {
            Row.SortName = FString(Entity.GetName()).ToLower();
        }
    }
    Made.Sort(&IsBefore);

    // Both are sorted, so one walk puts them together
    TArray<FOutlinerRow>& Rows = Data.List.Rows;
    Rows.Clear();
    Rows.Reserve(Kept.Num() + Made.Num());
    int32 Next = 0;
    for (FOutlinerRow& Row : Kept)
    {
        for (; Next < Made.Num() && IsBefore(Made[Next], Row); ++Next)
        {
            Rows.Add(MoveTemp(Made[Next]));
        }
        Rows.Add(MoveTemp(Row));
    }
    for (; Next < Made.Num(); ++Next)
    {
        Rows.Add(MoveTemp(Made[Next]));
    }
    return true;
}

TArray<FEntity> LOutlinerStepsLibrary::TakeChanged(FOutlinerData& Data, MWorld& World)
{
    // A world seen first starts its list; one seen before keeps it, such as the scene under a game
    const uint64 Serial = World.GetSerial();
    const int32* const Known = Data.ChangeLists.Find(Serial);
    const int32 List = Known != nullptr ? *Known
                                        : World.WatchChanges<CNameComponent, CParentComponent, CEntityFolderComponent, CPrefabLinkComponent, CGeneratedComponent, CSceneSettingsComponent>();
    Data.ChangeLists.Add(Serial, List);
    TArray<FEntity> Changed = World.TakeChanges(List);
    if (Data.ListWorld == Serial)
    {
        return Changed;
    }
    Data.ListWorld = Serial;
    Data.List = FOutlinerList();
    Data.ListKey.Reset();
    Data.Held.Clear();
    Changed.Clear();
    World.Each<CNameComponent>([&Changed](FEntity Entity, const CNameComponent&)
    {
        Changed.Add(Entity);
    });
    return Changed;
}

bool LOutlinerStepsLibrary::IsListed(FEntity Entity)
{
    return Entity.HasComponent<CNameComponent>() && !Entity.HasComponent<CSceneSettingsComponent>() && !Entity.HasComponent<CGeneratedComponent>();
}

bool LOutlinerStepsLibrary::IsBefore(const FOutlinerRow& Left, const FOutlinerRow& Right)
{
    if (Left.SortName != Right.SortName)
    {
        return Left.SortName < Right.SortName;
    }
    return Left.Entity.GetNumber() < Right.Entity.GetNumber();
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
    List.Shown = 0;
    for (FOutlinerRow& Row : List.Rows)
    {
        Row.bUnsaved = !Editor.IsPlaying() && Editor.GetActiveFile().IsUnsaved(Row.Entity);
        const FString* const Problem = Problems.IsEmpty() ? nullptr : Problems.Find(Row.Entity.GetNumber());
        Row.Problem = Problem != nullptr ? *Problem : FString();
        Row.bMatches = Matches(Data, Editor, Row);
        List.Shown += Row.bMatches ? 1 : 0;
    }
}

bool LOutlinerStepsLibrary::Matches(const FOutlinerData& Data, MEditor& Editor, const FOutlinerRow& Row)
{
    const bool bPasses = (!Data.bOnlyUnsaved || Row.bUnsaved) && (!Data.bOnlyProblems || !Row.Problem.IsEmpty())
        && (!Data.bOnlyPrefabs || Row.Entity.HasComponent<CPrefabLinkComponent>())
        && (Data.HiddenTypes.IsEmpty() || !Data.HiddenTypes.Contains(LEntityIconsLibrary::GetName(Editor, Row.Entity)));
    if (!bPasses || Data.Search.IsEmpty())
    {
        return bPasses;
    }

    // Every entity comes here, so the text of its id is made only when needed. The id counts alone, as most
    // ids hold the 2 of "Crate 2"
    return LTextSearchLibrary::Matches(Data.Search, {Row.Entity.GetName(), LEntityIconsLibrary::GetName(Editor, Row.Entity)})
        || (Row.Entity.GetId().IsValid() && LTextSearchLibrary::Matches(Data.Search, {Row.Entity.GetId().ToString()}));
}

void LOutlinerStepsLibrary::LinkRows(FOutlinerList& List)
{
    // The places of the parents; most entities have no children, so only parents are looked up
    TMap<uint32, int32> Places;
    for (FOutlinerRow& Row : List.Rows)
    {
        Row.FirstChild = IndexNone;
        Row.NextSibling = IndexNone;
        Row.bNeeded = Row.bMatches;
        if (Row.Parent.IsValid())
        {
            Places.Add(Row.Parent.GetNumber(), IndexNone);
        }
    }
    if (Places.IsEmpty())
    {
        return;
    }
    for (int32 Index = 0; Index < List.Rows.Num(); ++Index)
    {
        if (int32* const Place = Places.Find(List.Rows[Index].Entity.GetNumber()))
        {
            *Place = Index;
        }
    }
    const auto FindParent = [&List, &Places](int32 Index)
    {
        const FEntity Parent = List.Rows[Index].Parent;
        const int32* const Place = Parent.IsValid() ? Places.Find(Parent.GetNumber()) : nullptr;
        return Place != nullptr ? *Place : IndexNone;
    };

    // From the last row to the first, so that each child goes before the ones after it
    for (int32 Index = List.Rows.Num() - 1; Index >= 0; --Index)
    {
        if (const int32 Parent = FindParent(Index); Parent != IndexNone)
        {
            List.Rows[Index].NextSibling = List.Rows[Parent].FirstChild;
            List.Rows[Parent].FirstChild = Index;
        }
    }

    // The rows needed to reach a match, marked up from each match to the first one that is marked already
    for (int32 Index = 0; Index < List.Rows.Num(); ++Index)
    {
        for (int32 Up = List.Rows[Index].bMatches ? FindParent(Index) : IndexNone; Up != IndexNone && !List.Rows[Up].bNeeded; Up = FindParent(Up))
        {
            List.Rows[Up].bNeeded = true;
        }
    }
}

TArray<FString> LOutlinerStepsLibrary::GetRootFolders(const FOutlinerList& List)
{
    TArray<FString> Folders;
    for (const auto& [Folder, Roots] : GetFolderRoots(List))
    {
        Folders.Add(Folder);
    }
    Folders.Sort();
    return Folders;
}

TMap<FString, TArray<int32>> LOutlinerStepsLibrary::GetFolderRoots(const FOutlinerList& List)
{
    TMap<FString, TArray<int32>> FolderRoots;
    for (int32 Index = 0; Index < List.Rows.Num(); ++Index)
    {
        const FStringView Folder = List.Rows[Index].Parent.IsValid() ? FStringView() : List.Rows[Index].Entity.GetFolder();
        if (!Folder.IsEmpty())
        {
            FolderRoots.FindOrAdd(Folder).Add(Index);
        }
    }
    return FolderRoots;
}

TMap<FString, int32> LOutlinerStepsLibrary::CountTypes(MEditor& Editor)
{
    TMap<FString, int32> Counts;
    Editor.GetShownWorld().Each<CNameComponent>([&Counts, &Editor](FEntity Entity, const CNameComponent&)
    {
        if (IsListed(Entity))
        {
            ++Counts.FindOrAdd(LEntityIconsLibrary::GetName(Editor, Entity));
        }
    });
    return Counts;
}

int32 LOutlinerStepsLibrary::CountUnsaved(MEditor& Editor)
{
    if (Editor.IsPlaying())
    {
        return 0;
    }
    int32 Count = 0;
    Editor.GetShownWorld().Each<CNameComponent>([&Count, &Editor](FEntity Entity, const CNameComponent&)
    {
        Count += IsListed(Entity) && Editor.GetActiveFile().IsUnsaved(Entity) ? 1 : 0;
    });
    return Count;
}

void LOutlinerStepsLibrary::FoldAll(FOutlinerData& Data)
{
    // Every parent and every folder of a root, hidden folders too
    Data.FoldedEntities.Clear();
    Data.OpenPrefabs.Clear();
    for (const FOutlinerRow& Row : Data.List.Rows)
    {
        if (Row.FirstChild != IndexNone)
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
    FOutlinerLine Line;
    Line.Depth = Depth;
    Line.Index = Index;
    Line.bHasChildren = bTree && Row.FirstChild != IndexNone;
    Line.bFolded = Line.bHasChildren && IsFolded(Data, Row.Entity);
    List.Lines.Add(Line);
    if (!Line.bHasChildren || Line.bFolded)
    {
        return;
    }
    for (int32 Child = Row.FirstChild; Child != IndexNone; Child = List.Rows[Child].NextSibling)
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
