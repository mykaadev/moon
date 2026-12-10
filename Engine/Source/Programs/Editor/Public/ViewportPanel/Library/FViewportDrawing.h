#pragma once

#include "CoreMinimal.h"
#include "Debug/DebugTypes.h"
#include "ViewportPanel/Data/FViewportData.h"

// What the viewport draws as the view sees it: the sprites, the drop preview, the grid, and
// the marks and texts over the picture. Positions on the picture are in UI pixels unless they
// say pixels
//
//     const TArray<FSpriteQuad> Quads = FViewportDrawing::GatherSprites(Data, Editor, FindTexture);
//     const FViewportOverlayView Overlay = FViewportDrawing::GetOverlay(Data, Editor, Accent, Faint, GridColor, Muted);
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
     * The grid's lines in LineColor and its axes: on Plane in perspective, on the view's own plane in the flat views;
     * the finer step fades as the eye rises
     */
    [[nodiscard]] static TArray<FDebugShape> GetGridLines(const FViewportData& Data, const struct FScenePlane& Plane, FColor LineColor);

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
     * What the current pane draws over its picture while editing, apart from the marks: the grid in GridColor, camera
     * frames and the selection's lines in the scene, with mesh bounds in Muted, the texts and the gizmo on the canvas
     */
    [[nodiscard]] static FViewportOverlayView GetOverlay(
        const FViewportData& Data, class MEditor& Editor, FColor Accent, FColor Faint, FColor GridColor, FColor Muted);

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

    /**
     * The finer grid's step for a view Height centimeters above its plane, and in OutFade how strongly it shows, from 1
     * at a power of ten to 0 at the next
     */
    [[nodiscard]] static float GetGridSpacing(float Height, float& OutFade);

    /**
     * Adds the grid lines a step of Spacing apart within Reach of Center, in the coordinates along AxisX and AxisY from
     * Origin, Thickness pixels wide; bSkipTenths leaves out every tenth line, which the next level draws
     */
    static void AddGridLevel(TArray<FDebugShape>& Lines, const FVector& Origin, const FVector& AxisX,
        const FVector& AxisY, FVector2 Center, FVector2 Reach, float Spacing, bool bSkipTenths, FColor Color,
        float Thickness);

    /** The color of the world axis nearest Direction, for the grid's lines through the origin */
    [[nodiscard]] static FColor GetAxisLineColor(const FVector& Direction);

    /** Adds the frames of the flat cameras on the plane, with each camera's name and the size it shows */
    static void AddCameraFrames(
        FViewportOverlayView& Overlay, const FViewportData& Data, class MEditor& Editor, FColor Accent, FColor Faint);

    /** Where Location shows on the canvas, in UI pixels */
    [[nodiscard]] static FCameraPoint ToCanvas(const FViewportData& Data, const FVector& Location);
};
