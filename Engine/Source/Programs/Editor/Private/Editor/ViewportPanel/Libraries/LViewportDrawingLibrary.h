#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/ViewportPanel/Types/FViewportData.h"
#include "Rendering/Types/RenderingTypes.h"
#include "World/Debug/Types/DebugTypes.h"

// What the viewport draws as the view sees it: sprites, drop preview, grid, marks and texts
class LViewportDrawingLibrary final
{
public: // Functions
    LViewportDrawingLibrary() = delete;

    /** The sprites of the shown world as the view sees them, sorted for drawing */
    [[nodiscard]] static TArray<FSpriteQuad> GatherSprites(
        FViewportData& Data, class MEditor& Editor, const TFunction<const class ATextureAsset*(FAssetId)>& Find);

    /** The drop preview's sprites, faded and sorted for drawing; empty when none */
    [[nodiscard]] static TArray<FSpriteQuad> GatherDropPreview(
        FViewportData& Data, class MEditor& Editor, const TFunction<const class ATextureAsset*(FAssetId)>& Find);

    /** The grid of World as the current pane sees it, with lines in Color */
    [[nodiscard]] static FRenderGrid MakeGrid(const FViewportData& Data, class MWorld& World, FColor Color);

    /** The picture's background: the scene's color, or Base */
    [[nodiscard]] static FColor GetBackground(class MEditor& Editor, FColor Base);

    /** The marks every pane draws, such as badges, dots, the prefab's pivot and sprite bounds */
    [[nodiscard]] static FViewportOverlayView GetMarks(const FViewportData& Data, class MEditor& Editor, FColor Accent, FColor Faint);

    /** What the current pane draws over its picture while editing, apart from the marks */
    [[nodiscard]] static FViewportOverlayView GetOverlay(const FViewportData& Data, class MEditor& Editor, FColor Accent, FColor Faint, FColor Muted);

private:
    /** The sprites of World on the shown world's plane, sorted for drawing */
    [[nodiscard]] static TArray<FSpriteQuad> GatherWorldSprites(FViewportData& Data, class MEditor& Editor, class MWorld& World, bool bEditWorld, const TFunction<const class ATextureAsset*(FAssetId)>& Find);

    /** The four corners on Plane of a sprite with Shape on an entity at Transform */
    [[nodiscard]] static TStaticArray<FVector2, 4> GetSpriteCorners(const struct FScenePlane& Plane, const struct FSpriteShape& Shape, const struct CTransformComponent& Transform);

    /** The color of the world axis nearest Direction, for the grid's lines through the origin */
    [[nodiscard]] static FColor GetAxisLineColor(const FVector& Direction);

    /** Adds the frames of the flat cameras on the plane, with each camera's name and the size it shows */
    static void AddCameraFrames(FViewportOverlayView& Overlay, const FViewportData& Data, class MEditor& Editor, FColor Accent, FColor Faint);

    /** Adds to Lines a closed line through Corners, Thickness pixels wide */
    static void AddFrame(TArray<FDebugShape>& Lines, TArrayView<const FVector> Corners, FColor Color, float Thickness, bool bOnTop);

    /** Where Location shows on the canvas, in UI pixels */
    [[nodiscard]] static FCameraPoint ToCanvas(const FViewportData& Data, const FVector& Location);
};
