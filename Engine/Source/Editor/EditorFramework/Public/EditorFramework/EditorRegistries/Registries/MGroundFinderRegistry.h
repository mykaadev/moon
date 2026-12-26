#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Types/TKeyedRegistry.h"
#include "EditorFramework/EditorRegistries/Types/EditorRegistriesTypes.h"
#include "EditorFramework/Panels/Types/FToolViewInput.h"

// The registry of the kinds of ground that things lie on in the viewport; editor modules fill it in Register
class MGroundFinderRegistry final : public TKeyedRegistry<FGroundFinderDesc, &FGroundFinderDesc::Id>
{
public: // Functions
    /** The place under the mouse for Entity to lie on, without what Entity itself does to the ground. Entity may be
     * invalid for something new; unset where the mouse points at nothing */
    [[nodiscard]] TOptional<FVector> FindPlace(FEntity Entity, const FToolViewInput& Input) const;
};
