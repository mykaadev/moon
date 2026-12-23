#pragma once

#include "CoreMinimal.h"
#include "Panels/Data/FToolViewInput.h"
#include "TerrainPanel/Data/FTerrainPanelData.h"

// Sculpts the terrains of the open scene with the panel's brush, one undo step for each stroke
class FTerrainStrokes final
{
public: // Functions
    FTerrainStrokes() = delete;

    /** Moves the brush to where Input points and works it while the button is down; true when it takes the button */
    static bool HandleInput(FTerrainPanelData& Data, class MEditorContext& Editor, const FToolViewInput& Input);

    /** Starts a stroke at Spot. Fails without changing anything when its terrain has no ground or no file */
    static TResult<void> Begin(FTerrainPanelData& Data, class MEditorContext& Editor, const FTerrainSpot& Spot);

    /** Works Brush from where the stroke was to Point for Time seconds */
    static void Continue(
        FTerrainPanelData& Data, class MEditorContext& Editor, const FTerrainBrush& Brush, const FVector& Point, float Time);

    /** Ends the stroke: writes the sculpt to its file, and keeps one undo step */
    static void End(FTerrainPanelData& Data, class MEditorContext& Editor);

    /** Takes the stroke going on back, as if it never began */
    static void Cancel(FTerrainPanelData& Data, class MEditorContext& Editor);

    /** The nearest ground on the sight line of Input, on the selected terrain when one is selected; unset for none */
    [[nodiscard]] static TOptional<FTerrainSpot> FindSpot(class MEditorContext& Editor, const FToolViewInput& Input);

    /** The ring of Data's brush on the ground, and the dot in its middle */
    static void AddShapes(const FTerrainPanelData& Data, FColor Color, TArray<struct FDebugShape>& Out);

    /** Where the sight line of Input meets the ground of a terrain that Hit is on, without what Entity does to it */
    [[nodiscard]] static TOptional<FVector> FindGroundPlace(
        MEntity Entity, const FToolViewHit& Hit, const FToolViewInput& Input);

    /** True while the terrain tool has the left button in the viewport */
    [[nodiscard]] static bool IsOn(const class MEditorContext& Editor);

    /** Gives the left button to the terrain tool, or back to the selection */
    static void SetOn(FTerrainPanelData& Data, class MEditorContext& Editor, bool bOn);

    /** The sculpts of the session */
    [[nodiscard]] static class MTerrainSculpts& GetSculpts(const class MEditorContext& Editor);

private: // Functions
    /** Waits for the click that places Data's piece */
    static void HandlePlacing(FTerrainPanelData& Data, class MEditorContext& Editor, const FToolViewInput& Input, bool bPressed);

    /** Point on the ground that shows, as the place on the ground that brushes made, which modifiers hide */
    [[nodiscard]] static FVector ToSculpted(const FTerrainStroke& Stroke, const FVector& Point);

    /** Makes a sculpt asset for Terrain, or takes its empty one, and names it in the component, inside the open transaction */
    [[nodiscard]] static TResult<void> MakeAsset(class MEditorContext& Editor, MEntity Terrain);
};
