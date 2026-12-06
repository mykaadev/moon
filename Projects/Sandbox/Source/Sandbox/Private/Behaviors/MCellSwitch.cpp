#include "Behaviors/MCellSwitch.h"

#include "Components/Data/Components.h"
#include "World/MWorld.h"

void MCellSwitch::OnUpdate(float DeltaTime)
{
    if (bSwitched)
    {
        return;
    }
    Elapsed += DeltaTime;
    if (Elapsed >= AfterSeconds && GetEntity().Has<FStaticMeshComponent>())
    {
        GetEntity().Edit<FStaticMeshComponent>().Cell = Cell;
        bSwitched = true;
    }
}
