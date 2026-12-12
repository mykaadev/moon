#include "Behaviors/MCellSwitch.h"

#include "Components/Data/Components.h"
#include "World/MWorld.h"

void MCellSwitch::OnUpdate(float DeltaTime)
{
    // The cell switches on the update that passes AfterSeconds, and nothing happens after
    if (Elapsed > AfterSeconds)
    {
        return;
    }
    Elapsed += DeltaTime;
    if (Elapsed > AfterSeconds && GetEntity().HasComponent<FStaticMeshComponent>())
    {
        GetEntity().EditComponent<FStaticMeshComponent>().Cell = Cell;
    }
}
