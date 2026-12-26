#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Types/TKeyedRegistry.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "EditorFramework/EditorRegistries/Types/EditorRegistriesTypes.h"

// The registry of editor parts for each component type; editor modules fill it in Register
class MComponentEditorRegistry final : public TKeyedRegistry<FComponentEditorDesc, &FComponentEditorDesc::Component>
{
public: // Functions
    /** Adds Desc for the reflected component ComponentType; fails if it is a repeat */
    template <typename ComponentType>
    void Register(FComponentEditorDesc Desc)
    {
        Desc.Component = FName::FromRuntime(LReflectionLibrary::GetStruct<ComponentType>().Name);
        TKeyedRegistry::Register(MoveTemp(Desc));
    }
};
