#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Style/Types/FUIIcon.h"
#include "Editor/ProjectSettingsPanel/Types/FProjectSettingsData.h"

// Draws the panel of MProjectSettingsTool
class WProjectSettingsPanelWidget final
{
public: // Functions
    /** Draws for MProjectSettingsTool, which holds what this refers to */
    WProjectSettingsPanelWidget(class MEditor& InEditor, FProjectSettingsData& InData);

    /** Draws the window */
    void Draw();

private:
    /** Draws the bar: the search */
    void DrawBar();

    /** Draws Sections, grouped, Height pixels tall */
    void DrawSections(const TArray<struct FSettingsSectionView>& Sections, float Height);

    /** Draws the shown settings */
    void DrawSettings();

    /** Draws one setting's row */
    void DrawSetting(const FSettingRowView& Row);

    /** Draws a setting's value field, Width pixels wide */
    void DrawSettingField(const FSettingRowView& Row, float Width);

    /** Draws a field for a number, with a slider when it has both limits; saves it as it is let go */
    void DrawSettingNumber(const FSettingRowView& Row, float Width);

    /** Draws the value in use of a list, and the menu that opens under it */
    void DrawSettingList(const FSettingRowView& Row, float Width);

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

    /** Draws a project file's asset field with the one asset picker */
    void DrawProjectAsset(FStringView Id, EProjectField Field, const struct FPropertyPickerView& Asset, FUIIcon Icon);

    /** Draws the commands with their keys */
    void DrawShortcuts();

    /** Draws Rows as a table Height pixels tall, 0 for the rest of the panel */
    void DrawShortcutTable(const TArray<struct FShortcutRowView>& Rows, float Height);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The window's state */
    FProjectSettingsData& Data;
};
