#pragma once

#include "Core/CoreMinimal.h"
#include "TerrainEditor/TerrainPieces/Types/FTerrainPieceDesc.h"

// Puts pieces on terrains, and helps to fill them
class LTerrainPiecesLibrary final
{
public: // Functions
    LTerrainPiecesLibrary() = delete;

    /** Puts a new entity of the piece Desc at Spot, under its terrain, as one step to undo, and selects it. One with a
     * spline gets its first point there, and the viewport draws the others */
    static TResult<FEntity> Place(class IEditorContext& Editor, const FTerrainPieceDesc& Desc, const FTerrainSpot& Spot);

    /** The number, from 1, of the first surface of Terrain whose name holds one of Names; 0 for none */
    [[nodiscard]] static int32 FindSurface(FEntity Terrain, TArrayView<const FStringView> Names);

    /** The ground of Terrain as its world shows it; null before it is made */
    [[nodiscard]] static TSharedPtr<const struct FTerrainGround> FindGround(FEntity Terrain);

    /** The terrain that Entity is, or whose ground it is a part of; invalid when neither */
    [[nodiscard]] static FEntity FindTerrain(FEntity Entity);

    /** The place of Terrain at Point, seen from above in its space; unset without ground */
    [[nodiscard]] static TOptional<FTerrainSpot> FindSpot(FEntity Terrain, FVector2 Point);

    /** Adds the modifiers under Terrain to Out, in the order they work, also those that are switched off */
    static void GatherModifiers(FEntity Terrain, TArray<FEntity>& Out);

    /** The same for the caves, tunnels and arches */
    static void GatherVolumes(FEntity Terrain, TArray<FEntity>& Out);

    /** The Order of the modifier or volume Entity, to read or to change; null when it is neither */
    [[nodiscard]] static const int32* FindOrder(FEntity Entity);
    [[nodiscard]] static int32* FindOrderToEdit(FEntity Entity);

    /** Adds lines around what Entity changes, when it is a modifier or a volume of a terrain */
    static void AddOutlines(FEntity Entity, FColor Color, TArray<struct FDebugShape>& Out);

    /** Adds the pieces that change the shape of the ground */
    static void RegisterPieces(class MTerrainPieceRegistry& Pieces);
};
