#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Types/TKeyedRegistry.h"
#include "Rendering/Types/FDetailRules.h"

// The kinds of things that modules know, each with the detail it needs. Register them in MModule::Register, before the renderer starts
class MDetailRulesRegistry final : public TKeyedRegistry<FDetailRules, &FDetailRules::Name>
{
public: // Functions
    /** Lets Edit change the rules named Name, which another module registered before. Checks that there are some */
    void Change(FName Name, const TFunction<void(FDetailRules& Rules)>& Edit);

    /** The number of the last rules that fit Subject. What none fits gets the first ones */
    [[nodiscard]] int32 Pick(const FDetailSubject& Subject) const;

public: // Variables
    /** The most rules that there may be */
    static constexpr int32 MaxRules = 256;
};
