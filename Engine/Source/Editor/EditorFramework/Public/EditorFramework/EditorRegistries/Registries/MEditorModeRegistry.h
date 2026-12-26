#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Types/TKeyedRegistry.h"
#include "EditorFramework/EditorRegistries/Types/EditorRegistriesTypes.h"

// The registry of the editor's modes, which its viewport switches between; editor modules fill it in Register
class MEditorModeRegistry final : public TKeyedRegistry<FEditorModeDesc, &FEditorModeDesc::Id>
{
public: // Functions
    /** Every mode, in the order of their buttons */
    [[nodiscard]] TArray<const FEditorModeDesc*> GetOrdered() const;
};
