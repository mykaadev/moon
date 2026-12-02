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

// The best score of the session. It lives in the session, not in a world, so it lasts through
// every run and, in the editor, from one Play to the next
class MMoonMinerRecords final : public MSubsystem
{
public: // Functions
    /** Keeps Score when it beats the best so far */
    void AddScore(int32 Score) { BestScore = FMath::Max(BestScore, Score); }

    /** The best score so far */
    [[nodiscard]] int32 GetBestScore() const { return BestScore; }

private: // Variables
    /** The best score so far */
    int32 BestScore = 0;
};
