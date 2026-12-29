#include "World/Debug/Registries/MDebugCategoryRegistry.h"

void MDebugCategoryRegistry::RegisterPhysics()
{
    FDebugCategory StaticColliders(FName::FromRuntime(Colliders), "Static Colliders", "Physics", FColor::FromHex(0x3DDC84));
    StaticColliders.bCollision = true;
    Register(MoveTemp(StaticColliders));

    FDebugCategory MovingBodies(FName::FromRuntime(Bodies), "Moving Bodies", "Physics", FColor::FromHex(0x4D9BFF));
    MovingBodies.bCollision = true;
    Register(MoveTemp(MovingBodies));

    FDebugCategory TriggerVolumes(FName::FromRuntime(Triggers), "Triggers", "Physics", FColor::FromHex(0xFF9F1C));
    TriggerVolumes.bCollision = true;
    Register(MoveTemp(TriggerVolumes));

    Register(FDebugCategory(FName::FromRuntime(Contacts), "Contacts", "Physics", FColor::FromHex(0xFF5A5F)));
    Register(FDebugCategory(FName::FromRuntime(Velocities), "Velocities", "Physics", FColor::FromHex(0xC77DFF)));
}
