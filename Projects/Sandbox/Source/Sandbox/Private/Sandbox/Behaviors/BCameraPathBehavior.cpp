#include "Sandbox/Behaviors/BCameraPathBehavior.h"

#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

void BCameraPathBehavior::OnFixedUpdate(float FixedDeltaTime)
{
    if (GetEntity().HasComponent<CTransformComponent>())
    {
        GetEntity().EditComponent<CTransformComponent>().Local.Location += Velocity * FixedDeltaTime;
    }
}
