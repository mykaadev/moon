#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Hud/Data/FOutpostHudState.h"

// Outpost's HUD: the speed, the distance to the base, the cargo and the clock from its widget
// file, and a compass strip and a marker over the hangar bay that it draws itself, as a widget
// file cannot turn with the view
//
//     TResult<TUniquePtr<SOutpostHud>> Hud = SOutpostHud::Load(Application.GetAssets(), Application.GetUI(), Settings.Hud);
//     Hud.GetValue()->Draw(Painter, State, Application.GetInput());
class SOutpostHud final
{
public: // Functions
    /** The HUD of the .widget asset Hud. Fails when the screen cannot be read */
    [[nodiscard]] static TResult<TUniquePtr<SOutpostHud>> Load(class MAssetManager& Assets, class MUIContext& UI, FAssetId Hud);

    /** Destructor */
    ~SOutpostHud();

    SOutpostHud(const SOutpostHud&) = delete;
    SOutpostHud& operator=(const SOutpostHud&) = delete;

    /** Draws the HUD of State over the picture, with Input's keys in the hints */
    void Draw(class SUIPainter& Painter, const FOutpostHudState& State, const class MInput& Input);

private:
    /** Constructor */
    explicit SOutpostHud(TUniquePtr<class MWidgetScreen> InScreen);

    /** Draws the compass strip at the top: the heading's ticks and letters, and the base and the bay as marks */
    void DrawCompass(class SUIPainter& Painter, const FOutpostHudState& State) const;

    /** Draws a mark on the compass at Bearing, in Color, with Label under it, a line lower with bLowerLabel; Slot sets it apart from the others at the strip's edge */
    void DrawCompassMark(class SUIPainter& Painter, float Heading, float Bearing, int32 Slot, bool bLowerLabel, FStringView Label, FColor Color) const;

    /** Draws the marker over the hangar bay, with its distance */
    void DrawBayMarker(class SUIPainter& Painter, const FOutpostHudState& State) const;

    /** Draws Text in the style Style, centered on Center */
    void DrawCenteredText(class SUIPainter& Painter, FStringView Style, FVector2 Center, FStringView Text, FColor Color) const;

    /** The color that the HUD's style names Color.<Name> */
    [[nodiscard]] FColor GetColor(FStringView Name) const;

    /** The picture's points for each unit of the HUD */
    [[nodiscard]] float GetScale(const class SUIPainter& Painter) const;

private: // Variables
    /** The screen of the widget file */
    TUniquePtr<class MWidgetScreen> Screen;

    /** The width of the compass strip, in units of the HUD */
    static constexpr float CompassWidth = 520.0f;

    /** The height of the compass strip, in units of the HUD */
    static constexpr float CompassHeight = 30.0f;

    /** The gap above the compass strip, in units of the HUD */
    static constexpr float CompassTop = 16.0f;

    /** The degrees of heading the compass strip shows across */
    static constexpr float CompassSpan = 150.0f;

    /** The size of a mark on the compass, in units of the HUD */
    static constexpr float MarkSize = 10.0f;

    /** Marks closer than this, in degrees, put their labels on separate lines */
    static constexpr float LabelGap = 12.0f;

    /** The size of the marker over the hangar bay, in units of the HUD */
    static constexpr float BayMarkerSize = 14.0f;
};
