#include "MEditor.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FWorldCommands.h"
#include "Components/Data/Components.h"
#include "Documents/MEditorDocument.h"
#include "Panels/FEditorPanels.h"
#include "UI/MUIContext.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/UI/SViewportPanel.h"
#include "World/FScenePlane.h"

MWorld& MEditor::GetShownWorld()
{
    return IsPlaying() ? Application->GetWorld() : Documents[ActiveDocument]->GetWorld();
}

MEntity MEditor::AddEntity(const FVector& Location)
{
    if (!IsPlaying())
    {
        const TOptional<FCommandResult> Result = RunCommand("entity.create",
            MCommandArguments().SetArgument("location", FString::Format("[{}, {}, {}]", Location.X, Location.Y, Location.Z)));
        return Result.IsSet() ? FWorldCommands::GetResultEntity(GetTransactions().GetWorld(), *Result) : MEntity();
    }

    // The play world keeps no history
    MWorld& World = GetShownWorld();
    const MEntity Entity = World.CreateEntity(FWorldCommands::MakeUniqueName(World, "Entity"));
    Entity.AddComponent<FTransformComponent>().Local.Location = Location;
    Select(Entity);
    return Entity;
}

FVector MEditor::GetViewCenter() const
{
    // On the scene's 2D plane: the ground from above, and at the height that is seen in a side view
    MWorld& World = IsPlaying() ? Application->GetWorld() : Documents[ActiveDocument]->GetWorld();
    const FScenePlane Plane = FScenePlane::Of(World);
    return Plane.FromPlane(Plane.ToPlane(GetTool<SViewportPanel>().GetViewCenter()));
}

MEntity MEditor::GetSelection() const
{
    for (int32 Index = Selected.Num() - 1; Index >= 0; --Index)
    {
        if (Selected[Index].IsValid())
        {
            return Selected[Index];
        }
    }
    return MEntity();
}

TArray<MEntity> MEditor::GetSelectedEntities() const
{
    TArray<MEntity> Entities;
    for (const MEntity Entity : Selected)
    {
        if (Entity.IsValid())
        {
            Entities.Add(Entity);
        }
    }
    return Entities;
}

MEntity MEditor::GetSelectable(MEntity Entity)
{
    while (Entity.IsValid() && Entity.HasComponent<FGeneratedComponent>())
    {
        Entity = Entity.GetParent();
    }
    return Entity;
}

void MEditor::Select(MEntity Entity)
{
    Entity = GetSelectable(Entity);
    SetSelection(Entity.IsValid() ? TArray<MEntity>{Entity} : TArray<MEntity>{}, {});
}

void MEditor::ToggleSelected(MEntity Entity)
{
    Entity = GetSelectable(Entity);
    if (!Entity.IsValid())
    {
        return;
    }
    TArray<MEntity> Entities = Selected;
    if (Entities.Remove(Entity) == 0)
    {
        Entities.Add(Entity);
    }
    SetSelection(MoveTemp(Entities), {});
}

void MEditor::SelectMany(TArrayView<const MEntity> Entities)
{
    TArray<MEntity> Selectable;
    for (const MEntity Entity : Entities)
    {
        if (const MEntity Found = GetSelectable(Entity); Found.IsValid())
        {
            Selectable.AddUnique(Found);
        }
    }
    SetSelection(MoveTemp(Selectable), {});
}

void MEditor::SetSelection(TArray<MEntity> Entities, FStringView Folder)
{
    if (Entities == Selected && Folder == SelectedFolder)
    {
        return;
    }
    if (!Selected.IsEmpty())
    {
        static constexpr int32 MaxKept = 50;
        SelectedBefore.Add(Selected);
        SelectedAfter.SetNum(0);
        if (SelectedBefore.Num() > MaxKept)
        {
            SelectedBefore.RemoveAt(0);
        }
    }
    Selected = MoveTemp(Entities);
    SelectedFolder = FString(Folder);
    ++SelectionSerial;

    // A new selection is edited in the viewport and Details, so the viewport comes to front
    if (!Selected.IsEmpty() && FindViewedAsset().IsValid())
    {
        Application->GetUI().FocusPanel(FEditorPanels::Viewport);
    }
}

bool MEditor::StepSelection(bool bForward)
{
    // Entities that are gone, or of a world that is not shown, are skipped
    TArray<TArray<MEntity>>& From = bForward ? SelectedAfter : SelectedBefore;
    while (!From.IsEmpty())
    {
        TArray<MEntity> Found;
        for (const MEntity Entity : From.Last())
        {
            if (Entity.GetWorld() == &GetShownWorld() && Entity.IsValid())
            {
                Found.Add(Entity);
            }
        }
        From.RemoveAt(From.Num() - 1);
        if (Found.IsEmpty() || Found == Selected)
        {
            continue;
        }
        TArray<TArray<MEntity>> Before = MoveTemp(SelectedBefore);
        TArray<TArray<MEntity>> After = MoveTemp(SelectedAfter);
        if (!Selected.IsEmpty())
        {
            (bForward ? Before : After).Add(Selected);
        }
        SetSelection(MoveTemp(Found), {});
        SelectedBefore = MoveTemp(Before);
        SelectedAfter = MoveTemp(After);
        return true;
    }
    return false;
}

void MEditor::DestroySelection()
{
    // Every selected entity; in the edit world through the command, which can be undone
    const TArray<MEntity> Entities = GetSelectedEntities();
    if (Entities.IsEmpty())
    {
        return;
    }
    if (!IsPlaying())
    {
        RunCommand("entity.delete");
        return;
    }
    for (const MEntity Entity : Entities)
    {
        if (Entity.IsValid())
        {
            Entity.Destroy();
        }
    }
    SetSelection({}, SelectedFolder);
}

bool MEditor::IsHiddenInEditor(MEntity Entity) const
{
    for (MEntity Current = Entity; Current.IsValid(); Current = Current.GetParent())
    {
        if (HiddenInEditor.Contains(Current.GetNumber()))
        {
            return true;
        }
    }
    return false;
}

void MEditor::SetHiddenInEditor(MEntity Entity, bool bHidden)
{
    ++HiddenChanges;
    HiddenInEditor.Remove(Entity.GetNumber());
    if (bHidden)
    {
        HiddenInEditor.Add(Entity.GetNumber());
    }
}

void MEditor::HideOnly(TArrayView<const MEntity> Entities)
{
    ++HiddenChanges;
    HiddenInEditor.SetNum(0);
    for (const MEntity Entity : Entities)
    {
        HiddenInEditor.Add(Entity.GetNumber());
    }
}

bool MEditor::IsLockedInEditor(MEntity Entity) const
{
    for (MEntity Current = Entity; Current.IsValid() && !LockedInEditor.IsEmpty(); Current = Current.GetParent())
    {
        if (LockedInEditor.Contains(Current))
        {
            return true;
        }
    }
    return false;
}

void MEditor::SetLockedInEditor(MEntity Entity, bool bLocked)
{
    LockedInEditor.Remove(Entity);
    if (bLocked)
    {
        LockedInEditor.Add(Entity);
    }
}