#include "Editor/Objects/MEditor.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "Editor/ViewportPanel/Tools/MViewportTool.h"
#include "EditorFramework/Documents/Objects/MEditorDocument.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "UI/Objects/MUIContext.h"
#include "World/Components/CGeneratedComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Types/FScenePlane.h"

MWorld& MEditor::GetShownWorld()
{
    return IsPlaying() ? Application->GetWorld() : Documents[ActiveDocument]->GetWorld();
}

FEntity MEditor::AddEntity(const FVector& Location)
{
    if (!IsPlaying())
    {
        const TOptional<FCommandResult> Result = RunCommand("entity.create",
            FCommandArguments().SetArgument("location", FString::Format("[{}, {}, {}]", Location.X, Location.Y, Location.Z)));
        return Result.IsSet() ? LWorldCommandsLibrary::GetResultEntity(GetTransactions().GetWorld(), *Result) : FEntity();
    }

    // The play world keeps no history
    MWorld& World = GetShownWorld();
    const FEntity Entity = World.CreateEntity(LWorldCommandsLibrary::MakeUniqueName(World, "Entity"));
    Entity.AddComponent<CTransformComponent>().Local.Location = Location;
    Select(Entity);
    return Entity;
}

FVector MEditor::GetViewCenter() const
{
    // On the scene's 2D plane: the ground from above, and at the height that is seen in a side view
    MWorld& World = IsPlaying() ? Application->GetWorld() : Documents[ActiveDocument]->GetWorld();
    const FScenePlane Plane = FScenePlane::Of(World);
    return Plane.FromPlane(Plane.ToPlane(GetTool<MViewportTool>().GetViewCenter()));
}

FEntity MEditor::GetSelection() const
{
    for (int32 Index = Selected.Num() - 1; Index >= 0; --Index)
    {
        if (Selected[Index].IsValid())
        {
            return Selected[Index];
        }
    }
    return FEntity();
}

TArray<FEntity> MEditor::GetSelectedEntities() const
{
    TArray<FEntity> Entities;
    for (const FEntity Entity : Selected)
    {
        if (Entity.IsValid())
        {
            Entities.Add(Entity);
        }
    }
    return Entities;
}

FEntity MEditor::GetSelectable(FEntity Entity)
{
    while (Entity.IsValid() && Entity.HasComponent<CGeneratedComponent>())
    {
        Entity = Entity.GetParent();
    }
    return Entity;
}

void MEditor::Select(FEntity Entity)
{
    Entity = GetSelectable(Entity);
    SetSelection(Entity.IsValid() ? TArray<FEntity>{Entity} : TArray<FEntity>{}, {});
}

void MEditor::ToggleSelected(FEntity Entity)
{
    Entity = GetSelectable(Entity);
    if (!Entity.IsValid())
    {
        return;
    }
    TArray<FEntity> Entities = Selected;
    if (Entities.Remove(Entity) == 0)
    {
        Entities.Add(Entity);
    }
    SetSelection(MoveTemp(Entities), {});
}

void MEditor::SelectMany(TArrayView<const FEntity> Entities)
{
    TArray<FEntity> Selectable;
    for (const FEntity Entity : Entities)
    {
        if (const FEntity Found = GetSelectable(Entity); Found.IsValid())
        {
            Selectable.AddUnique(Found);
        }
    }
    SetSelection(MoveTemp(Selectable), {});
}

void MEditor::SetSelection(TArray<FEntity> Entities, FStringView Folder)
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
    TArray<TArray<FEntity>>& From = bForward ? SelectedAfter : SelectedBefore;
    while (!From.IsEmpty())
    {
        TArray<FEntity> Found;
        for (const FEntity Entity : From.Last())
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
        TArray<TArray<FEntity>> Before = MoveTemp(SelectedBefore);
        TArray<TArray<FEntity>> After = MoveTemp(SelectedAfter);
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
    const TArray<FEntity> Entities = GetSelectedEntities();
    if (Entities.IsEmpty())
    {
        return;
    }
    if (!IsPlaying())
    {
        RunCommand("entity.delete");
        return;
    }
    for (const FEntity Entity : Entities)
    {
        if (Entity.IsValid())
        {
            Entity.Destroy();
        }
    }
    SetSelection({}, SelectedFolder);
}

bool MEditor::IsHiddenInEditor(FEntity Entity) const
{
    for (FEntity Current = Entity; Current.IsValid(); Current = Current.GetParent())
    {
        if (HiddenInEditor.Contains(Current.GetNumber()))
        {
            return true;
        }
    }
    return false;
}

void MEditor::SetHiddenInEditor(FEntity Entity, bool bHidden)
{
    ++HiddenChanges;
    HiddenInEditor.Remove(Entity.GetNumber());
    if (bHidden)
    {
        HiddenInEditor.Add(Entity.GetNumber());
    }
}

void MEditor::HideOnly(TArrayView<const FEntity> Entities)
{
    ++HiddenChanges;
    HiddenInEditor.SetNum(0);
    for (const FEntity Entity : Entities)
    {
        HiddenInEditor.Add(Entity.GetNumber());
    }
}

bool MEditor::IsLockedInEditor(FEntity Entity) const
{
    for (FEntity Current = Entity; Current.IsValid() && !LockedInEditor.IsEmpty(); Current = Current.GetParent())
    {
        if (LockedInEditor.Contains(Current))
        {
            return true;
        }
    }
    return false;
}

void MEditor::SetLockedInEditor(FEntity Entity, bool bLocked)
{
    LockedInEditor.Remove(Entity);
    if (bLocked)
    {
        LockedInEditor.Add(Entity);
    }
}