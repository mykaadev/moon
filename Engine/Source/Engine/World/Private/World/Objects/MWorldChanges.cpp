#include "World/Objects/MWorld.h"

TArray<FEntity> MWorld::TakeChanges(int32 List)
{
    ENGINE_CHECKF(ChangeLists.IsValidIndex(List) && List != TransformChanges, "There is no change list {}. WatchChanges gives the numbers.", List);
    return TakeList(List);
}

void MWorld::AddChange(int32 List, FEntity Entity)
{
    ENGINE_CHECKF(ChangeLists.IsValidIndex(List), "There is no change list {}. WatchChanges gives the numbers.", List);
    AddToList(List, Entity.Handle);
}

TArray<FEntity> MWorld::TakeList(int32 List)
{
    FChangeList& Changes = ChangeLists[List];
    for (const FEntity Entity : Changes.Entities)
    {
        Changes.Listed[GetListIndex(Entity.Handle)] = FEntity::NullHandle;
    }

    // The next step changes about as many, so they need not make room one by one
    TArray<FEntity> Taken = MoveTemp(Changes.Entities);
    Changes.Entities.Clear();
    Changes.Entities.Reserve(Taken.Num());
    return Taken;
}

void MWorld::RecordChange(uint32 Type, uint32 Handle, int32 SkipList)
{
#if ENGINE_BUILD_DEBUG
    ENGINE_CHECKF(GetThreadKey() == OwnerThread, "A component of entity {} changed on a thread that did not make its world. Components change on the main thread only.", Handle);
#endif
    const TArray<int32>* const Lists = Watchers.Find(Type);
    for (int32 Index = 0; Lists != nullptr && Index < Lists->Num(); ++Index)
    {
        if ((*Lists)[Index] != SkipList && (*Lists)[Index] != QuietList)
        {
            AddToList((*Lists)[Index], Handle);
        }
    }
}

void MWorld::MarkComponents(uint32 Handle)
{
    // One of the values can be whether a behavior is on
    bBehaviorsChanged = bBehaviorsChanged || Registry.all_of<CBehaviorListComponent>(ToStorage(Handle));
    for (int32 Index = 0; Index < ChangeLists.Num(); ++Index)
    {
        for (const uint32 Type : ChangeLists[Index].Types)
        {
            const entt::sparse_set* const Storage = Registry.storage(Type);
            if (Storage != nullptr && Storage->contains(ToStorage(Handle)))
            {
                AddToList(Index, Handle);
                break;
            }
        }
    }
}

void MWorld::MarkSubtree(uint32 Handle)
{
    MarkComponents(Handle);
    if (const TArray<uint32>* const Children = ChildrenByParent.Find(Handle))
    {
        for (const uint32 Child : TArray<uint32>(*Children))
        {
            MarkSubtree(Child);
        }
    }
}

void MWorld::AddToList(int32 List, uint32 Handle)
{
    FChangeList& Changes = ChangeLists[List];
    const int32 Index = GetListIndex(Handle);
    if (Changes.Listed.Num() <= Index)
    {
        Changes.Listed.SetNum(Index + 1, FEntity::NullHandle);
    }
    if (Changes.Listed[Index] != Handle)
    {
        Changes.Listed[Index] = Handle;
        Changes.Entities.Add(FEntity(this, Handle));
    }
}

void MWorld::AddExisting(int32 List, uint32 Type)
{
    // In the storage's order, which starts with the oldest
    const entt::sparse_set* const Storage = Registry.storage(Type);
    for (int32 Index = 0; Storage != nullptr && Index < static_cast<int32>(Storage->size()); ++Index)
    {
        AddToList(List, ToHandle(Storage->data()[Index]));
    }
}

bool MWorld::IsListed(int32 List, uint32 Handle) const
{
    const TArray<uint32>& Listed = ChangeLists[List].Listed;
    const int32 Index = GetListIndex(Handle);
    return Index < Listed.Num() && Listed[Index] == Handle;
}

int32 MWorld::GetListIndex(uint32 Handle)
{
    return static_cast<int32>(entt::to_entity(ToStorage(Handle)));
}

#if ENGINE_BUILD_DEBUG
uint64 MWorld::GetThreadKey()
{
    // Each thread has its own copy of the marker, so its address names the thread
    static thread_local uint8 Marker = 0;
    return reinterpret_cast<uint64>(&Marker);
}
#endif
