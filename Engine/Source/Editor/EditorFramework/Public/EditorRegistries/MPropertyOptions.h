#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/MRegistry.h"

// The registry of the named choice providers that Options(...) markers ask for, such as a mesh's parts. EditorFramework makes it; editor modules fill it in their Register
class MPropertyOptions final : public MRegistry
{
public: // Functions
    /** Adds Desc. Checks that its provider name is new, naming both modules otherwise */
    void Register(FPropertyOptionsDesc Desc);

    /** The desc registered under Name, or null */
    [[nodiscard]] const FPropertyOptionsDesc* Find(FName Name) const;

    /** Every registered desc */
    [[nodiscard]] const TArray<FPropertyOptionsDesc>& GetAll() const { return Descs; }

private: // Variables
    /** The registered descs */
    TArray<FPropertyOptionsDesc> Descs;

    /** The module that registered each desc, at the same index */
    TArray<FString> Modules;
};
