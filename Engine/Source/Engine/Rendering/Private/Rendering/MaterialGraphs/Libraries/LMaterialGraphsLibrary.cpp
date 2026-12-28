#include "Rendering/MaterialGraphs/Libraries/LMaterialGraphsLibrary.h"

#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Libraries/LStaticMeshesLibrary.h"

const FMaterialValue* LMaterialGraphsLibrary::FindValue(const FMaterialSlot& Slot, TArrayView<const FMaterialValue> Values)
{
    if (Slot.Name.IsEmpty())
    {
        return nullptr;
    }
    for (const FMaterialValue& Value : Values)
    {
        if (Value.Name == Slot.Name && Value.Kind == Slot.Kind)
        {
            return &Value;
        }
    }
    return nullptr;
}

FAssetId LMaterialGraphsLibrary::GetImage(const FMaterialSlot& Slot, TArrayView<const FMaterialValue> Values)
{
    const FMaterialValue* const Own = FindValue(Slot, Values);
    return Own != nullptr ? Own->Image : Slot.Image;
}

TArray<float> LMaterialGraphsLibrary::MakeNumbers(const FMaterialCode& Code, TArrayView<const FMaterialValue> Values,
    const FFindAssetTexture& FindAssetTexture, TArray<TSharedPtr<ATextureAsset>>& OutTextures)
{
    TArray<float> Numbers = Code.Numbers;
    for (const FMaterialSlot& Slot : Code.Slots)
    {
        if (Slot.Kind == EMaterialValueKind::Image)
        {
            Numbers[Slot.Place] = static_cast<float>(
                LStaticMeshesLibrary::GetAssetTexture(GetImage(Slot, Values), Slot.Read, FindAssetTexture, OutTextures));
            continue;
        }
        const FMaterialValue* const Own = FindValue(Slot, Values);
        if (Own != nullptr && Slot.Kind == EMaterialValueKind::Number)
        {
            Numbers[Slot.Place] = Own->Number;
        }
        else if (Own != nullptr)
        {
            const FLinearColor Color = FLinearColor::FromColor(Own->Color);
            Numbers[Slot.Place] = Color.R;
            Numbers[Slot.Place + 1] = Color.G;
            Numbers[Slot.Place + 2] = Color.B;
        }
    }
    return Numbers;
}
