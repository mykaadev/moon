#pragma once

#include "CoreMinimal.h"
#include "EditorRegistries/EditorRegistriesTypes.h"
#include "Modules/TKeyedRegistry.h"
#include "Panels/Data/FToolViewInput.h"

// The registry of the kinds of ground that things lie on in the viewport; editor modules fill it in Register
class MGroundFinders final : public TKeyedRegistry<FGroundFinderDesc, &FGroundFinderDesc::Id>
{
public: // Functions
    /** The place under the mouse for Entity to lie on, without what Entity itself does to the ground. Entity may be
     * invalid for something new; unset where the mouse points at nothing */
    [[nodiscard]] TOptional<FVector> FindPlace(MEntity Entity, const FToolViewInput& Input) const;
};
