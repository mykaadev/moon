#include "Sandbox/Behaviors/BCellSwitchBehavior.h"

#include "World/Components/CStaticMeshComponent.h"
#include "World/Objects/MWorld.h"

void BCellSwitchBehavior::OnUpdate(float DeltaTime)
{
    // The cell switches on the update that passes AfterSeconds, and nothing happens after
    if (Elapsed > AfterSeconds)
    {
        return;
    }
    Elapsed += DeltaTime;
    if (Elapsed > AfterSeconds && GetEntity().HasComponent<CStaticMeshComponent>())
    {
        GetEntity().EditComponent<CStaticMeshComponent>().Cell = Cell;
    }
}
