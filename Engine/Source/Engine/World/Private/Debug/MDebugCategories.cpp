#include "Debug/MDebugCategories.h"

void MDebugCategories::RegisterPhysics()
{
    Register({.Name = FName::FromRuntime(Colliders),
        .Label = "Static Colliders",
        .Group = "Physics",
        .Color = FColor::FromHex(0x7DCB9A),
        .bCollision = true});
    Register({.Name = FName::FromRuntime(Bodies),
        .Label = "Moving Bodies",
        .Group = "Physics",
        .Color = FColor::FromHex(0x86A9F4),
        .bCollision = true});
    Register(
        {.Name = FName::FromRuntime(Triggers), .Label = "Triggers", .Group = "Physics", .Color = FColor::FromHex(0xE6B061), .bCollision = true});
    Register(
        {.Name = FName::FromRuntime(Contacts), .Label = "Contacts", .Group = "Physics", .Color = FColor::FromHex(0xEE7D86)});
    Register({.Name = FName::FromRuntime(Velocities),
        .Label = "Velocities",
        .Group = "Physics",
        .Color = FColor::FromHex(0xC2A6F4)});
}
