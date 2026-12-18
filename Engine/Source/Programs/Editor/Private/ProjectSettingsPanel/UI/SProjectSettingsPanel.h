#pragma once

#include "CoreMinimal.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"
#include "ProjectSettingsPanel/Data/FProjectSettingsData.h"
#include "ProjectSettingsPanel/Library/FProjectSettings.h"

// The Project Settings window (Editor.ProjectSettings): sections, settings and a search
class SProjectSettingsPanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::ProjectSettings;

    /** The settings window of InEditor */
    explicit SProjectSettingsPanel(class MEditor& InEditor);

private:
    /** Draws the window */
    void Draw();

    /** Draws the bar: the search, Modified, and where project changes go */
    void DrawBar();

    /** Draws Sections, grouped, Height pixels tall */
    void DrawSections(const TArray<struct FSettingsSectionView>& Sections, float Height);

    /** Draws the shown settings; Sections tell where their changes go */
    void DrawSettings(const TArray<struct FSettingsSectionView>& Sections);

    /** Draws one setting's row */
    void DrawSetting(const FSettingRowView& Row);

    /** Draws a setting's value field: a check, choices or text */
    void DrawSettingField(const FSettingRowView& Row);

    /** Draws the user's colors: accents, a preview, then every color by group */
    void DrawColors();

    /** Draws a small card in the colors being edited: buttons, a chip, a row and a field */
    void DrawColorPreview();

    /** Draws the project file's General fields, or its Scenes & Startup fields */
    void DrawProjectFile(bool bGeneral);

    /** Draws the scenes with a tick for each that a shared game has */
    void DrawSharedScenes(const FProjectFileView& File);

    /** Draws the game settings that the project names, or the buttons that create a file of them */
    void DrawGameSettings(const FProjectFileView& File);

    /** Draws a project file's text field */
    void DrawProjectText(FStringView Label, EProjectField Field, FStringView Value);

    /** Draws a project file's asset field, as a button with a menu of Choices */
    void DrawProjectAsset(FStringView Id, EProjectField Field, FStringView Label, const TArray<FAssetChoiceView>& Choices, EUIIcon Icon);

    /** Draws the commands with their keys */
    void DrawShortcuts();

    /** Draws Rows as a table Height pixels tall, 0 for the rest of the panel */
    void DrawShortcutTable(const TArray<struct FShortcutRowView>& Rows, float Height);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The window's state */
    FProjectSettingsData Data;
};
