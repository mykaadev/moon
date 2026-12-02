#include "Components/MComponentRegistry.h"

#include "Components/Data/Components.h"
#include "World/MBehavior.h"

MComponentRegistry::MComponentRegistry()
{
    Register<FNameComponent>();
    Register<FTransformComponent>();
    Register<FSpriteComponent>();
    Register<FCameraComponent>();
    Register<FSceneSettingsComponent>();
}

void MComponentRegistry::Validate(MEntity Entity)
{
    for (MBehavior* const Behavior : Entity.GetBehaviors())
    {
        Behavior->OnValidate();
    }
}

const FComponentType* MComponentRegistry::Find(FStringView Name) const
{
    for (const FComponentType& Type : Types)
    {
        if (Type.Struct->Name == Name)
        {
            return &Type;
        }
    }
    return nullptr;
}
