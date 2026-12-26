#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "LocalizationEditor/LocalizationPanel/Types/FAddLanguageData.h"
#include "LocalizationEditor/TextLists/Types/FTextList.h"
#include "LocalizationEditor/TextLists/Types/FTextQuery.h"
#include "World/Types/FEntityId.h"

// What the Localization window shows now
struct FLocalizationPanelData final
{
    /** True for the texts of one language, false for the overview of all */
    bool bTexts = false;

    /** The texts to show, and the list of them */
    FTextQuery Query;
    FTextList List;

    /** The id of the text that is worked on; empty for none */
    FString Picked;

    /** The categories whose inner ones are hidden in the tree */
    TSet<FString> Folded;

    /** Gives the translation field the keyboard in the next frame */
    bool bFocusField = false;

    /** Goes into the translation at the cursor in the next frame */
    FString Insert;

    /** Scrolls the list to the picked text in the next frame */
    bool bReveal = false;

    /** The widths of the tree and of the details, in UI pixels */
    float TreeWidth = 190.0f;
    float DetailsWidth = 320.0f;

    /** The dialog that adds a language */
    FAddLanguageData Adding;

    /** The entity to select once its scene is open; invalid for none */
    FAssetId WantedScene;
    FEntityId WantedEntity;

    /** True while the cursor is in the translation or in the note, so that Ctrl Z is theirs */
    bool bTyping = false;

    /** True once a question about unsaved changes took the keyboard since then */
    bool bWantedAsked = false;

    /** True while the texts of one language are shown, not the overview */
    [[nodiscard]] bool ShowsTexts() const { return bTexts && !Query.Language.IsEmpty(); }
};
