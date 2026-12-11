#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/MRegistry.h"
#include "Reflection/Library/FReflection.h"

// The registry of the editor parts of each component type, which editor modules register for the
// components their runtime modules own. EditorFramework makes it; editor modules fill it in their
// Register
//
//     Registries.Get<MComponentEditors>().Register<FSoundComponent>({});
class MComponentEditors final : public MRegistry
{
public: // Functions
    /** Adds Desc for ComponentType, a reflected component. Checks that the type is new, naming both modules otherwise */
    template <typename ComponentType>
    void Register(FComponentEditorDesc Desc)
    {
        static_assert(FReflection::IsReflected<ComponentType>(), "Only a reflected component can have component editor parts.");
        Desc.Component = FName::FromRuntime(FReflection::GetStruct<ComponentType>().Name);
        Add(MoveTemp(Desc));
    }

    /** The desc registered for the component type named Component, or null */
    [[nodiscard]] const FComponentEditorDesc* Find(FName Component) const;

    /** Every registered desc */
    [[nodiscard]] const TArray<FComponentEditorDesc>& GetAll() const { return Descs; }

private:
    /** Adds Desc, whose component name is set */
    void Add(FComponentEditorDesc Desc);

private: // Variables
    /** The registered descs */
    TArray<FComponentEditorDesc> Descs;

    /** The module that registered each desc, at the same index */
    TArray<FString> Modules;
};
