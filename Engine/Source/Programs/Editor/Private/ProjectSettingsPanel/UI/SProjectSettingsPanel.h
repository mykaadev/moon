#pragma once

#include "CoreMinimal.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"
#include "ProjectSettingsPanel/Data/FProjectSettingsData.h"
#include "ProjectSettingsPanel/Library/FProjectSettings.h"

// The Project Settings window (Editor.ProjectSettings): the sections on the left, and on the
// right each setting with its value, the layer it comes from, a reset arrow and, unfolded,
// what each layer holds. Along the top: the search, Modified, and the layer changes go to
class SProjectSettingsPanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::ProjectSettings;

    /** The settings window of InEditor */
    explicit SProjectSettingsPanel(class MEditor& InEditor);

    /** Stops what the tool started */
    ~SProjectSettingsPanel() override;

private:
    /** Draws the window */
    void Draw();

    /** Draws the bar: the search, Modified, and where project changes go */
    void DrawBar();

    /** Draws the sections, grouped, Height pixels tall */
    void DrawSections(float Height);

    /** Draws the shown settings */
    void DrawSettings();

    /** Draws one setting's row */
    void DrawSetting(const FSettingRowView& Row);

    /** Draws a setting's value field: a check, choices or text */
    void DrawSettingField(const FSettingRowView& Row);

    /** Draws the project file's General fields, or its Scenes & Startup fields */
    void DrawProjectFile(bool bGeneral);

    /** Draws the game settings that the project names, or the buttons that create a file of them */
    void DrawGameSettings(const FProjectFileView& File);

    /** Draws a project file's text field */
    void DrawProjectText(FStringView Label, EProjectField Field, FStringView Value);

    /** Draws a project file's asset field, as a button with a menu of Choices */
    void DrawProjectAsset(FStringView Id, EProjectField Field, FStringView Label, const TArray<FAssetChoiceView>& Choices, EUIIcon Icon);

    /** Draws the commands with their keys */
    void DrawShortcuts();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The window's state */
    FProjectSettingsData Data;
};
