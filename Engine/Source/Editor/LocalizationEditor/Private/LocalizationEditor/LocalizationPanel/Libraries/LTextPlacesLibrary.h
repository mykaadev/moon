#pragma once

#include "Authoring/Texts/Types/TextsTypes.h"
#include "Core/CoreMinimal.h"
#include "LocalizationEditor/LocalizationPanel/Types/FLocalizationPanelData.h"
#include "LocalizationEditor/TextLists/Types/FTextPlaceView.h"

// Shows where a text stands, and goes there
class LTextPlacesLibrary final
{
public: // Functions
    LTextPlacesLibrary() = delete;

    /** How Place is shown */
    [[nodiscard]] static FTextPlaceView Describe(const FTextPlace& Place, const class MAssetRegistry& Assets);

    /** Opens Place: the line in the code editor, the asset in its tab, or the scene with the entity selected; a widget is chosen in its screen */
    static TResult<void> Open(FLocalizationPanelData& Data, class IEditorContext& Editor, const FTextPlace& Place);

    /** Selects the entity that Open wanted once its scene is there; call once per frame */
    static void Update(FLocalizationPanelData& Data, IEditorContext& Editor);

private: // Functions
    /** Selects Entity when the document of Scene is open, and shows it; false when it is not */
    static TResult<bool> Select(IEditorContext& Editor, FAssetId Scene, FEntityId Entity);
};
