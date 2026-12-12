#pragma once

#include "CoreMinimal.h"
#include "Modules/TKeyedRegistry.h"
#include "Rendering/RenderingTypes.h"

// A view mode: a whole way of drawing the scene, its names, the shader output it draws with and the colors it draws in
struct FRenderViewDesc final
{
    /** The name that the console's show uses */
    FName Name;

    /** The name in menus and the legend's title */
    FString Label;

    /** What the shaders draw */
    ESceneViewMode Output = ESceneViewMode::Lit;

    /** The colors the shaders draw with, in display space; none for a mode without a ramp */
    TArrayView<const FColor> Ramp = {};

    /** The legend's name for each color; none when the mode builds its legend otherwise */
    TArrayView<const FStringView> Labels = {};

    /** Whether the legend ends with the color of pixels the ramp has no color for */
    bool bNoValue = false;

    /** Its place on the editor viewport's bar, from 1 at the left; 0 keeps it off the bar */
    int32 BarOrder = 0;
};

// The view modes that modules offer. Each mode is also a debug category of the View Mode group, with its legend, so
// the console's show and the editor's view menu switch it
//
//     void Register(MRegistries& Registries) override
//     {
//         Registries.Get<MRenderViews>().Register(
//             {.Name = "terrain.lod", .Label = "Terrain Detail", .Output = ESceneViewMode::Lod, .Ramp = LodColors});
//     }
class MRenderViews final : public TKeyedRegistry<FRenderViewDesc, &FRenderViewDesc::Name>
{
public: // Functions
    /** Adds Desc, and its debug category to the registries that own this one */
    void Register(FRenderViewDesc Desc);

    /** The mode named Name; an empty name, or one that is no mode, gives the lit scene */
    [[nodiscard]] const FRenderViewDesc& FindMode(FStringView Name) const;

public: // Variables
    /** The lit scene, which a view shows until another mode is chosen */
    static const FRenderViewDesc Lit;
};
