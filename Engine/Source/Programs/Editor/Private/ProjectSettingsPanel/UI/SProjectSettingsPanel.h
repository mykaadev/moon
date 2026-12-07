#pragma once

#include "CoreMinimal.h"
#include "ProjectSettingsPanel/Data/FProjectSettingsData.h"
#include "ProjectSettingsPanel/Library/FProjectSettings.h"

// The Project Settings window (Editor.ProjectSettings): the sections on the left, and on the
// right each setting with its value, the layer it comes from, a reset arrow and, unfolded,
// what each layer holds. Along the top: the search, Modified, and the layer changes go to
class SProjectSettingsPanel final
{
public: // Functions
    /** The settings window of InEditor */
    explicit SProjectSettingsPanel(class MEditor& InEditor);

    /** Registers the window and settings.open */
    void Start();

    /** Removes them */
    void Stop();

    /** Opens the window on the section named Section, such as "Rendering" or "Keyboard Shortcuts" */
    void Show(FStringView Section);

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

    /** Draws the project file's General fields, or its Maps & Startup fields */
    void DrawProjectFile(bool bGeneral);

    /** Draws the game settings that the project names, or the buttons that create a file of them */
    void DrawGameSettings(const FProjectFileView& File);

    /** Draws a project file's text field */
    void DrawProjectText(FStringView Label, EProjectField Field, FStringView Value);

    /** Draws a project file's asset field, as a button with a menu of Choices */
    void DrawProjectAsset(FStringView Id, EProjectField Field, FStringView Label, const TArray<FAssetChoiceView>& Choices, EUIIcon Icon);

    /** Draws the commands with their keys */
    void DrawShortcuts();

    /** Shows what a change gave, when it has something to say */
    static void Notify(const FProjectSettings::FResult& Result);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The window's state */
    FProjectSettingsData Data;
};
