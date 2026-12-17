#pragma once

#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"
#include "Rendering/RenderingTypes.h"
#include "ViewportPanel/Data/FViewportData.h"

// What the viewport draws as the view sees it: the sprites, the drop preview, the grid, and
// the marks and texts over the picture. Positions on the picture are in UI pixels unless they
// say pixels
//
//     const TArray<FSpriteQuad> Quads = FViewportDrawing::GatherSprites(Data, Editor, FindTexture);
//     const FViewportOverlayView Overlay = FViewportDrawing::GetOverlay(Data, Editor, Accent, Faint, Muted);
class FViewportDrawing final
{
public: // Functions
    FViewportDrawing() = delete;

    /**
     * The sprites of the shown world as the view sees them, sorted for drawing; Find gives a sprite's texture, and when
     * empty they have none
     */
    [[nodiscard]] static TArray<FSpriteQuad> GatherSprites(
        FViewportData& Data, class MEditor& Editor, const TFunction<const class MTexture*(FAssetId)>& Find);

    /** The drop preview's sprites, faded, sorted for drawing, as every pane shows them; empty when there is none */
    [[nodiscard]] static TArray<FSpriteQuad> GatherDropPreview(
        FViewportData& Data, class MEditor& Editor, const TFunction<const class MTexture*(FAssetId)>& Find);

    /**
     * The grid of World as the current pane sees it, with lines in Color: on the scene's plane in perspective, behind
     * everything on the view's own plane in the flat views
     */
    [[nodiscard]] static FRenderGrid MakeGrid(const FViewportData& Data, class MWorld& World, FColor Color);

    /** The picture's background: the scene's color, or Base */
    [[nodiscard]] static FColor GetBackground(class MEditor& Editor, FColor Base);

    /** The marker of the selection while the game plays through a flat camera: its place, and its radius in the world */
    [[nodiscard]] static bool GetPlaySelection(const FViewportData& Data, class MEditor& Editor, FVector2& OutPlace, float& OutRadius);

    /**
     * The marks every pane draws, the same in each: a badge on every light and camera and a dot on what shows nothing
     * else, in Faint or Accent when selected, the prefab's pivot, and the selected sprites' bounds in Accent
     */
    [[nodiscard]] static FViewportOverlayView GetMarks(const FViewportData& Data, class MEditor& Editor, FColor Accent, FColor Faint);

    /**
     * What the current pane draws over its picture while editing, apart from the marks: camera frames and
     * the selection's lines in the scene, with mesh bounds in Muted, the texts and the gizmo on the canvas
     */
    [[nodiscard]] static FViewportOverlayView GetOverlay(
        const FViewportData& Data, class MEditor& Editor, FColor Accent, FColor Faint, FColor Muted);

    /** What the picture says while the game plays */
    [[nodiscard]] static FPlayOverlayView GetPlayOverlay(const FViewportData& Data, class MEditor& Editor);

private:
    /** The line that says how the game plays: ejected, paused, a prefab simulated or the game played */
    [[nodiscard]] static FStringView GetBanner(class MEditor& Editor);

    /** The sprites of World on the shown world's plane as the view sees them, sorted for drawing; bEditWorld skips what the editor hides */
    [[nodiscard]] static TArray<FSpriteQuad> GatherWorldSprites(FViewportData& Data, class MEditor& Editor,
        class MWorld& World, bool bEditWorld, const TFunction<const class MTexture*(FAssetId)>& Find);

    /** The four corners of Sprite on Plane, the texture's width along the entity's forward axis */
    [[nodiscard]] static TStaticArray<FVector2, 4> GetSpriteCorners(const struct FScenePlane& Plane,
        const struct FSpriteComponent& Sprite, const struct FTransformComponent& Transform);

    /** The color of the world axis nearest Direction, for the grid's lines through the origin */
    [[nodiscard]] static FColor GetAxisLineColor(const FVector& Direction);

    /** Adds the frames of the flat cameras on the plane, with each camera's name and the size it shows */
    static void AddCameraFrames(
        FViewportOverlayView& Overlay, const FViewportData& Data, class MEditor& Editor, FColor Accent, FColor Faint);

    /**
     * Adds to Lines a closed line through Corners, Thickness pixels wide, which shows through the scene's surfaces when
     * bOnTop
     */
    static void AddFrame(
        TArray<FDebugShape>& Lines, TArrayView<const FVector> Corners, FColor Color, float Thickness, bool bOnTop);

    /** Where Location shows on the canvas, in UI pixels */
    [[nodiscard]] static FCameraPoint ToCanvas(const FViewportData& Data, const FVector& Location);
};
