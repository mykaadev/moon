#pragma once

#include "CoreMinimal.h"
#include "LocalizationPanel/Data/FLocalizationPanelData.h"
#include "TextLists/Data/FTextPlaceView.h"
#include "Texts/TextsTypes.h"

// Shows where a text stands, and goes there
class FTextPlaces final
{
public: // Functions
    FTextPlaces() = delete;

    /** How Place is shown */
    [[nodiscard]] static FTextPlaceView Describe(const FTextPlace& Place, const class MAssetRegistry& Assets);

    /** Opens Place: the line in the code editor, the asset in its tab, or the scene with the entity selected; a widget is chosen in its screen */
    static TResult<void> Open(FLocalizationPanelData& Data, class MEditorContext& Editor, const FTextPlace& Place);

    /** Selects the entity that Open wanted once its scene is there; call once per frame */
    static void Update(FLocalizationPanelData& Data, MEditorContext& Editor);

private: // Functions
    /** Selects Entity when the document of Scene is open, and shows it; false when it is not */
    static TResult<bool> Select(MEditorContext& Editor, FAssetId Scene, FEntityId Entity);
};
