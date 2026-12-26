#pragma once

#include "Application/Objects/MGame.h"
#include "Core/CoreMinimal.h"
#include "Input/Types/InputTypes.h"

// Playground: find the valley's coins, then step on the pad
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
    void OnDrawUI(const class WUICanvasWidget& Canvas, const TOptional<struct FCameraView>& View) override;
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
