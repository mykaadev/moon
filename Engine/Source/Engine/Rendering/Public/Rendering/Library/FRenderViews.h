#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"

// The renderer's views, which the console's show and the editor's view menu switch: the modes,
// each a whole way of drawing the scene, and the overlays drawn over it as debug categories. A
// view owner reads the mode that is on and hands it to its scene view:
//
//     show exposure      each pixel colored by its stops from middle gray
//     show complexity    each pixel colored by the layers of surface it drew
//     show cascades      each pixel colored by the shadow cascade that holds it
//     show probe         the light under the mouse, in nits and EV
//     show lights        a ball around each point light's reach, the cones of each spot light
//     show shadow.volumes  where each shadow cascade drawn every frame looks for casters
//     show culling.freeze  culling kept where the eye was, its frustum drawn, while the eye moves on
//     show parts         a box around each mesh part: drawn, missing from its mesh, or drawn by no entity
//     show textures      the textures in GPU memory, largest first, with format, size and memory
//     show lit           back to the lit scene
//
//     FRenderViews::SetMode(Registries.GetRegistry<MRenderViews>().FindMode(Debug->GetMode()), Frame.Scene);
//     FRenderViews::FreezeCulling(Debug, World, Size, Frame.Scene, Frozen);
class FRenderViews final
{
public: // Functions
    FRenderViews() = delete;

    /** Registers the renderer's modes and overlays in Registries */
    static void RegisterViews(class MRegistries& Registries);

    /**
     * Adds Desc to the view modes of Registries, and its debug category with its legend, so show switches it. A
     * BarOrder above 0 puts it on the editor viewport's bar, from 1 at the left. Checks that each of its labels has a
     * color in its ramp
     */
    static void AddMode(class MRegistries& Registries, struct FRenderViewDesc Desc, int32 BarOrder = 0);

    /** Has View draw in Mode: its shader output and its colors */
    static void SetMode(const struct FRenderViewDesc& Mode, FSceneView& View);

    /** The legend Mode shows under its label: its ramp's colors and names, or the stops or layer counts it builds */
    [[nodiscard]] static TArray<struct FDebugLegendEntry> GetLegend(const struct FRenderViewDesc& Mode);

    /**
     * While Debug shows frozen culling, View culls by what Frozen saw; the first frozen frame in World fills Frozen
     * from View, seen over ViewportSize pixels. Otherwise Frozen is emptied
     */
    static void FreezeCulling(const class MDebugDraw* Debug, const class MWorld& World, FVector2 ViewportSize,
        FSceneView& View, TOptional<FFrozenCulling>& Frozen);

    /** Draws the frustum of Frozen, if set, as lines over the scene that Renderer has started */
    static void DrawFrozenCulling(
        const TOptional<FFrozenCulling>& Frozen, const class MWorld& World, class MRenderer& Renderer);

    /**
     * Draws where Light reaches with Renderer's depth-tested lines: three circles of a ball for a point light; for a
     * spot light, its outer cone out to its range and the rim of its inner cone
     */
    static void DrawLightRange(class MRenderer& Renderer, const FRenderLight& Light);

    /**
     * The planes the camera of View culls by, facing in, relative to its eye: those of ViewProjection, or with frozen
     * culling the frozen ones moved by CullEyeOffset
     */
    [[nodiscard]] static TStaticArray<FPlane, 6> GetCullPlanes(const FSceneView& View, const FMatrix44& ViewProjection);

    /** The colors of the shadow cascades, from the nearest, as the cascade view and the cascade volumes draw them */
    [[nodiscard]] static TArrayView<const FColor> GetCascadeColors();

    /**
     * True when a view in Mode holds the scene's light, which the brightness probe reads: the lit scene, the light
     * alone and the exposure false color
     */
    [[nodiscard]] static bool HasSceneLight(ESceneViewMode Mode);

    /** What a view in Mode is cleared to: black in Complexity, where layers add up from nothing, otherwise Usual */
    [[nodiscard]] static FColor GetBackground(ESceneViewMode Mode, FColor Usual);

    /**
     * The false-color ramp's color for Stop, whole stops from middle gray; below LowestStop and above HighestStop it
     * gives the ramp's end colors
     */
    [[nodiscard]] static FColor GetFalseColor(int32 Stop);

    /** Probe in one line, such as "5730 nits  EV 15.5  +0.4 stops" */
    [[nodiscard]] static FString Describe(const FLightProbe& Probe);

    /**
     * The color of a pixel that drew Layers layers of surface in Complexity: each layer's color added, each channel
     * stopping at full
     */
    [[nodiscard]] static FColor GetComplexityColor(int32 Layers);

    /**
     * A color of its own for Value, every channel at least a quarter bright, as the Draws and Instances views color
     * draws and meshes
     */
    [[nodiscard]] static FColor GetHashColor(uint32 Value);

private:
    /**
     * Draws with Renderer's depth-tested lines the circle around Center of Radius, in the plane of A and B, square unit
     * vectors
     */
    static void DrawCircle(
        class MRenderer& Renderer, const FVector& Center, const FVector& A, const FVector& B, float Radius);

    /** The false-color legend's label for Stop: its signed number, or "<" and ">" past the ramp's ends */
    [[nodiscard]] static FString GetStopLabel(int32 Stop);

public: // Variables
    /** The brightness probe's name, as the console's show and the setting debug.Show write it */
    static constexpr FStringView ProbeCategory = "probe";

    /** The light ranges overlay's name, as the console's show and the setting debug.Show write it */
    static constexpr FStringView RangesCategory = "lights";

    /** The cascade volumes overlay's name, as the console's show and the setting debug.Show write it */
    static constexpr FStringView VolumesCategory = "shadow.volumes";

    /** The frozen culling overlay's name, as the console's show and the setting debug.Show write it */
    static constexpr FStringView FreezeCategory = "culling.freeze";

    /** The mesh parts overlay's name, as the console's show and the setting debug.Show write it */
    static constexpr FStringView PartsCategory = "parts";

    /** The textures overlay's name, as the console's show and the setting debug.Show write it */
    static constexpr FStringView TexturesCategory = "textures";

    /** The mesh parts overlay's color for a part name its mesh does not have, around the whole mesh */
    static constexpr FColor MissingPartColor = FColor(230, 72, 72, 255);

    /** The mesh parts overlay's color for a part that no entity under its body draws, where it rests */
    static constexpr FColor UndrawnPartColor = FColor(240, 160, 60, 255);

    /** The lit mode's name, the first mode and the one on until another is chosen */
    static constexpr FStringView LitMode = "lit";

    /** The wireframe mode's name, as the console's show and the editor's view bar use it */
    static constexpr FStringView WireframeMode = "wireframe";

    /** The darkest whole stop the ramp tells apart; everything darker has the ramp's first color */
    static constexpr int32 LowestStop = -5;

    /** The brightest whole stop the ramp tells apart; everything brighter has the ramp's last color */
    static constexpr int32 HighestStop = 5;
};
