#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"
#include "World/MEntity.h"

// Follows the meshes of a world from frame to frame through a change list of transforms and
// meshes, which switching an entity off or moving it under another also fills for everything
// under it, so drawing pays for what changed rather than for what exists. Each entity whose
// mesh draws keeps a numbered slot; a gather tells which slots to fill and which to empty
//
//     TArray<FRenderMesh> Sets;
//     TArray<int32> Removed;
//     if (Tracker.Gather(World, Alpha, Sets, Removed)) { /* everything is sent again */ }
class MMeshTracker final
{
public: // Functions
    /** Leaves out the entities IsHidden accepts, when it is set; with bDimInactive, inactive entities draw darkly without light rather than not at all. Everything is sent again at the next gather */
    void SetEditRules(TFunction<bool(MEntity)> InIsHidden, bool bInDimInactive);

    /** Sends every mesh again at the next gather, as for a world seen for the first time */
    void Reset();

    /**
     * What changed in World since the last gather. OutSets gets each mesh to draw that is new or
     * changed, with its slot, and each moving one again, placed Alpha of the way from the last
     * step to this one; OutRemoved gets the slots that draw nothing now, which OutSets may fill
     * again at once. Returns true when everything was sent again, after a reset or for a world
     * other than the last one: the slots of before are then all gone
     */
    bool Gather(class MWorld& World, float Alpha, TArray<FRenderMesh>& OutSets, TArray<int32>& OutRemoved);

    /** The number of entities that have a slot */
    [[nodiscard]] int32 GetCount() const { return Slots.Num(); }

private: // Functions
    /** Puts Entity's mesh in OutSets, or its slot in OutRemoved when it draws nothing now; once per gather */
    void Consider(MEntity Entity, float Alpha, TArray<FRenderMesh>& OutSets, TArray<int32>& OutRemoved);

private: // Variables
    /** The serial number of the world gathered last */
    uint64 WorldSerial = 0;

    /** By world serial: the change list of transforms and meshes */
    TMap<uint64, int32> Lists;

    /** By entity number: its slot */
    TMap<uint32, int32> Slots;

    /** Slots given back, the last one given again first */
    TArray<int32> FreeSlots;

    /** By slot: the gather that last sent it */
    TArray<uint64> SentIn;

    /** How many gathers ran */
    uint64 Gathers = 0;

    /** The entities that moved at the last gather, sent once more when they stop */
    TArray<uint32> LastMoved;

    /** True when the next gather sends everything */
    bool bResetNext = true;

    /** Leaves out the entities it accepts, when set */
    TFunction<bool(MEntity)> IsHidden;

    /** True when inactive entities draw darkly rather than not at all */
    bool bDimInactive = false;
};
