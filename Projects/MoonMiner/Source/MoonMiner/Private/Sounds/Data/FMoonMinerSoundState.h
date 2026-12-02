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

// What the sounds of a run depend on. The game writes it; its sound behaviour reads it
struct FMoonMinerSoundState final
{
    /** Plays the sounds */
    MAudio* Audio = nullptr;

    /** The sounds */
    const FMoonMinerContent* Content = nullptr;

    /** The run whose sounds play */
    const MMiningRun* Run = nullptr;

    /** True while a run is played; the title screen's run is silent */
    bool bEnabled = false;

    /** The engine's loop and the laser's loop, while they play */
    FSoundHandle Engine{};
    FSoundHandle Laser{};

    /** What the run had at the last step, to hear what changed */
    int32 CarriedOre = 0;
    int32 BankedOre = 0;
    float HitFlashTime = 0.0f;
};
