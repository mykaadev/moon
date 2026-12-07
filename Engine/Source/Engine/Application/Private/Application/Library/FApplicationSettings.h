#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"

// Reads an application's settings: the project's, the platform's and the user's files, the
// command line, the engine's own settings, and the project's game settings
//
//     FApplicationSettings::LoadFiles(Settings, Desc);
//     FApplicationSettings::Register(Settings, Desc, EngineSettings, Renderer, Audio, Session);
//     const TResult<FString> Layouts = FApplicationSettings::GetUserFile(Desc, "Layouts");
class FApplicationSettings final
{
public: // Functions
    FApplicationSettings() = delete;

    /** Loads the project's and the platform's settings files, the user's unless the run is automated or a Shipping build, and the command line into Settings. A broken file is reported and skipped */
    static void LoadFiles(class MSettings& Settings, const struct FApplicationDesc& Desc);

    /** Registers the engine's settings in Settings, into Out; each change of an r., an audio. or the debug.Show setting goes to Renderer, Audio or the debug drawing of Session once they exist. All must outlive the settings */
    static void Register(class MSettings& Settings, const struct FApplicationDesc& Desc, struct FEngineSettings& Out, const TUniquePtr<class MRenderer>& Renderer, const TUniquePtr<class MAudio>& Audio, class MSession& Session);

    /** Gives Renderer the values of the r. settings */
    static void ApplyToRenderer(const struct FEngineSettings& Values, class MRenderer& Renderer);

    /** Gives Audio the values of the audio. settings */
    static void ApplyToAudio(const struct FEngineSettings& Values, class MAudio& Audio);

    /** The user's file of Desc's program in the engine's user folder Folder, such as Settings or Layouts */
    [[nodiscard]] static TResult<FString> GetUserFile(const struct FApplicationDesc& Desc, FStringView Folder);

    /** Keeps which panels UI shows in the user's Layouts file, unless the run is automated; a file that cannot be used is reported and the panels start with their defaults */
    static void LoadLayouts(const struct FApplicationDesc& Desc, class MUIContext& UI);

    /** Sets Name to Value in the user's layer of Settings and saves the user's file, when the run has one */
    [[nodiscard]] static TResult<void> SetUserSetting(class MSettings& Settings, FStringView Name, FStringView Value);

    /** Reads the game settings file GameSettings of Registry into OutValues, an instance of Struct; a key that Struct does not have is a warning */
    [[nodiscard]] static TResult<void> ReadGameSettings(const class MAssetRegistry& Registry, FAssetId GameSettings, const struct FStructInfo& Struct, void* OutValues);

private:
    /** The names log.Level takes, from the least important level to the most */
    [[nodiscard]] static TArray<FString> GetLogLevelNames();

    /** Sets the log's minimum level to the level named Name; nothing for another name */
    static void ApplyLogLevel(FStringView Name);
};
