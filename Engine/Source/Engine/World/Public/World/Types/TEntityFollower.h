#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Containers/Types/TDenseMap.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

// What a subsystem keeps for each active entity with the component MainType, such as the meshes of a lake. The record comes
// and goes with the component, and the world tells which changed, so entities that rest cost nothing. A RecordType has a
// member Entity, which the follower sets. A change of one of OtherTypes counts too, on any entity
template <typename RecordType, typename MainType, typename... OtherTypes>
class TEntityFollower final
{
public: // Functions
    /**
     * Brings the records up to date with World, at first with all that is there. Calls OnLeave with each record that goes, whose
     * Entity may be gone already, then OnChange with each that is new or changed. Gives true when anything changed
     */
    template <typename LeaveType, typename ChangeType>
    bool Follow(MWorld& World, const LeaveType& OnLeave, const ChangeType& OnChange)
    {
        if (List == IndexNone)
        {
            List = World.WatchChanges<MainType, OtherTypes...>();
        }
        const TArray<FEntity> Listed = World.TakeChanges(List);
        for (const FEntity Entity : Listed)
        {
            if (const int32* const Index = Indices.Find(Entity.GetNumber()); Index != nullptr && !IsWanted(Entity))
            {
                Remove(*Index, OnLeave);
            }
        }
        for (const FEntity Entity : Listed)
        {
            if (IsWanted(Entity))
            {
                OnChange(FindOrAdd(Entity));
            }
        }
        return !Listed.IsEmpty();
    }

    /** The records, in no order that lasts */
    [[nodiscard]] const TArray<TUniquePtr<RecordType>>& GetRecords() const { return Records; }

    /** The record of Entity, or null */
    [[nodiscard]] RecordType* Find(FEntity Entity) const
    {
        const int32* const Index = Indices.Find(Entity.GetNumber());
        return Index != nullptr ? Records[*Index].Get() : nullptr;
    }

private: // Functions
    /** True when Entity should have a record */
    [[nodiscard]] static bool IsWanted(FEntity Entity)
    {
        return Entity.IsValid() && Entity.HasComponent<MainType>() && Entity.HasComponent<CTransformComponent>() && Entity.IsActive();
    }

    /** The record of Entity, made when it has none */
    [[nodiscard]] RecordType& FindOrAdd(FEntity Entity)
    {
        if (RecordType* const Record = Find(Entity))
        {
            return *Record;
        }
        Indices.Add(Entity.GetNumber(), Records.Num());
        RecordType& Record = *Records.Emplace(MakeUnique<RecordType>());
        Record.Entity = Entity;
        return Record;
    }

    /** Takes the record at Index away; the last one takes its place */
    template <typename LeaveType>
    void Remove(int32 Index, const LeaveType& OnLeave)
    {
        const TUniquePtr<RecordType> Record = MoveTemp(Records[Index]);
        Indices.Remove(Record->Entity.GetNumber());
        TUniquePtr<RecordType> Last = Records.Pop();
        if (Index < Records.Num())
        {
            Indices.Add(Last->Entity.GetNumber(), Index);
            Records[Index] = MoveTemp(Last);
        }
        OnLeave(*Record);
    }

private: // Variables
    /** The change list of the types, once it follows a world */
    int32 List = IndexNone;

    /** The records, each at its own place in memory for as long as it lives */
    TArray<TUniquePtr<RecordType>> Records;

    /** By the number of an entity: its record */
    TDenseMap<uint32, int32> Indices;
};
