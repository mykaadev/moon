#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Modules/Types/TKeyedRegistry.h"
#include "Rendering/Types/FRenderViewDesc.h"

// The view modes that modules offer, each also a debug category
class MRenderViewRegistry final : public TKeyedRegistry<FRenderViewDesc, &FRenderViewDesc::Name>
{
public: // Functions
    /** The mode named Name; an empty name, or one that is no mode, gives the lit scene */
    [[nodiscard]] const FRenderViewDesc& FindMode(FStringView Name) const;

public: // Variables
    /** The lit scene, which a view shows until another mode is chosen */
    static const FRenderViewDesc Lit;

    /** The colors of the surfaces, without light */
    static const FRenderViewDesc Unlit;

    /** The debug categories' group that holds the view modes */
    static constexpr FStringView Group = "View Mode";
};
