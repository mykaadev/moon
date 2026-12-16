#pragma once

#include "Application/MGame.h"
#include "CoreMinimal.h"
#include "Input/InputTypes.h"

// Playground: find the coins of the valley, then step on the pad in the middle. The level and its parts do the
// work; this class draws the HUD, quits, and starts the next round
class MPlaygroundGame final : public MGame
{
public: // Functions
    /** Constructor */
    MPlaygroundGame();

    /** Destructor */
    ~MPlaygroundGame() override;

    //~ Begin MApplicationClient
    void OnStart(class MApplication& Application) override;
    void OnUpdate(class MApplication& Application, float DeltaTime) override;
    void OnDrawUI(const class SUICanvas& Canvas, const TOptional<struct FCameraView>& View) override;
    //~ End MApplicationClient

private: // Functions
    /** Finds the actions and loads the HUD */
    [[nodiscard]] TResult<void> SetUp(class MApplication& Application);

    /** Starts the valley again, as it is in the scene */
    void Restart(class MApplication& Application);

private: // Variables
    /** The program, which owns the world */
    class MApplication* App = nullptr;

    /** The HUD, once it is loaded */
    TUniquePtr<class MWidgetScreen> Hud;

    /** Leaves the game */
    FInputActionId QuitAction;

    /** Starts the next round after the finish */
    FInputActionId RestartAction;
};
