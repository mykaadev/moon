#include "Components/MComponentRegistry.h"

#include "Components/Data/Components.h"
#include "World/MBehavior.h"

MComponentRegistry::MComponentRegistry()
{
    Register<FNameComponent>();
    Register<FTransformComponent>();
    Register<FSpriteComponent>();
    Register<FCameraComponent>();
    RegisterSceneSettings<FSceneSettingsComponent>();
}

void MComponentRegistry::Validate(MEntity Entity)
{
    for (MBehavior* const Behavior : Entity.GetBehaviors())
    {
        Behavior->OnValidate();
    }
}

bool MComponentRegistry::AddSceneSettings(MEntity Settings) const
{
    bool bAdded = false;
    for (const FComponentType& Type : Types)
    {
        if (Type.bSceneSettings && Type.Find(Settings) == nullptr)
        {
            Type.Add(Settings);
            bAdded = true;
        }
    }
    return bAdded;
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
