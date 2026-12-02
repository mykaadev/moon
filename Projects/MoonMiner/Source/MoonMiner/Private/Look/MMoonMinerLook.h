#pragma once

#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "Audio/MAudio.h"
#include "Audio/MSound.h"
#include "Autopilot/Library/FMiningAutopilot.h"
#include "Components/Data/Components.h"
#include "Console/MConsole.h"
#include "Content/Library/FMoonMinerContents.h"
#include "CoreMinimal.h"
#include "Debug/MDebugDraw.h"
#include "Input/MInput.h"
#include "Physics2D/MPhysics2D.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rendering/MFont.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "Run/MMiningRun.h"
#include "Scenes/Library/FScene.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "World/Library/FTopDownPlane.h"
#include "Look/Data/FMoonMinerLookState.h"
#include "Look/Components/LookComponents.h"

// Keeps the look of the world in step with the run: the camera follows the ship, the crystals
// shrink as rocks lose ore, the flame burns (a flipbook) while the engine fires, the base turns and pulses
// when ore is banked, and the ship springs back from a hit. The rules never read what it writes
class MMoonMinerLook final : public MBehaviour
{
public: // Variables
    /** The debug drawing category of the mining range */
    static constexpr FStringView MiningRangeCategory = "mining.range";

public: // Functions
    /** A behaviour that follows Look */
    explicit MMoonMinerLook(FMoonMinerLookState& InLook);

    /** Moves the camera, shows the ship and the flame, and sizes the crystals, after each step of the rules */
    void OnFixedUpdate(MWorld& World, float) override;

    /** Places the flame behind the engine and turns the base, each frame */
    void OnUpdate(MWorld&, float) override;

public: // Variables
    /** Size of the flame sprite, in centimeters */
    static constexpr float FlameSpriteSize = 70.0f;

    /** Distance from the ship's center to its engine, in centimeters */
    static constexpr float EngineOffset = 40.0f;

private:
    /** Starts the tweens of a bank and a hit, when the run had one since the last step */
    void PlayJuice(class MTweens& Tweens, const struct FMiningRunComponent& RunState);

private: // Variables
    /** What the look follows */
    FMoonMinerLookState& Look;
};
