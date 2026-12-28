#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Containers/Types/TDenseMap.h"
#include "Rendering/Types/RenderingTypes.h"
#include "World/Types/FEntity.h"
#include "World/Types/TEntityMap.h"

// Follows a world's meshes frame to frame so drawing pays only for what changed
class MMeshTracker final
{
public: // Functions
    /** Leaves out entities IsHidden accepts; bDimInactive draws inactive ones dark */
    void SetEditRules(TFunction<bool(FEntity)> InIsHidden, bool bInDimInactive);

    /** Sends every mesh again at the next gather, as for a world seen for the first time */
    void Reset();

    /** Gets what changed in World since the last gather; true when all was sent again */
    bool Gather(class MWorld& World, float Alpha, TArray<FRenderMesh>& OutSets, TArray<int32>& OutRemoved,
        class MWorld* Overlay = nullptr);

    /** After Gather: the slot of the particle numbered Id of the emitter Emitter; bOutNew tells that it had none at the last gather */
    [[nodiscard]] int32 PlaceParticle(uint32 Emitter, uint32 Id, bool& bOutNew);

    /** After that: gives back the slots of the particles that are gone */
    void DropParticles(TArray<int32>& OutRemoved);

    /** The number of entities that have a slot */
    [[nodiscard]] int32 GetCount() const { return Slots[0].Num() + Slots[1].Num(); }

private: // Functions
    /** Gathers World, the overlay when bOverlay: all meshes when bAll, else changed ones */
    void GatherWorld(class MWorld& World, bool bOverlay, bool bAll, float Alpha, TArray<FRenderMesh>& OutSets,
        TArray<int32>& OutRemoved);

    /** Puts Entity's mesh in OutSets, or its slot in OutRemoved; once per gather */
    void Consider(FEntity Entity, bool bOverlay, float Alpha, TArray<FRenderMesh>& OutSets, TArray<int32>& OutRemoved);

    /** A free slot, or a new one */
    int32 TakeSlot();

    /** The key of the entity numbered Number, of the overlay when bOverlay */
    [[nodiscard]] static uint64 GetKey(uint32 Number, bool bOverlay);

private: // Variables
    /** The serial numbers of the world and the overlay gathered last; 0 for no overlay */
    uint64 WorldSerial = 0;
    uint64 OverlaySerial = 0;

    /** The change list of transforms, meshes and poses, by world serial */
    TMap<uint64, int32> Lists;

    /** The entities of the world, then those of the overlay: their slots */
    TStaticArray<TEntityMap<int32>, 2> Slots;

    /** By particle, its emitter in the high half: its slot */
    TDenseMap<uint64, int32> Particles;

    /** Slots given back, the last one given again first */
    TArray<int32> FreeSlots;

    /** By slot: the gather that last sent it */
    TArray<uint64> SentIn;

    /** How many gathers ran */
    uint64 Gathers = 0;

    /** The keys of the entities that moved at the last gather and in this one */
    TArray<uint64> LastMoved;
    TArray<uint64> Moved;

    /** True when the next gather sends everything */
    bool bResetNext = true;

    /** Leaves out the entities it accepts, when set */
    TFunction<bool(FEntity)> IsHidden;

    /** True when inactive entities draw darkly rather than not at all */
    bool bDimInactive = false;
};
