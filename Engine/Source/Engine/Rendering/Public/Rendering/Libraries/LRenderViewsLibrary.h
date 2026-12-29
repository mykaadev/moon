#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/RenderingTypes.h"

// The renderer's views: the modes and the debug overlays that show switches
class LRenderViewsLibrary final
{
public: // Functions
    LRenderViewsLibrary() = delete;

    /** Registers the renderer's modes and overlays in Registries */
    static void RegisterViews(class MRegistries& Registries);

    /** Adds Desc to the view modes of Registries; a BarOrder above 0 puts it on the bar */
    static void AddMode(class MRegistries& Registries, struct FRenderViewDesc Desc, int32 BarOrder = 0);

    /** Has View draw in Mode: its shader output and its colors */
    static void SetMode(const struct FRenderViewDesc& Mode, FSceneView& View);

    /** The legend Mode shows under its label: its ramp's colors and names */
    [[nodiscard]] static TArray<struct FDebugLegendEntry> GetLegend(const struct FRenderViewDesc& Mode);

    /** While Debug shows frozen culling, View culls by what Frozen saw */
    static void FreezeCulling(const class SDebugDrawSubsystem* Debug, const class MWorld& World, FVector2 ViewportSize,
        FSceneView& View, TOptional<FFrozenCulling>& Frozen);

    /** Draws the frustum of Frozen, if set, as lines over the scene that Renderer has started */
    static void DrawFrozenCulling(
        const TOptional<FFrozenCulling>& Frozen, const class MWorld& World, class MRenderer& Renderer);

    /** What Debug shows of the wind over the ground; nothing without one */
    [[nodiscard]] static FRenderWindView GetWindView(const class SDebugDrawSubsystem* Debug);

    /** Draws where Light is bright and where it ends with Renderer's depth-tested lines */
    static void DrawLightRange(class MRenderer& Renderer, const FRenderLight& Light);

    /** The same on Plane, for a light of a 2D scene */
    static void DrawFlatLightRange(class MRenderer& Renderer, const struct FScenePlane& Plane, const struct FRenderLight& Light);

    /** How far Light still gives Lux lux, in centimeters, with the shader's falloff; at most its range */
    [[nodiscard]] static float GetBrightRange(const FRenderLight& Light, float Lux);

    /** The illuminance that drawn ranges mark as bright, in lux */
    static constexpr float BrightLux = 10.0f;

    /** The six planes View's camera culls by, facing in, relative to its eye */
    [[nodiscard]] static TStaticArray<FPlane, 6> GetCullPlanes(const FSceneView& View, const FMatrix44& ViewProjection);

    /** True when a view in Mode holds the scene's light that the probe reads */
    [[nodiscard]] static bool HasSceneLight(ESceneViewMode Mode);

    /** True when a view in Mode adds up what is drawn over each pixel */
    [[nodiscard]] static bool HasLayers(ESceneViewMode Mode);

    /** What a view in Mode is cleared to: black where layers add up, otherwise Usual */
    [[nodiscard]] static FColor GetBackground(ESceneViewMode Mode, FColor Usual);

    /** The false-color ramp's color for Stop, in whole stops from middle gray */
    [[nodiscard]] static FColor GetFalseColor(int32 Stop);

    /** Probe in one line, such as "5730 nits  EV 15.5  +0.4 stops" */
    [[nodiscard]] static FString Describe(const FLightProbe& Probe);

    /** The color of a pixel that drew Layers layers in Complexity */
    [[nodiscard]] static FColor GetComplexityColor(int32 Layers);

    /** A color of its own for Value, at least a quarter bright in every channel */
    [[nodiscard]] static FColor GetHashColor(uint32 Value);

private:
    /** Draws a range's line: full where it is seen, faint where the scene hides it */
    static void DrawRangeLine(class MRenderer& Renderer, const FVector& From, const FVector& To, FColor Color, float Thickness);

    /** Draws a range's circle around Center of Radius in the plane of A and B, in Color and Thickness pixels */
    static void DrawCircle(class MRenderer& Renderer, const FVector& Center, const FVector& A, const FVector& B,
        float Radius, FColor Color, float Thickness);

    /** The false-color legend's label for Stop: its signed number, or "<" and ">" past the ramp's ends */
    [[nodiscard]] static FString GetStopLabel(int32 Stop);

public: // Variables
    /** The brightness probe's name, as the console's show and the setting debug.Show write it */
    static constexpr FStringView ProbeCategory = "probe";

    /** The magnified pixel's name, as the console's show and the setting debug.Show write it */
    static constexpr FStringView PixelCategory = "pixel";

    /** The light ranges overlay's name, as the console's show and the setting debug.Show write it */
    static constexpr FStringView RangesCategory = "lights";

    /** The frozen culling overlay's name, as the console's show and the setting debug.Show write it */
    static constexpr FStringView FreezeCategory = "culling.freeze";

    /** The names of the overlays of the wind over the ground, as the console's show and the setting debug.Show write them */
    static constexpr FStringView WindArrowsCategory = "wind.arrows";
    static constexpr FStringView WindGustsCategory = "wind.gusts";
    static constexpr FStringView WindPushesCategory = "wind.pushes";

    /** The colors of the wind's arrows, of what is pushed aside, and of the speed of the air: 125 centimeters per second, then twice
     * as fast for each color */
    static constexpr FColor WindColor = FColor::FromHex(0xF0F5FF);
    static constexpr FColor PushColor = FColor::FromHex(0x9B6BFF);
    static constexpr FColor WindSpeedColors[] = {FColor::FromHex(0x2F78DE), FColor::FromHex(0x2AB0C8), FColor::FromHex(0xE6D04A),
        FColor::FromHex(0xF08C2E), FColor::FromHex(0xE04848)};

    /** The color of the air that a wind source moves, in every overlay of the wind */
    static constexpr FColor WindSourceColor = FColor::FromHex(0xFFD23F);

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
