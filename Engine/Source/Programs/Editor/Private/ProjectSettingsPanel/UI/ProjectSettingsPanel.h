#pragma once

#include "CoreMinimal.h"
#include "ProjectSettingsPanel/Data/ProjectSettingsData.h"
#include "ProjectSettingsPanel/Library/ProjectSettings.h"

// The Project Settings window (Editor.ProjectSettings), as the ProjectSettings board draws it.
// On the left, the sections: the project file's General and Maps & Startup, then a section
// for each area of settings that code registered, such as Rendering for r and Physics for p;
// under Editor Preferences, Appearance, Editor and Keyboard Shortcuts. Along the top: a search
// over every section, Modified to show only values that a layer changed, and the layer that
// changes go to: the project's file, its platform file or the user's own file. Each setting
// shows its value, the layer it comes from as a chip, an arrow that takes the target layer's
// value away, and, unfolded, what each layer holds. Keyboard Shortcuts lists the commands
// with their keys; a click on the keys records new ones into the user's file. It only draws;
// the FProjectSettings library does the rest over FProjectSettingsData
//
// Owner of:   the window's state (through the library only)
// Writes:     Start, Stop, Show
// Reads:      IsRecordingKeys
// Events:     none
// Uses:       the editor, the FProjectSettings library, the UI layer
// Saved:      nothing itself; the library saves settings and the project file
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

    /** True while a click on a command's keys waits for new ones, so the keys do not run commands */
    [[nodiscard]] bool IsRecordingKeys() const;

private:
    /** Draws the window */
    void Draw();

    /** Draws the shown settings */
    void DrawSettings();

    /** Draws one setting's row */
    void DrawSetting(const FSettingRowView& Row);

    /** Draws the project file's General fields, or its Maps & Startup fields */
    void DrawProjectFile(bool bGeneral);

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

    /** The window's state, which only the FProjectSettings library reads and writes */
    FProjectSettingsData Data;
};
