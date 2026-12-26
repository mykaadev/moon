#include "Application/Libraries/LApplicationSettingsLibrary.h"

#include "Application/Types/FApplicationDesc.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"
#include "UI/Objects/MUIContext.h"
#include "World/DataFiles/Libraries/LDataFilesLibrary.h"

static constexpr FLogCategory LogApplication = FLogCategory("Application");

void LApplicationSettingsLibrary::LoadFiles(MSettingRegistry& Settings, const FApplicationDesc& Desc)
{
    const auto LoadFile = [&Settings](ESettingLayer Layer, const FString& Path)
    {
        if (const TResult<void> Loaded = Settings.LoadFile(Layer, Path); Loaded.IsError())
        {
            LLogLibrary::Warning(LogApplication, "{} The {} settings are skipped.", Loaded.GetError().Message, MSettingRegistry::GetLayerName(Layer));
        }
    };
    if (!Desc.ConfigDirectory.IsEmpty())
    {
        LoadFile(ESettingLayer::Project, LPathLibrary::Combine(Desc.ConfigDirectory, "Project.ini"));
        LoadFile(ESettingLayer::Platform, LPathLibrary::Combine(Desc.ConfigDirectory, FString::Format("Platforms/{}.ini", LPlatformPathsLibrary::GetPlatformName())));
    }

    // Automated runs read no file of a person, so they act the same everywhere
    if (!Desc.IsAutomated() && !Desc.PlayerSettingsFile.IsEmpty())
    {
        LoadPlayerFile(Settings, Desc.PlayerSettingsFile);
    }
#if !ENGINE_BUILD_SHIPPING
    else if (!Desc.IsAutomated())
    {
        if (const TResult<FString> UserFile = GetUserFile(Desc, "Settings"); UserFile.IsOk())
        {
            LoadFile(ESettingLayer::User, UserFile.GetValue());
        }
    }
#endif
    Settings.LoadCommandLine(Desc.CommandLine);
}

void LApplicationSettingsLibrary::LoadPlayerFile(MSettingRegistry& Settings, const FString& Path)
{
    const TResult<void> Loaded = Settings.LoadFile(ESettingLayer::User, Path);
    if (Loaded.IsOk())
    {
        return;
    }

    // A player does not correct a file, and the settings never write over one that cannot be read
    const FString Aside = LPathLibrary::Combine(LPathLibrary::GetDirectory(Path), FString::Format("{}.damaged.ini", LPathLibrary::GetBaseFileName(Path)));
    TResult<void> Moved = LFileSystemLibrary::DeleteFile(Aside);
    if (Moved.IsOk())
    {
        Moved = LFileSystemLibrary::Move(Path, Aside);
    }
    if (Moved.IsError())
    {
        LLogLibrary::Warning(LogApplication, "{} {} The game starts without the player's options, and does not save new ones.", Loaded.GetError().Message, Moved.GetError().Message);
        return;
    }
    LLogLibrary::Warning(LogApplication, "{} The game starts without the player's options, and the file is now '{}'.", Loaded.GetError().Message, Aside);
    static_cast<void>(Settings.LoadFile(ESettingLayer::User, Path));
}

void LApplicationSettingsLibrary::LoadLayouts(const FApplicationDesc& Desc, MUIContext& UI)
{
    if (Desc.IsAutomated())
    {
        return;
    }
    const TResult<FString> LayoutFile = GetUserFile(Desc, "Layouts");
    if (LayoutFile.IsError())
    {
        LLogLibrary::Warning(LogApplication, "{} The panels start with their defaults.", LayoutFile.GetError().Message);
        return;
    }
    if (const TResult<void> Loaded = UI.SetSettingsFile(LayoutFile.GetValue()); Loaded.IsError())
    {
        LLogLibrary::Warning(LogApplication, "{} The panels start with their defaults.", Loaded.GetError().Message);
    }
}

TResult<FString> LApplicationSettingsLibrary::GetUserFile(const FApplicationDesc& Desc, FStringView Folder)
{
    const TResult<FString> UserData = LPlatformPathsLibrary::GetEngineUserDirectory();
    ENGINE_RETURN_IF_ERROR(UserData);
    const FString& Name = Desc.UserFileName.IsEmpty() ? Desc.Title : Desc.UserFileName;
    return LPathLibrary::Combine(UserData.GetValue(), FString::Format("{}/{}.ini", Folder, Name));
}

TResult<const FStructInfo*> LApplicationSettingsLibrary::FindGameSettingsStruct(const MAssetRegistry& Registry, const MComponentRegistry& Types, FAssetId GameSettings)
{
    if (!GameSettings.IsValid())
    {
        return MakeError("The project names no game settings file.");
    }
    const TResult<FString> File = Registry.FindFile(GameSettings, FAssetsAssetTypes::Data);
    ENGINE_RETURN_IF_ERROR(File);
    const TResult<FString> Text = LAssetFileLibrary::LoadText(File.GetValue());
    ENGINE_RETURN_IF_ERROR(Text);
    return LDataFilesLibrary::FindStruct(Types, *Text, *File);
}

TResult<void> LApplicationSettingsLibrary::ReadGameSettings(const MAssetRegistry& Registry, FAssetId GameSettings, const FStructInfo& Struct, void* OutValues)
{
    if (!GameSettings.IsValid())
    {
        return MakeError("The project names no game settings file.");
    }
    const TResult<FString> File = Registry.FindFile(GameSettings, FAssetsAssetTypes::Data);
    ENGINE_RETURN_IF_ERROR(File);
    const TResult<FString> Text = LAssetFileLibrary::LoadText(File.GetValue());
    ENGINE_RETURN_IF_ERROR(Text);
    return LDataFilesLibrary::Read(Struct, OutValues, *Text, *File);
}

TResult<void> LApplicationSettingsLibrary::WriteGameSettings(const MAssetRegistry& Registry, FAssetId GameSettings, const FStructInfo& Struct, const void* Values)
{
    if (!GameSettings.IsValid())
    {
        return MakeError("The project names no game settings file.");
    }
    const TResult<FString> File = Registry.FindFile(GameSettings, FAssetsAssetTypes::Data);
    ENGINE_RETURN_IF_ERROR(File);
    ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Registry.FindAsset(GameSettings)));
    const TResult<FString> Before = LAssetFileLibrary::LoadText(*File);
    return LAssetFileLibrary::SaveData(*File, LDataFilesLibrary::Write(Struct, Values, Before.IsOk() ? FStringView(*Before) : FStringView()));
}
