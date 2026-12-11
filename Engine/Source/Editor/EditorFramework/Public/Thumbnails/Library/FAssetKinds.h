#pragma once

#include "Assets/AssetsTypes.h"
#include "CoreMinimal.h"
#include "Strings/FName.h"
#include "UI/UITypes.h"

// How the editor shows each kind of asset: one color, one icon and one name, and the kind of
// drag that carries an asset
class FAssetKinds final
{
public: // Functions
    FAssetKinds() = delete;

    /** The kind of drag that carries an asset's id, from the Content Browser to the view and to asset fields */
    static constexpr FName DragType{"Asset"};

    /** The color of a kind of asset */
    [[nodiscard]] static FColor GetColor(EAssetType Type);

    /** The dark tint behind a kind of asset's picture */
    [[nodiscard]] static FColor GetBackground(EAssetType Type);

    /** The icon of a kind of asset */
    [[nodiscard]] static EUIIcon GetIcon(EAssetType Type);

    /** The name of a kind of asset for people, such as "Input" for input actions */
    [[nodiscard]] static FStringView GetName(EAssetType Type);
};
