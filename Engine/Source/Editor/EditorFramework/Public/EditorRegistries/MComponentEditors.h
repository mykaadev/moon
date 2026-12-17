#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/TKeyedRegistry.h"
#include "Reflection/Library/FReflection.h"

// The registry of editor parts for each component type; editor modules fill it in Register
class MComponentEditors final : public TKeyedRegistry<FComponentEditorDesc, &FComponentEditorDesc::Component>
{
public: // Functions
    /** Adds Desc for the reflected component ComponentType; fails if it is a repeat */
    template <typename ComponentType>
    void Register(FComponentEditorDesc Desc)
    {
        static_assert(FReflection::IsReflected<ComponentType>(), "Only a reflected component can have component editor parts.");
        Desc.Component = FName::FromRuntime(FReflection::GetStruct<ComponentType>().Name);
        TKeyedRegistry::Register(MoveTemp(Desc));
    }
};
