#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/PhysicsPanel/Types/FPhysicsPanelData.h"
#include "Editor/PhysicsPanel/Types/PhysicsPanelTypes.h"

// What the Physics panel reads: the bodies of both physics, and what touches
class LPhysicsPanelLibrary final
{
public: // Functions
    LPhysicsPanelLibrary() = delete;

    /** The group of the debug drawing that the panel switches */
    static constexpr FStringView DebugGroup = "Physics";

    /** The bodies and contacts of the shown world that match the search */
    [[nodiscard]] static FPhysicsPanelView GetView(const FPhysicsPanelData& Data, class MEditor& Editor);

    /** What the row of Body shows; asked only for the rows in view */
    [[nodiscard]] static FPhysicsBodyView Describe(const FDebugBody& Body);

private:
    /** What the row of a body shows, from its components of one physics */
    template <typename BodyType, typename ColliderType>
    [[nodiscard]] static FPhysicsBodyView DescribeAs(FEntity Entity, bool bAwake, FStringView Space);
};
