#include "Components/MComponentRegistry.h"

#include "Components/Data/Components.h"

MComponentRegistry::MComponentRegistry()
{
    Register<FNameComponent>();
    Register<FTransformComponent>();
    Register<FSpriteComponent>();
    Register<FCameraComponent>();
    Register<FSceneSettingsComponent>();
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
