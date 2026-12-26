#include "World/Debug/Registries/MDebugCategoryRegistry.h"

void MDebugCategoryRegistry::RegisterPhysics()
{
    FDebugCategory StaticColliders(FName::FromRuntime(Colliders), "Static Colliders", "Physics", FColor::FromHex(0x7DCB9A));
    StaticColliders.bCollision = true;
    Register(MoveTemp(StaticColliders));

    FDebugCategory MovingBodies(FName::FromRuntime(Bodies), "Moving Bodies", "Physics", FColor::FromHex(0x86A9F4));
    MovingBodies.bCollision = true;
    Register(MoveTemp(MovingBodies));

    FDebugCategory TriggerVolumes(FName::FromRuntime(Triggers), "Triggers", "Physics", FColor::FromHex(0xE6B061));
    TriggerVolumes.bCollision = true;
    Register(MoveTemp(TriggerVolumes));

    Register(FDebugCategory(FName::FromRuntime(Contacts), "Contacts", "Physics", FColor::FromHex(0xEE7D86)));
    Register(FDebugCategory(FName::FromRuntime(Velocities), "Velocities", "Physics", FColor::FromHex(0xC2A6F4)));
}
