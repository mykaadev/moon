#include "MEditor.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FWorldCommands.h"
#include "Components/Data/Components.h"
#include "Documents/MEditorDocument.h"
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
            MCommandArguments().Set("location", FString::Format("[{}, {}, {}]", Location.X, Location.Y, Location.Z)));
        return Result.IsSet() ? Result->Entity : MEntity();
    }

    // The play world keeps no history
    MWorld& World = GetShownWorld();
    const MEntity Entity = World.CreateEntity(FWorldCommands::MakeUniqueName(World, "Entity"));
    Entity.Add<FTransformComponent>({.Local = {Location, FQuat::Identity(), FVector::One()}});
    Select(Entity);
    return Entity;
}

FVector MEditor::GetViewCenter() const
{
    return Viewport->GetViewCenter();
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
    while (Entity.IsValid() && Entity.Has<FGeneratedComponent>())
    {
        Entity = Entity.GetParent();
    }
    return Entity;
}

void MEditor::Select(MEntity Entity)
{
    Selected.SetNum(0);
    Entity = GetSelectable(Entity);
    if (Entity.IsValid())
    {
        Selected.Add(Entity);
    }
    SelectedFolder.Clear();
}

void MEditor::ToggleSelected(MEntity Entity)
{
    Entity = GetSelectable(Entity);
    if (!Entity.IsValid())
    {
        return;
    }
    if (Selected.Remove(Entity) == 0)
    {
        Selected.Add(Entity);
    }
    SelectedFolder.Clear();
}

void MEditor::SelectMany(TArrayView<const MEntity> Entities)
{
    Selected.SetNum(0);
    for (const MEntity Entity : Entities)
    {
        if (const MEntity Selectable = GetSelectable(Entity); Selectable.IsValid())
        {
            Selected.AddUnique(Selectable);
        }
    }
    SelectedFolder.Clear();
}

const TArray<FSceneProblem>& MEditor::GetProblems()
{
    // Found again after each change, and once a second for changes made outside commands
    const uint64 Frame = Application->GetFrameCount();
    if (ProblemsAt != GetTransactions().GetChangeCount() || Frame >= ProblemsFrame + 60)
    {
        Problems = FSceneProblems::Find(GetTransactions().GetWorld(), Application->GetComponentTypes(), Application->GetAssetRegistry());
        ProblemsAt = GetTransactions().GetChangeCount();
        ProblemsFrame = Frame;
    }
    return Problems;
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
    Selected.SetNum(0);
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
