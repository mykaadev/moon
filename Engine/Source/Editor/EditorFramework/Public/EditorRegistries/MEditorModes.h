#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/TKeyedRegistry.h"

// The registry of the editor's modes, which its viewport switches between; editor modules fill it in Register
class MEditorModes final : public TKeyedRegistry<FEditorModeDesc, &FEditorModeDesc::Id>
{
public: // Functions
    /** Every mode, in the order of their buttons */
    [[nodiscard]] TArray<const FEditorModeDesc*> GetOrdered() const;
};
