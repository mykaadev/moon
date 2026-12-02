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
#include "Tweens/MTweens.h"
#include "World/Library/FTopDownPlane.h"
#include "Game/GameTypes.h"

// What the look of the world depends on. The game writes it; its look behaviour reads it
struct FMoonMinerLookState final
{
    /** The run whose entities the look follows */
    const MMiningRun* Run = nullptr;

    /** The camera's entity */
    MEntity Camera{};

    /** The ship's flame, a child of the ship */
    MEntity Flame{};

    /** The ship's look: an instance of the Ship prefab under the ship, with the flame inside it */
    MEntity ShipLook{};

    /** True while the camera follows the ship; false keeps it on the base */
    bool bFollowShip = false;

    /** True while the ship shows */
    bool bShowShip = false;

    /** True while the flame may burn */
    bool bShowFlame = false;

    /** How much of the world fits on the short side of the screen, in centimeters */
    float ViewSize = 3200.0f;

    /** The view size times this, by the ship's speed, while the camera follows the ship */
    FCurve SpeedZoom{};

    /** True when the camera must jump to its place instead of gliding there */
    bool bCameraJump = true;

    /** The banked ore and the hit flash the look last saw, to notice a bank and a hit */
    int32 SeenBankedOre = 0;
    float SeenHitFlash = 0.0f;

    /** The base's pulse when ore is banked, and the base's size at rest */
    FTweenHandle BasePulse{};
    FVector2 BaseRestSize{};

    /** Seconds since the game started, for flickering and turning */
    float ElapsedTime = 0.0f;
};
