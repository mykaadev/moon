#pragma once

#include "CoreMinimal.h"
#include "Hud/Data/FMoonMinerHudState.h"
#include "Rendering/FCameraView.h"

// Moon Miner's screens: the HUD of a run, with an arrow at the screen edge to the base, the title
// screen and the game-over screen, each from its widget file
//
//     TResult<TUniquePtr<SMoonMinerHud>> Hud = SMoonMinerHud::Load(Application, View, Content.Arrow);
//     Hud.GetValue()->Draw(Canvas, State, Application.GetSubsystem<MInput>(), CameraView);
class SMoonMinerHud final
{
public: // Variables
    /** Below this fraction of its oxygen, the ship's oxygen shows as low */
    static constexpr float LowOxygenFraction = 0.25f;

public: // Functions
    /** The screens that View names, with Arrow pointing to the base. Fails when a screen cannot be read */
    [[nodiscard]] static TResult<TUniquePtr<SMoonMinerHud>> Load(class MApplication& Application,
        const struct FMoonMinerViewComponent& View,
        TSharedPtr<class MTexture> Arrow);

    /** Destructor */
    ~SMoonMinerHud();

    SMoonMinerHud(const SMoonMinerHud&) = delete;
    SMoonMinerHud& operator=(const SMoonMinerHud&) = delete;

    /** Draws the screen of State, with Input's keys on the title, and the arrow to the base as CameraView sees it */
    void Draw(const class SUICanvas& Canvas, const FMoonMinerHudState& State, const class MInput& Input,
        const TOptional<FCameraView>& CameraView) const;

    /** The menu of the title or the game-over screen, by Screen */
    [[nodiscard]] class MWidgetScreen& GetMenu(EMoonMinerState Screen) const;

    /** The color that the HUD's style names Color.<Name> */
    [[nodiscard]] FColor GetColor(FStringView Name) const;

private:
    /** Constructor */
    SMoonMinerHud();

    /** Draws the oxygen, the ore, the score, the time and the arrow to the base */
    void DrawRun(const class SUICanvas& Canvas, const FMoonMinerHudState& State,
        const TOptional<FCameraView>& CameraView) const;

    /** Adds the HUD's message at the bottom, by what the ship does, to Bindings */
    void AddMessage(struct FWidgetBindings& Bindings, const FMoonMinerHudState& State) const;

    /** Draws an arrow at the screen edge that points to the base, while CameraView shows the base off screen */
    void DrawBaseArrow(const class SUICanvas& Canvas, const FMoonMinerHudState& State,
        const TOptional<FCameraView>& CameraView) const;

    /** Draws the result of the run and the menu */
    void DrawGameOver(const class SUICanvas& Canvas, const FMoonMinerHudState& State) const;

private: // Variables
    /** Size of the arrow to the base, in units of the HUD */
    static constexpr float ArrowSize = 44.0f;

    /** Distance from the arrow to the screen edge, in units of the HUD */
    static constexpr float ArrowInset = 40.0f;

    /** Distance from the arrow to its label, in units of the HUD */
    static constexpr float ArrowLabelGap = 46.0f;

    /** The run's HUD */
    TUniquePtr<class MWidgetScreen> Run;

    /** The title screen, with its menu */
    TUniquePtr<class MWidgetScreen> Title;

    /** The end of a run, with its menu */
    TUniquePtr<class MWidgetScreen> GameOver;

    /** The arrow to the base, pointing right */
    TSharedPtr<class MTexture> Arrow;
};
