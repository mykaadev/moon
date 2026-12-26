#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "LocalizationEditor/LocalizationPanel/Types/FLocalizationPanelData.h"
#include "LocalizationEditor/LocalizationPanel/Widgets/WLocalizationPanelWidget.h"
#include "LocalizationEditor/TextFits/Objects/MTextFits.h"
#include "LocalizationEditor/Translations/Objects/MTranslations.h"

// The Localization window: how much of the project is translated, and every text with its translation
class MLocalizationTool final : public MEditorTool
{
public: // Functions
    /** The id of the tool and of its panel. Layout files save it, so it never changes */
    static constexpr FName ToolId = FName("Editor.Localization");

    /** Starts to look for the texts of the project of InEditor */
    explicit MLocalizationTool(class IEditorContext& InEditor);

    /** Saves the changes */
    ~MLocalizationTool() override;

    /** Follows the files of the project and saves changes */
    void Update() override;

    /** Draws the dialog that adds a language */
    void DrawOverlay() override;

private: // Functions
    /** True for the texts of a language, false for the overview, which also shows in Texts while the project has no language */
    [[nodiscard]] bool ShowsTexts() const { return Data.ShowsTexts(); }

    /** What the mouse over the panel's tab tells: what its number counts */
    [[nodiscard]] FString GetTooltip() const;

private: // Variables
    /** The editor */
    IEditorContext& Editor;

    /** The texts and their translations */
    MTranslations Translations;

    /** Tells whether a translation fits where it shows */
    MTextFits Fits;

    /** When Update ran last, as LSystemLibrary::GetMonotonicNanoseconds gives it */
    uint64 UpdatedAt = LSystemLibrary::GetMonotonicNanoseconds();

    /** Watches the code of the project; null when it has none */
    TUniquePtr<class MFileWatcher> Code;

    /** What the panel shows */
    FLocalizationPanelData Data;

    /** Draws the panel */
    WLocalizationPanelWidget Widget;
};
