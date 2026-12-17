#pragma once

#include "CoreMinimal.h"
#include "Modules/TKeyedRegistry.h"
#include "Rendering/Data/FRenderViewDesc.h"

// The view modes that modules offer. Each mode is also a debug category of the View Mode group, with its legend, so
// the console's show and the editor's view menu switch it; FRenderViews::AddMode adds both
//
//     void Register(MRegistries& Registries) override
//     {
//         FRenderViewDesc Detail("terrain.lod", "Terrain Detail", ESceneViewMode::Lod);
//         Detail.Ramp = LodColors;
//         Detail.Labels = LodLabels;
//         FRenderViews::AddMode(Registries, Detail);
//     }
class MRenderViews final : public TKeyedRegistry<FRenderViewDesc, &FRenderViewDesc::Name>
{
public: // Functions
    /** The mode named Name; an empty name, or one that is no mode, gives the lit scene */
    [[nodiscard]] const FRenderViewDesc& FindMode(FStringView Name) const;

public: // Variables
    /** The lit scene, which a view shows until another mode is chosen */
    static const FRenderViewDesc Lit;

    /** The debug categories' group that holds the view modes */
    static constexpr FStringView Group = "View Mode";
};
