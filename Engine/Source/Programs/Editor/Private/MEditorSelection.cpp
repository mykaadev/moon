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
    Entity.AddComponent<FTransformComponent>({.Local = {Location, FQuat::Identity(), FVector::One()}});
    Select(Entity);
    return Entity;
}

FVector MEditor::GetViewCenter() const
{
    return GetTool<SViewportPanel>().GetViewCenter();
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
    Selected = MoveTemp(Entities);
    SelectedFolder = FString(Folder);
    ++SelectionSerial;

    // A new selection is edited in the viewport and Details, so the viewport comes back in front of the Asset Viewer
    if (!Selected.IsEmpty() && FindViewedAsset().IsValid())
    {
        Application->GetUI().FocusPanel(FEditorPanels::Viewport);
    }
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

void MEditor::ToggleHiddenInEditor(MEntity Entity)
{
    ++HiddenChanges;
    const int32 Found = HiddenInEditor.Find(Entity.GetNumber());
    if (Found >= 0)
    {
        HiddenInEditor.RemoveAt(Found);
    }
    else
    {
        HiddenInEditor.Add(Entity.GetNumber());
    }
}
