#include "World/FScenePlane.h"

#include "Components/Data/Components.h"
#include "Scenes/Library/FScene.h"
#include "World/MWorld.h"

FScenePlane FScenePlane::Of(MWorld& World)
{
    const MEntity Settings = FScene::FindSettings(World);
    const FSceneSettingsComponent* const Scene = Settings.IsValid() ? Settings.Find<FSceneSettingsComponent>() : nullptr;
    return {.Plane = Scene != nullptr ? Scene->Plane : EScenePlane::TopDown};
}
