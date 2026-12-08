#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Settings/SettingsTypes.h"

// Reads an application's settings: the project's, the platform's and the user's files, the
// command line, the engine's own settings, and the project's game settings
//
//     FApplicationSettings::LoadFiles(Settings, Desc);
//     FApplicationSettings::Register(Settings, Desc, EngineSettings);
//     FApplicationSettings::ConnectRenderer(Settings, EngineSettings, *Renderer);
//     const TResult<FString> Layouts = FApplicationSettings::GetUserFile(Desc, "Layouts");
class FApplicationSettings final
{
public: // Functions
    FApplicationSettings() = delete;

    /** Loads the project's and the platform's settings files, the user's unless the run is automated or a Shipping build, and the command line into Settings. A broken file is reported and skipped */
    static void LoadFiles(class MSettings& Settings, const struct FApplicationDesc& Desc);

    /** Registers the engine's settings in Settings, into Out; a change of log.Level sets the log's level */
    static void Register(class MSettings& Settings, const struct FApplicationDesc& Desc, struct FEngineSettings& Out);

    /** Gives Renderer the values of the r. settings, then each later change of one to its own setter. Renderer must outlive the changes */
    static void ConnectRenderer(class MSettings& Settings, const struct FEngineSettings& Values, class MRenderer& Renderer);

    /** Gives Audio the values of the audio. settings, then each later change of one to its own setter. Audio must outlive the changes */
    static void ConnectAudio(class MSettings& Settings, const struct FEngineSettings& Values, class MAudio& Audio);

    /** Gives Debug the debug drawing that debug.Show names, now and after each change. Debug must outlive the changes */
    static void ConnectDebugDraw(class MSettings& Settings, const struct FEngineSettings& Values, class MDebugDraw& Debug);

    /** The user's file of Desc's program in the engine's user folder Folder, such as Settings or Layouts */
    [[nodiscard]] static TResult<FString> GetUserFile(const struct FApplicationDesc& Desc, FStringView Folder);

    /** Keeps which panels UI shows in the user's Layouts file, unless the run is automated; a file that cannot be used is reported and the panels start with their defaults */
    static void LoadLayouts(const struct FApplicationDesc& Desc, class MUIContext& UI);

    /** Sets Name to Value in Layer of Settings and saves the layer's file, when the run has one */
    [[nodiscard]] static TResult<void> SetSetting(class MSettings& Settings, FStringView Name, FStringView Value, ESettingLayer Layer);

    /** Takes Name's value out of Layer of Settings and saves the layer's file, when the run has one */
    [[nodiscard]] static TResult<void> ResetSetting(class MSettings& Settings, FStringView Name, ESettingLayer Layer);

    /** The struct of Types whose table the game settings file GameSettings of Registry holds; fails with the file's read error, or when its one table is not named after such a struct */
    [[nodiscard]] static TResult<const struct FStructInfo*> FindGameSettingsStruct(const class MAssetRegistry& Registry, const class MComponentRegistry& Types, FAssetId GameSettings);

    /** Reads the game settings file GameSettings of Registry into OutValues, an instance of Struct; a key that Struct does not have is a warning */
    [[nodiscard]] static TResult<void> ReadGameSettings(const class MAssetRegistry& Registry, FAssetId GameSettings, const struct FStructInfo& Struct, void* OutValues);

    /** Writes Values, an instance of Struct, into the game settings file GameSettings of Registry, as one table named after Struct */
    [[nodiscard]] static TResult<void> WriteGameSettings(const class MAssetRegistry& Registry, FAssetId GameSettings, const struct FStructInfo& Struct, const void* Values);

private:
    /** Sets the log's minimum level to the level named Name; nothing for another name */
    static void ApplyLogLevel(FStringView Name);
};
