#pragma once

#include "Common/CommonTypes.h"
#include "CoreMinimal.h"
#include "Panels/FEditorPanels.h"
#include "ProjectSettingsPanel/Data/FProjectSettingsData.h"

// Project Settings' logic: the sections, the rows each shows, the layer a change goes to, and
// every change: a setting's value, the project file's fields, and a command's keys
class FProjectSettings final
{
public: // Functions
    FProjectSettings() = delete;

    /** The id of the window */
    static constexpr FStringView PanelId = FEditorPanels::ProjectSettings.GetText();

    /** Registers settings.open, which shows a section */
    static void RegisterCommands(FProjectSettingsData& Data, class MEditor& Editor);

    /** Removes it */
    static void UnregisterCommands(class MEditor& Editor);

    /** Shows the window on the section that Section names, such as "Rendering", "keyboard" or "\"Scenes & Startup\"" */
    static void Show(FProjectSettingsData& Data, class MEditor& Editor, FStringView Section);

    // The bar

    /** The search text */
    [[nodiscard]] static const FString& GetSearch(const FProjectSettingsData& Data) { return Data.Search; }

    /** Sets the search text, as the user types it */
    static void SetSearch(FProjectSettingsData& Data, FStringView Text) { Data.Search = FString(Text); }

    /** True while only changed values show */
    [[nodiscard]] static bool IsModifiedOnly(const FProjectSettingsData& Data) { return Data.bModifiedOnly; }

    /** Shows only changed values, or every value again */
    static void ToggleModifiedOnly(FProjectSettingsData& Data) { Data.bModifiedOnly = !Data.bModifiedOnly; }

    /** The names of the layers project changes can go to */
    [[nodiscard]] static TArray<FString> GetTargets(class MEditor& Editor);

    /** What each layer project changes can go to means */
    [[nodiscard]] static TArray<FString> GetTargetTooltips();

    /** The layer project changes go to */
    [[nodiscard]] static ESettingLayer GetTarget(const FProjectSettingsData& Data) { return Data.Target; }

    /** Chooses the layer project changes go to: the project's, the platform's or the user's */
    static void SetTarget(FProjectSettingsData& Data, ESettingLayer Layer) { Data.Target = Layer; }

    // The sections and the page

    /** The sections, from the registered settings, with the shown one marked */
    [[nodiscard]] static TArray<FSettingsSectionView> GetSections(const FProjectSettingsData& Data, class MEditor& Editor);

    /** Shows the section Name, and clears the search */
    static void ChooseSection(FProjectSettingsData& Data, FStringView Name);

    /** What the right side shows */
    [[nodiscard]] static ESettingsPage GetPage(const FProjectSettingsData& Data);

    /** The right side's heading: the section's name, or what the search matches */
    [[nodiscard]] static FString GetHeading(const FProjectSettingsData& Data);

    /** Where changes to the shown settings go, as a line for people */
    [[nodiscard]] static FString DescribeTarget(const FProjectSettingsData& Data, class MEditor& Editor);

    /** The rows of the shown settings: the section's, or every match of the search */
    [[nodiscard]] static TArray<FSettingRowView> GetSettingRows(FProjectSettingsData& Data, class MEditor& Editor, bool bEditing);

    /** What the page says when no row shows */
    [[nodiscard]] static FStringView GetNoRowsText(const FProjectSettingsData& Data);

    // A setting's row

    /** Sets the setting Name to Text in the layer its row writes to, and saves the layer's file */
    [[nodiscard]] static FRunResult SetValue(const FProjectSettingsData& Data, class MEditor& Editor, FStringView Name, FStringView Text);

    /** Turns a check setting on or off, from its row */
    [[nodiscard]] static FRunResult SetOn(const FProjectSettingsData& Data, class MEditor& Editor, const FSettingRowView& Row, bool bOn);

    /** Sets a choices setting to its Choice-th value, from its row */
    [[nodiscard]] static FRunResult SetChoice(
        const FProjectSettingsData& Data, class MEditor& Editor, const FSettingRowView& Row, int32 Choice);

    /** Keeps the text typed for a setting, and writes it when it was submitted and differs */
    [[nodiscard]] static FRunResult TypeText(FProjectSettingsData& Data, class MEditor& Editor,
        const FSettingRowView& Row, FStringView Text, bool bSubmitted);

    /** Takes the setting's value out of the layer its row writes to */
    [[nodiscard]] static FRunResult Reset(const FProjectSettingsData& Data, class MEditor& Editor, FStringView Name);

    /** Shows what each layer holds for the setting, or folds it */
    static void ToggleUnfolded(FProjectSettingsData& Data, FStringView Name);

    // Keyboard Shortcuts

    /** The commands with a keys setting that pass the search and the Modified filter */
    [[nodiscard]] static TArray<FShortcutRowView> GetShortcutRows(const FProjectSettingsData& Data, class MEditor& Editor);

    /** Starts recording keys for the command Id, or stops when it was recording */
    static void ToggleRecording(FProjectSettingsData& Data, FStringView Id);

    /** True while a command's new keys are being recorded, so keys do not run commands */
    [[nodiscard]] static bool IsRecording(const FProjectSettingsData& Data) { return !Data.RecordingFor.IsEmpty(); }

    /** Takes the keys pressed while recording: Esc cancels, Backspace clears them, others become the command's keys */
    [[nodiscard]] static FRunResult TakeKeys(FProjectSettingsData& Data, class MEditor& Editor, FStringView Pressed);

    /** Puts the command Id's keys back to its default */
    [[nodiscard]] static FRunResult ResetKeys(class MEditor& Editor, FStringView Id);

    // The project file

    /** The project file's fields, with the texts being typed */
    [[nodiscard]] static FProjectFileView GetProjectFile(FProjectSettingsData& Data, class MEditor& Editor, bool bEditing);

    /** Keeps the text typed for Field, and saves it to the project file when submitted and changed */
    [[nodiscard]] static FRunResult TypeProjectField(
        FProjectSettingsData& Data, class MEditor& Editor, EProjectField Field, FStringView Text, bool bSubmitted);

    /** Points Field (the startup scene or the game settings) at the asset Id, or at none, and saves the project file */
    [[nodiscard]] static FRunResult SetProjectAsset(FProjectSettingsData& Data, class MEditor& Editor, EProjectField Field, FAssetId Id);

    // The game settings

    /**
     * Reads the game settings file that the project names into an instance of the struct its
     * table names, and runs DrawGrid on it; an edit it reports is kept, and saved to the file
     * once no field is being edited. Says why when the project names no file, or the file is
     * not one of a registered struct
     */
    [[nodiscard]] static FRunResult EditGameSettings(FProjectSettingsData& Data, class MEditor& Editor, bool bEditing,
        const TFunction<bool(const struct FStructInfo& Struct, void* Object)>& DrawGrid);

    /**
     * Writes a game settings file of the registered struct at Index, with its defaults, as
     * Content/Settings/<Project>.toml, and names it in the project file
     */
    [[nodiscard]] static FRunResult CreateGameSettings(FProjectSettingsData& Data, class MEditor& Editor, int32 Index);
};
