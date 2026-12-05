#pragma once

#include "CoreMinimal.h"
#include "ProjectSettingsPanel/Data/FProjectSettingsData.h"

// Project Settings' library: the sections (the project file's General and Maps & Startup, a
// section for each area of registered settings, then Editor Preferences), the rows each shows,
// where a change goes (the project's file, its platform file or the user's own file), and every
// change: writing a value to a layer and saving the layer's file, taking it out again, the
// project file's fields, and recording a command's keys
class FProjectSettings final
{
public: // Types
    /** What a change gave, for a notification; an empty message shows nothing */
    struct FResult
    {
        FString Message;
        bool bFailed = false;
    };

public: // Functions
    FProjectSettings() = delete;

    /** The id of the window */
    static constexpr FStringView PanelId = "Editor.ProjectSettings";

    /** Registers settings.open, which shows a section */
    static void RegisterCommands(FProjectSettingsData& Data, class MEditor& Editor);

    /** Removes it */
    static void UnregisterCommands(class MEditor& Editor);

    /** Shows the window on the section that Section names, such as "Rendering", "keyboard" or "\"Maps & Startup\"" */
    static void Show(FProjectSettingsData& Data, class MEditor& Editor, FStringView Section);

    // The bar

    /** The search, and typing it */
    [[nodiscard]] static const FString& GetSearch(const FProjectSettingsData& Data) { return Data.Search; }
    static void SetSearch(FProjectSettingsData& Data, FStringView Text) { Data.Search = FString(Text); }

    /** True while only changed values show, and switching it */
    [[nodiscard]] static bool IsModifiedOnly(const FProjectSettingsData& Data) { return Data.bModifiedOnly; }
    static void ToggleModifiedOnly(FProjectSettingsData& Data) { Data.bModifiedOnly = !Data.bModifiedOnly; }

    /** The layers project changes can go to, with what each means, and the chosen one */
    [[nodiscard]] static TArray<FString> GetTargets(class MEditor& Editor);
    [[nodiscard]] static TArray<FString> GetTargetTooltips();
    [[nodiscard]] static int32 GetTarget(const FProjectSettingsData& Data) { return Data.TargetIndex; }
    static void SetTarget(FProjectSettingsData& Data, int32 Index) { Data.TargetIndex = FMath::Clamp(Index, 0, 2); }

    // The sections and the page

    /** The sections, from the registered settings, with the shown one marked */
    [[nodiscard]] static TArray<FSettingsSectionView> GetSections(const FProjectSettingsData& Data, class MEditor& Editor);

    /** Shows the section Name, and clears the search */
    static void ChooseSection(FProjectSettingsData& Data, FStringView Name);

    /** What the right side shows, and its heading */
    [[nodiscard]] static ESettingsPage GetPage(const FProjectSettingsData& Data);
    [[nodiscard]] static FString GetHeading(const FProjectSettingsData& Data);

    /** Where changes to the shown settings go, as a line for people */
    [[nodiscard]] static FString DescribeTarget(const FProjectSettingsData& Data, class MEditor& Editor);

    /** The rows of the shown settings: the section's, or every match of the search */
    [[nodiscard]] static TArray<FSettingRowView> GetSettingRows(FProjectSettingsData& Data, class MEditor& Editor, bool bEditing);

    /** What the page says when no row shows */
    [[nodiscard]] static FStringView GetNoRowsText(const FProjectSettingsData& Data);

    // A setting's row

    /** Sets the setting Name to Text in the layer its row writes to, and saves the layer's file */
    [[nodiscard]] static FResult SetValue(const FProjectSettingsData& Data, class MEditor& Editor, FStringView Name, FStringView Text);

    /** Sets a setting's on or off, or its chosen value, from its row */
    [[nodiscard]] static FResult SetOn(const FProjectSettingsData& Data, class MEditor& Editor, const FSettingRowView& Row, bool bOn);
    [[nodiscard]] static FResult SetChoice(const FProjectSettingsData& Data, class MEditor& Editor, const FSettingRowView& Row, int32 Choice);

    /** Keeps the text typed for a setting, and writes it when it was submitted and differs */
    [[nodiscard]] static FResult TypeText(FProjectSettingsData& Data, class MEditor& Editor, const FSettingRowView& Row, FStringView Text, bool bSubmitted);

    /** Takes the setting's value out of the layer its row writes to */
    [[nodiscard]] static FResult Reset(const FProjectSettingsData& Data, class MEditor& Editor, FStringView Name);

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
    [[nodiscard]] static FResult TakeKeys(FProjectSettingsData& Data, class MEditor& Editor, FStringView Pressed);

    /** Puts the command Id's keys back to its default */
    [[nodiscard]] static FResult ResetKeys(class MEditor& Editor, FStringView Id);

    // The project file

    /** The project file's fields, with the texts being typed */
    [[nodiscard]] static FProjectFileView GetProjectFile(FProjectSettingsData& Data, class MEditor& Editor, bool bEditing);

    /** Keeps the text typed for Field, and saves it to the project file when submitted and changed */
    [[nodiscard]] static FResult TypeProjectField(FProjectSettingsData& Data, class MEditor& Editor, EProjectField Field, FStringView Text, bool bSubmitted);

    /** Points Field (the startup scene or the game settings) at the asset Id, or at none, and saves the project file */
    [[nodiscard]] static FResult SetProjectAsset(FProjectSettingsData& Data, class MEditor& Editor, EProjectField Field, FAssetId Id);

    // The game settings

    /**
     * Reads the game settings file that the project names into an instance of the struct its
     * table names, and runs DrawGrid on it; an edit it reports is kept, and saved to the file
     * once no field is being edited. Says why when the project names no file, or the file is
     * not one of a registered struct
     */
    [[nodiscard]] static FResult EditGameSettings(FProjectSettingsData& Data, class MEditor& Editor, bool bEditing, const TFunction<bool(const struct FStructInfo& Struct, void* Object)>& DrawGrid);

    /** Writes a game settings file of the registered struct at Index, with its defaults, as Content/Settings/<Project>.toml, and names it in the project file */
    [[nodiscard]] static FResult CreateGameSettings(FProjectSettingsData& Data, class MEditor& Editor, int32 Index);
};
