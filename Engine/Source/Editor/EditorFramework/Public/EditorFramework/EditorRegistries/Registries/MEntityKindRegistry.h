#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Types/TKeyedRegistry.h"
#include "EditorFramework/EditorRegistries/Types/FEntityKindDesc.h"

// The registry of the kinds of entities that the editor shows in their own way; editor modules fill it in Register
class MEntityKindRegistry final : public TKeyedRegistry<FEntityKindDesc, &FEntityKindDesc::Component>
{
public: // Functions
    /** The kind that says what Entity is, or null for an entity with none of their components */
    [[nodiscard]] const FEntityKindDesc* FindKind(FEntity Entity) const;

    /** Every kind, the lowest order first */
    [[nodiscard]] TArray<const FEntityKindDesc*> GetSorted() const;
};
