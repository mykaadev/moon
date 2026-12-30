#include "Editor/Objects/MEditorMarks.h"

#include "World/Objects/MWorld.h"

void MEditorMarks::SetHidden(FEntity Entity, bool bHidden)
{
    ++HiddenChanges;
    Mark(Hidden, Entity, bHidden);
}

void MEditorMarks::HideOnly(const MWorld& World, TArrayView<const FEntity> Entities)
{
    ++HiddenChanges;
    for (const FEntity Entity : Hidden.ToArray())
    {
        if (Entity.GetWorld() == &World)
        {
            Hidden.Remove(Entity);
        }
    }
    for (const FEntity Entity : Entities)
    {
        Hidden.Add(Entity);
    }
}

void MEditorMarks::SetLocked(FEntity Entity, bool bLocked)
{
    Mark(Locked, Entity, bLocked);
}

bool MEditorMarks::IsMarked(const TSet<FEntity>& Marked, FEntity Entity)
{
    for (FEntity Current = Entity; Current.IsValid() && !Marked.IsEmpty(); Current = Current.GetParent())
    {
        if (Marked.Contains(Current))
        {
            return true;
        }
    }
    return false;
}

void MEditorMarks::Mark(TSet<FEntity>& Marked, FEntity Entity, bool bMarked)
{
    if (bMarked)
    {
        Marked.Add(Entity);
    }
    else
    {
        Marked.Remove(Entity);
    }
}
