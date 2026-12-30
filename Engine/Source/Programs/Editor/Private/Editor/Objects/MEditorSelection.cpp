#include "Editor/Objects/MEditorSelection.h"

#include "World/Components/CGeneratedComponent.h"
#include "World/Objects/MWorld.h"

MEditorSelection::MEditorSelection(TFunction<void()> InOnSelected) : OnSelected(MoveTemp(InOnSelected))
{
}

FEntity MEditorSelection::GetPrimary() const
{
    for (int32 Index = Entities.Num() - 1; Index >= 0; --Index)
    {
        if (Entities[Index].IsValid())
        {
            return Entities[Index];
        }
    }
    return FEntity();
}

TArray<FEntity> MEditorSelection::GetEntities() const
{
    TArray<FEntity> Existing;
    for (const FEntity Entity : Entities)
    {
        if (Entity.IsValid())
        {
            Existing.Add(Entity);
        }
    }
    return Existing;
}

FEntity MEditorSelection::GetSelectable(FEntity Entity)
{
    while (Entity.IsValid() && Entity.HasComponent<CGeneratedComponent>())
    {
        Entity = Entity.GetParent();
    }
    return Entity;
}

void MEditorSelection::Select(FEntity Entity)
{
    Entity = GetSelectable(Entity);
    Set(Entity.IsValid() ? TArray<FEntity>{Entity} : TArray<FEntity>{}, {});
}

void MEditorSelection::Toggle(FEntity Entity)
{
    Entity = GetSelectable(Entity);
    if (!Entity.IsValid())
    {
        return;
    }
    TArray<FEntity> Many = Entities;
    if (Many.Remove(Entity) == 0)
    {
        Many.Add(Entity);
    }
    Set(MoveTemp(Many), {});
}

void MEditorSelection::SelectMany(TArrayView<const FEntity> Many)
{
    TArray<FEntity> Selectable;
    TSet<FEntity> Known;
    for (const FEntity Entity : Many)
    {
        if (const FEntity Found = GetSelectable(Entity); Found.IsValid() && Known.Add(Found))
        {
            Selectable.Add(Found);
        }
    }
    Set(MoveTemp(Selectable), {});
}

void MEditorSelection::Set(TArray<FEntity> Many, FStringView InFolder)
{
    if (Many == Entities && InFolder == Folder)
    {
        return;
    }
    if (!Entities.IsEmpty())
    {
        static constexpr int32 MaxKept = 50;
        Before.Add(Entities);
        After.SetNum(0);
        if (Before.Num() > MaxKept)
        {
            Before.RemoveAt(0);
        }
    }
    Entities = MoveTemp(Many);
    Lookup.Clear();
    for (const FEntity Entity : Entities)
    {
        Lookup.Add(Entity);
    }
    Folder = FString(InFolder);
    ++Serial;
    if (!Entities.IsEmpty())
    {
        OnSelected();
    }
}

bool MEditorSelection::Step(bool bForward, const MWorld& World)
{
    // Entities that are gone, or of another world, are skipped
    TArray<TArray<FEntity>>& From = bForward ? After : Before;
    while (!From.IsEmpty())
    {
        TArray<FEntity> Found;
        for (const FEntity Entity : From.Last())
        {
            if (Entity.GetWorld() == &World && Entity.IsValid())
            {
                Found.Add(Entity);
            }
        }
        From.RemoveAt(From.Num() - 1);
        if (Found.IsEmpty() || Found == Entities)
        {
            continue;
        }
        TArray<TArray<FEntity>> Earlier = MoveTemp(Before);
        TArray<TArray<FEntity>> Later = MoveTemp(After);
        if (!Entities.IsEmpty())
        {
            (bForward ? Earlier : Later).Add(Entities);
        }
        Set(MoveTemp(Found), {});
        Before = MoveTemp(Earlier);
        After = MoveTemp(Later);
        return true;
    }
    return false;
}
