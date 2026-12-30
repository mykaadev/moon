#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Terrain/Components/CTerrainModifierComponent.h"
#include "Terrain/Components/CTerrainVolumeComponent.h"
#include "Terrain/Types/FTerrainGround.h"
#include "World/Splines/Components/CSplineComponent.h"
#include "World/Types/FEntity.h"

// The modifiers of one terrain, stacked on what brushes made: works out the ground that shows, and only where something
// changed since the last time
class MTerrainModifiers final
{
public: // Functions
    /** A stack without modifiers */
    MTerrainModifiers() = default;

    MTerrainModifiers(const MTerrainModifiers&) = delete;
    MTerrainModifiers& operator=(const MTerrainModifiers&) = delete;

    /** Takes the active modifiers and volumes under Terrain as they are now; true when one of them changed */
    bool Gather(FEntity Terrain);

    /** True when the terrain has no modifiers and no volumes */
    [[nodiscard]] bool IsEmpty() const { return Modifiers.IsEmpty() && Volumes.IsEmpty(); }

    /** Gives Ground the volumes; around them its points are at most Detail centimeters apart, and it has Layers surfaces */
    void AddVolumes(FTerrainGround& Ground, float Detail, int32 Layers);

    /** Gives Ground the sculpt with every modifier applied, worked out on Jobs when given. Images come from Loader. After
     * AddVolumes, so that the ground around the openings of caves gets their surface */
    void Apply(FTerrainGround& Ground, class MJobSystem* Jobs, class MAssetLoader& Loader);

    /** The height at Point, seen from above, of what brushes made in Sculpted with every modifier but the one of Ignored */
    [[nodiscard]] float SampleHeight(const FTerrainGround& Sculpted, FVector2 Point, FEntity Ignored) const;

    /** How many tiles were worked out so far, to see how little a change costs */
    [[nodiscard]] int32 GetTileCount() const { return TileCount; }

private: // Types
    /** What an entity under the terrain has now, before anything of it is copied */
    template <typename ComponentType>
    struct TFound final
    {
        /** The entity with its component, and its spline or null */
        FEntity Entity;
        const ComponentType* Values = nullptr;
        const CSplineComponent* Spline = nullptr;

        /** Its place relative to the terrain */
        FTransform Space;

        /** True when Kept, what was gathered before, is still the same */
        template <typename KeptType>
        [[nodiscard]] bool IsAs(const KeptType& Kept) const
        {
            static const CSplineComponent NoSpline;
            return Entity == Kept.Entity && Space == Kept.Space && *Values == Kept.Values && (Spline != nullptr ? *Spline : NoSpline) == Kept.Spline;
        }

        /** Keeps a copy of it in Out */
        template <typename KeptType>
        void CopyTo(KeptType& Out) const
        {
            Out.Entity = Entity;
            Out.Values = *Values;
            Out.Space = Space;
            Out.Spline = Spline != nullptr ? *Spline : CSplineComponent();
        }
    };

    /** One modifier as it was last gathered */
    struct FModifier final
    {
        /** Its entity, and what it is made from */
        FEntity Entity;
        CTerrainModifierComponent Values;
        FTransform Space;
        CSplineComponent Spline;

        /** Its place for its area, ready for workers */
        FTerrainAreaSource Source;

        /** The box that it can change, seen from above */
        FVector2 Min;
        FVector2 Max;
    };

    /** One volume as it was last gathered */
    struct FVolume final
    {
        /** Its entity, and what it is made from */
        FEntity Entity;
        CTerrainVolumeComponent Values;
        FTransform Space;
        CSplineComponent Spline;
    };

    /** A box seen from above */
    struct FFlatBox final
    {
        /** Its corners */
        FVector2 Min;
        FVector2 Max;
    };

private: // Functions
    /** The active modifiers and volumes under Entity, in the order of the entities, without what generated children hold.
     * TerrainSpace is the place of the terrain in the world */
    static void Collect(const FTransform& TerrainSpace, FEntity Entity, TArray<TFound<CTerrainModifierComponent>>& Out,
        TArray<TFound<CTerrainVolumeComponent>>& OutVolumes);

    /** Paints the ground of Patch around the openings of the volumes that show a surface */
    static void PaintOpenings(const FTerrainVolumeSet& Set, FTerrainPatch& Patch);

    /** The box in which PaintOpenings paints around Place; an empty one when it shows no surface */
    [[nodiscard]] static FFlatBox GetSeamBox(const FTerrainVolumePlace& Place);

    /** Sets what Modifier's Source and box are from its values */
    static void Prepare(FModifier& Modifier);

    /** The tiles that must be worked out: 1 for each, for the change from Base to Ground's sculpt and the stale boxes */
    [[nodiscard]] TArray<uint8> FindStale(const FTerrainGround& Ground, const FTerrainSculpt& NewBase) const;

    /** Marks the tiles of Ground whose samples can lie in the box from Min to Max */
    void Mark(const FTerrainGround& Ground, FVector2 Min, FVector2 Max, TArray<uint8>& Tiles) const;

    /** Works out tile Index of Out from Ground, whose sculpt is what brushes made, without the modifier of Ignored.
     * bPainted tells that brushes painted From */
    void MakeTile(const FTerrainGround& Ground, const FTerrainSculpt& From, bool bPainted, int32 Index, FTerrainSculpt& Out,
        FEntity Ignored = FEntity()) const;

    /** Sets the Shares of Patch from its Distances and Falloff; false when none is above 0 */
    [[nodiscard]] static bool FadeOut(FTerrainPatch& Patch, float Falloff);

private: // Variables
    /** The modifiers, in the order they work */
    TArray<FModifier> Modifiers;

    /** The volumes, in the order they work, and the set made of them with a hash of what it was made from */
    TArray<FVolume> Volumes;
    TSharedPtr<const FTerrainVolumeSet> VolumeSet;
    uint64 VolumeInputs = 0;

    /** Where modifiers changed since the last result */
    TArray<FFlatBox> StaleBoxes;

    /** What the last result was made from: the ground with what brushes made */
    FTerrainGround Last;

    /** The last result; null before the first */
    TSharedPtr<const FTerrainSculpt> Result;

    /** The height images that the modifiers read */
    TMap<FAssetId, TSharedPtr<const FGrayImage>> Images;

    /** How many samples around a tile its result depends on */
    int32 Margin = 1;

    /** The farthest that a sample was moved sideways, in centimeters */
    float Reach = 0.0f;

    /** How many tiles were worked out so far */
    int32 TileCount = 0;
};
