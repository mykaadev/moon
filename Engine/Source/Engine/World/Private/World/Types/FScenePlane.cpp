#include "World/Types/FScenePlane.h"

#include "World/Components/CSceneSettingsComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

FScenePlane FScenePlane::Of(MWorld& World)
{
    const CSceneSettingsComponent* const Scene = LSceneLibrary::FindSettings(World).FindComponent<CSceneSettingsComponent>();
    FScenePlane Result;
    if (Scene != nullptr)
    {
        Result.Plane = Scene->Plane;
        Result.bFlat = Scene->bFlat;
    }
    return Result;
}
