#pragma once

#include "CoreMinimal.h"
#include "Settings/Settings.h"
#include "UI/UIStyle.h"

// The Project Settings window (Editor.ProjectSettings), as the ProjectSettings board draws it.
// On the left, the sections: the project file's General and Maps & Startup, then a section
// for each area of settings that code registered, such as Rendering for r and Physics for p;
// under Editor Preferences, Appearance, Editor and Keyboard Shortcuts. Along the top: a search
// over every section, Modified to show only values that a layer changed, and the layer that
// changes go to: the project's file, its platform file or the user's own file. Each setting
// shows its value, the layer it comes from as a chip, an arrow that takes the target layer's
// value away, and, unfolded, what each layer holds. Keyboard Shortcuts lists the commands
// with their keys; a click on the keys records new ones into the user's file
//
// Owner of:   the section, the search, the filters, the target layer, the key being recorded
// Writes:     Start, Stop, Show
// Reads:      nothing
// Events:     none
// Uses:       the editor, the application's settings, the project file, the UI layer
// Saved:      settings, to the files of their layers; the project file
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
    [[nodiscard]] bool IsRecordingKeys() const { return !RecordingFor.IsEmpty(); }

private: // Types
    /** A section of the window */
    struct FSection
    {
        /** Its name, such as "Rendering" */
        FString Name;

        /** The group it is under: "Project" or "Editor Preferences" */
        FString Group;

        /** The setting area it shows, such as "r", or empty for the project file and the keys */
        FString Area;
    };

private:
    /** Draws the window */
    void Draw();

    /** The sections, from the registered settings */
    [[nodiscard]] TArray<FSection> GatherSections() const;

    /** The section that the setting named Name belongs to */
    [[nodiscard]] static FString GetSectionOf(FStringView Name);

    /** Draws the settings of Area, or every matching one while a search is typed */
    void DrawSettings(FStringView Area, bool bEditorPreference);

    /** Draws one setting's row */
    void DrawSetting(const FSettingInfo& Info, ESettingLayer Target);

    /** Draws the project file's fields of Section: General, or Maps & Startup */
    void DrawProjectFile(FStringView Section);

    /** Draws the commands with their keys */
    void DrawShortcuts();

    /** Sets the setting Name to Text in Layer and saves the layer's file; tells what went wrong */
    void Write(FStringView Name, FStringView Text, ESettingLayer Layer);

    /** Takes the value of the setting Name out of Layer and saves the layer's file */
    void Reset(FStringView Name, ESettingLayer Layer);

    /** The name of a setting for people: its last part with spaces, such as "Fixed Step Rate" */
    [[nodiscard]] static FString GetDisplayName(FStringView Name);

    /** The name of Layer for people, such as "Project", or "Linux" for the platform's file */
    [[nodiscard]] FString GetLayerLabel(ESettingLayer Layer) const;

    /** The tone of Layer's chip */
    [[nodiscard]] static EUITone GetLayerTone(ESettingLayer Layer);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The shown section */
    FString Section = "General";

    /** Text that names, descriptions and sections must contain */
    FString Search;

    /** Show only values that a layer changed */
    bool bModifiedOnly = false;

    /** Where changes to project settings go: 0 the project, 1 the platform, 2 the user */
    int32 TargetIndex = 0;

    /** The settings whose layers are unfolded */
    TArray<FString> Unfolded;

    /** The command whose new keys are being recorded, or empty */
    FString RecordingFor;

    /** The setting values being typed, by setting name */
    TMap<FString, FString> Drafts;
};
