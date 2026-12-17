#include "Behaviors/MCameraPath.h"

#include "Components/Data/Components.h"
#include "World/MWorld.h"

void MCameraPath::OnFixedUpdate(float FixedDeltaTime)
{
    if (GetEntity().HasComponent<FTransformComponent>())
    {
        GetEntity().EditComponent<FTransformComponent>().Local.Location += Velocity * FixedDeltaTime;
    }
}
