#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// Reads an application's settings from all its sources
class LApplicationSettingsLibrary final
{
public: // Functions
    LApplicationSettingsLibrary() = delete;

    /** Loads the settings files and command line into Settings */
    static void LoadFiles(class MSettingRegistry& Settings, const struct FApplicationDesc& Desc);

    /** The user's file of Desc's program in the user folder Folder */
    [[nodiscard]] static TResult<FString> GetUserFile(const struct FApplicationDesc& Desc, FStringView Folder);

    /** Loads the user's panel layouts unless the run is automated */
    static void LoadLayouts(const struct FApplicationDesc& Desc, class MUIContext& UI);

    /** Finds the struct whose table the game settings file holds */
    [[nodiscard]] static TResult<const struct FStructInfo*> FindGameSettingsStruct(const class MAssetRegistry& Registry, const class MComponentRegistry& Types, FAssetId GameSettings);

    /** Reads the game settings file into OutValues, an instance of Struct; unknown keys warn */
    [[nodiscard]] static TResult<void> ReadGameSettings(const class MAssetRegistry& Registry, FAssetId GameSettings, const struct FStructInfo& Struct, void* OutValues);

    /** Writes Values, an instance of Struct, to the game settings file */
    [[nodiscard]] static TResult<void> WriteGameSettings(const class MAssetRegistry& Registry, FAssetId GameSettings, const struct FStructInfo& Struct, const void* Values);

private:
    /** Loads the player's options from Path; a damaged file goes aside, so that the game can save new ones */
    static void LoadPlayerFile(class MSettingRegistry& Settings, const FString& Path);
};
