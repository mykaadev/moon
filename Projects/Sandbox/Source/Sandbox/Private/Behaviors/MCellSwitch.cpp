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
    if (Elapsed > AfterSeconds && GetEntity().Has<FStaticMeshComponent>())
    {
        GetEntity().Edit<FStaticMeshComponent>().Cell = Cell;
    }
}
