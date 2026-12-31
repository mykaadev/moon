#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/MaterialGraphs/Types/MaterialGraphTypes.h"

// What a material puts in place of the named values of its graph
class LMaterialGraphsLibrary final
{
public: // Functions
    LMaterialGraphsLibrary() = delete;

    /** What Values has for Slot, or null for what the graph has itself */
    [[nodiscard]] static const FMaterialValue* FindValue(const FMaterialSlot& Slot, TArrayView<const FMaterialValue> Values);

    /** The image of Slot for a material with Values */
    [[nodiscard]] static FAssetId GetImage(const FMaterialSlot& Slot, TArrayView<const FMaterialValue> Values);

    /** The numbers beside a material that has Values, whose images FindAssetTexture finds; it shows OutTextures. ScenePlaces says where
     * the values of the scene are */
    [[nodiscard]] static TArray<float> MakeNumbers(const FMaterialCode& Code, TArrayView<const FMaterialValue> Values,
        class MSceneValuePlaces& ScenePlaces, const FFindAssetTexture& FindAssetTexture, TArray<TSharedPtr<class ATextureAsset>>& OutTextures);

    /** Every value of Code that has a name, as a material with Values has it */
    [[nodiscard]] static TArray<FMaterialValue> GetValues(const FMaterialCode& Code, TArrayView<const FMaterialValue> Values);

    /** A graph that looks as Material does without one, apart from its grid. Its values have the names that they have there */
    [[nodiscard]] static struct FMaterialGraph MakeGraph(const struct FMaterial& Material);
};
