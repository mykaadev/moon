#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/TKeyedRegistry.h"
#include "Reflection/Library/FReflection.h"

// The registry of the editor parts of each component type, which editor modules register for the
// components their runtime modules own. EditorFramework makes it; editor modules fill it in their
// Register
//
//     Registries.GetRegistry<MComponentEditors>().Register<FSoundComponent>({});
class MComponentEditors final : public TKeyedRegistry<FComponentEditorDesc, &FComponentEditorDesc::Component>
{
public: // Functions
    /** Adds Desc for ComponentType, a reflected component. Checks that the type is new, naming both modules otherwise */
    template <typename ComponentType>
    void Register(FComponentEditorDesc Desc)
    {
        static_assert(FReflection::IsReflected<ComponentType>(), "Only a reflected component can have component editor parts.");
        Desc.Component = FName::FromRuntime(FReflection::GetStruct<ComponentType>().Name);
        TKeyedRegistry::Register(MoveTemp(Desc));
    }
};
