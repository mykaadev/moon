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
#include "Sounds/Data/FMoonMinerSoundState.h"

// Plays the sounds of a run from what changed in each step: the engine and the laser loop while
// they run; one ore, banked ore and a debris hit play once, and so does each bump that the
// physics reports between the ship and a rock or a wall
class MMoonMinerSounds final : public MBehaviour
{
public: // Functions
    /** A behaviour that follows State */
    explicit MMoonMinerSounds(FMoonMinerSoundState& InState);

    /** Starts and stops the loops, and plays what happened in the step */
    void OnFixedUpdate(MWorld& World, float) override;

private:
    /** Starts the loop Sound in Handle when bOn, and stops it when not */
    void SetLoop(FSoundHandle& Handle, const TSharedPtr<MSound>& Sound, bool bOn, float Volume) const;

private: // Variables
    /** What the sounds follow */
    FMoonMinerSoundState& State;
};
