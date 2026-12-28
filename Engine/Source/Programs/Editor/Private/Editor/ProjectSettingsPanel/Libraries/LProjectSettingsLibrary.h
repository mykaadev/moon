#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/ProjectSettingsPanel/Types/FProjectSettingsData.h"

// Project Settings' logic: sections, rows, target layer and every change
class LProjectSettingsLibrary final
{
public: // Functions
    LProjectSettingsLibrary() = delete;

    /** Registers settings.open, which shows a section, through Tool */
    static void RegisterCommands(class MEditorTool& Tool, FProjectSettingsData& Data, class MEditor& Editor);

    /** Shows the window on the section that Section names */
    static void Show(FProjectSettingsData& Data, class MEditor& Editor, FStringView Section);

    // The bar

    /** The search text */
    [[nodiscard]] static const FString& GetSearch(const FProjectSettingsData& Data) { return Data.Search; }

    /** Sets the search text, as the user types it */
    static void SetSearch(FProjectSettingsData& Data, FStringView Text) { Data.Search = FString(Text); }

    // The sections and the page

    /** The sections, from the registered settings, with the shown one marked */
    [[nodiscard]] static TArray<FSettingsSectionView> GetSections(const FProjectSettingsData& Data, class MEditor& Editor);

    /** Shows the section Name, and clears the search */
    static void ChooseSection(FProjectSettingsData& Data, FStringView Name);

    /** What the right side shows */
    [[nodiscard]] static ESettingsPage GetPage(const FProjectSettingsData& Data);

    /** The right side's heading: the section's name, or what the search matches */
    [[nodiscard]] static FString GetHeading(const FProjectSettingsData& Data);

    /** The rows of the shown settings: the section's, or every match of the search. Adds the names of those that are
     * rarely changed to OutAdvanced, which have rows only while they are opened */
    [[nodiscard]] static TArray<FSettingRowView> GetSettingRows(
        const FProjectSettingsData& Data, class MEditor& Editor, TArray<FString>& OutAdvanced);

    /** True while the rarely changed settings of the shown section have rows */
    [[nodiscard]] static bool IsOpened(const FProjectSettingsData& Data) { return Data.OpenedSections.Contains(Data.Section); }

    /** Shows the rarely changed settings of the shown section, or folds them */
    static void ToggleOpened(FProjectSettingsData& Data);

    /** What the page says when no row shows */
    [[nodiscard]] static FStringView GetNoRowsText();

    // A setting's row

    /** Sets the setting Name to Text in the layer its row writes to, and saves the layer's file */
    [[nodiscard]] static TResult<FString> SetValue(class MEditor& Editor, FStringView Name, FStringView Text);

    /** Turns a check setting on or off, from its row */
    [[nodiscard]] static TResult<FString> SetOn(class MEditor& Editor, const FSettingRowView& Row, bool bOn);

    /** Sets a choices setting to its Choice-th value, from its row */
    [[nodiscard]] static TResult<FString> SetChoice(class MEditor& Editor, const FSettingRowView& Row, int32 Choice);

    /** The number that the field of Row shows, which is the dragged one while it is held */
    [[nodiscard]] static float GetNumber(const FProjectSettingsData& Data, const FSettingRowView& Row);

    /** Keeps Value for the held field of Row, without saving it */
    static void DragNumber(FProjectSettingsData& Data, const FSettingRowView& Row, float Value);

    /** Saves the dragged number of Row, if it has one, once no field is held any more */
    [[nodiscard]] static TResult<FString> DropNumber(FProjectSettingsData& Data, class MEditor& Editor, const FSettingRowView& Row, bool bHeld);

    /** Why Text cannot be the setting's value */
    [[nodiscard]] static TResult<void> CheckText(class MEditor& Editor, const FSettingRowView& Row, FStringView Text);

    /** Writes the text typed for a setting */
    [[nodiscard]] static TResult<FString> SetText(class MEditor& Editor, const FSettingRowView& Row, FStringView Text);

    /** Takes the setting's value out of the layer its row writes to */
    [[nodiscard]] static TResult<FString> Reset(class MEditor& Editor, FStringView Name);

    /** Shows what each layer holds for the setting, or folds it */
    static void ToggleUnfolded(FProjectSettingsData& Data, FStringView Name);

    // Keyboard Shortcuts

    /** The commands with a keys setting that pass the search and the Modified filter */
    [[nodiscard]] static TArray<FShortcutRowView> GetShortcutRows(const FProjectSettingsData& Data, class MEditor& Editor);

    /** Starts recording keys for the command Id, or stops when it was recording */
    static void ToggleRecording(FProjectSettingsData& Data, FStringView Id);

    /** True while a command's new keys are being recorded, so keys do not run commands */
    [[nodiscard]] static bool IsRecording(const FProjectSettingsData& Data) { return !Data.RecordingFor.IsEmpty(); }

    /** Takes the keys pressed while recording: Esc cancels, Backspace clears */
    [[nodiscard]] static TResult<FString> TakeKeys(FProjectSettingsData& Data, class MEditor& Editor, FStringView Pressed);

    /** Puts the command Id's keys back to its default */
    [[nodiscard]] static TResult<FString> ResetKeys(class MEditor& Editor, FStringView Id);

    // The project file

    /** The project file's fields */
    [[nodiscard]] static FProjectFileView GetProjectFile(class MEditor& Editor);

    /** The type of the assets that Field takes; empty for a field of text */
    [[nodiscard]] static FName GetAssetType(EProjectField Field);

    /** The picker of an asset field of the project file, with every asset it can be */
    [[nodiscard]] static FPropertyPickerView DescribeProjectAssets(class MEditor& Editor, EProjectField Field);

    /** Saves the text typed for Field to the project file */
    [[nodiscard]] static TResult<FString> SetProjectField(class MEditor& Editor, EProjectField Field, FStringView Text);

    /** Sets whether a shared game goes into packed files, and whether the base game is encrypted there */
    [[nodiscard]] static TResult<FString> SetPacking(MEditor& Editor, bool bPacked, bool bEncrypted);

    /** Puts Scene in a shared game, or leaves it out, and saves the project file */
    [[nodiscard]] static TResult<FString> SetSharedScene(class MEditor& Editor, FAssetId Scene, bool bShared);

    /** Points Field at the asset Id, or at none, and saves the project file */
    [[nodiscard]] static TResult<FString> SetProjectAsset(FProjectSettingsData& Data, class MEditor& Editor, EProjectField Field, FAssetId Id);

    // The game settings

    /** Edits the game settings file the project names with DrawGrid; says why when it cannot */
    [[nodiscard]] static TResult<void> EditGameSettings(FProjectSettingsData& Data, class MEditor& Editor, bool bEditing,
        const TFunction<bool(const struct FStructInfo& Struct, void* Object)>& DrawGrid);

    /** Writes a default game settings file of the struct at Index and names it in the project */
    [[nodiscard]] static TResult<FString> CreateGameSettings(FProjectSettingsData& Data, class MEditor& Editor, int32 Index);
};
