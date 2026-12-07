#include "World/FScenePlane.h"

#include "Components/Data/Components.h"
#include "Scenes/Library/FScene.h"
#include "World/MWorld.h"

FScenePlane FScenePlane::Of(MWorld& World)
{
    const FSceneSettingsComponent* const Scene = FScene::FindSettings(World).Find<FSceneSettingsComponent>();
    return {.Plane = Scene != nullptr ? Scene->Plane : EScenePlane::TopDown};
}
