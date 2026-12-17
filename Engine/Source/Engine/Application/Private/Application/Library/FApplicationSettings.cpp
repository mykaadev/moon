#include "Application/Library/FApplicationSettings.h"

#include "Application/Data/FApplicationDesc.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetRegistry.h"
#include "DataFiles/Library/FDataFiles.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Reflection/Library/FReflection.h"
#include "Settings/MSettings.h"
#include "UI/MUIContext.h"

static constexpr FLogCategory LogApplication = FLogCategory("Application");

void FApplicationSettings::LoadFiles(MSettings& Settings, const FApplicationDesc& Desc)
{
    const auto LoadFile = [&Settings](ESettingLayer Layer, const FString& Path)
    {
        if (const TResult<void> Loaded = Settings.LoadFile(Layer, Path); Loaded.IsError())
        {
            FLog::Warning(LogApplication, "{} The {} settings are skipped.", Loaded.GetError().Message, MSettings::GetLayerName(Layer));
        }
    };
    if (!Desc.ConfigDirectory.IsEmpty())
    {
        LoadFile(ESettingLayer::Project, FPath::Combine(Desc.ConfigDirectory, "Project.toml"));
        LoadFile(ESettingLayer::Platform, FPath::Combine(Desc.ConfigDirectory, FString::Format("Platforms/{}.toml", FPlatformPaths::GetPlatformName())));
    }
#if !ENGINE_BUILD_SHIPPING
    // Shipping builds skip user development settings
    if (!Desc.IsAutomated())
    {
        if (const TResult<FString> UserFile = GetUserFile(Desc, "Settings"); UserFile.IsOk())
        {
            LoadFile(ESettingLayer::User, UserFile.GetValue());
        }
    }
#endif
    Settings.LoadCommandLine(Desc.CommandLine);
}

void FApplicationSettings::LoadLayouts(const FApplicationDesc& Desc, MUIContext& UI)
{
    if (Desc.IsAutomated())
    {
        return;
    }
    const TResult<FString> LayoutFile = GetUserFile(Desc, "Layouts");
    if (LayoutFile.IsError())
    {
        FLog::Warning(LogApplication, "{} The panels start with their defaults.", LayoutFile.GetError().Message);
        return;
    }
    if (const TResult<void> Loaded = UI.SetSettingsFile(LayoutFile.GetValue()); Loaded.IsError())
    {
        FLog::Warning(LogApplication, "{} The panels start with their defaults.", Loaded.GetError().Message);
    }
}

TResult<void> FApplicationSettings::SetSetting(MSettings& Settings, FStringView Name, FStringView Value, ESettingLayer Layer)
{
    ENGINE_RETURN_IF_ERROR(Settings.SetValue(Name, Value, Layer));

    // Automated runs have no user file, and keep the change for this run only
    if (Settings.GetFile(Layer).IsEmpty())
    {
        return {};
    }
    return Settings.SaveFile(Layer);
}

TResult<void> FApplicationSettings::ResetSetting(MSettings& Settings, FStringView Name, ESettingLayer Layer)
{
    Settings.ResetValue(Name, Layer);
    if (Settings.GetFile(Layer).IsEmpty())
    {
        return {};
    }
    return Settings.SaveFile(Layer);
}

TResult<FString> FApplicationSettings::GetUserFile(const FApplicationDesc& Desc, FStringView Folder)
{
    const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory("Engine");
    ENGINE_RETURN_IF_ERROR(UserData);
    const FString& Name = Desc.UserFileName.IsEmpty() ? Desc.Title : Desc.UserFileName;
    return FPath::Combine(UserData.GetValue(), FString::Format("{}/{}.toml", Folder, Name));
}

TResult<const FStructInfo*> FApplicationSettings::FindGameSettingsStruct(const MAssetRegistry& Registry, const MComponentRegistry& Types, FAssetId GameSettings)
{
    if (!GameSettings.IsValid())
    {
        return MakeError("The project names no game settings file.");
    }
    const TResult<FString> File = Registry.FindSourcePath(GameSettings, FAssetsAssetTypes::Data);
    ENGINE_RETURN_IF_ERROR(File);
    const TResult<FString> Text = FFileSystem::ReadTextFile(File.GetValue());
    ENGINE_RETURN_IF_ERROR(Text);
    return FDataFiles::FindStruct(Types, *Text, *File);
}

TResult<void> FApplicationSettings::ReadGameSettings(const MAssetRegistry& Registry, FAssetId GameSettings, const FStructInfo& Struct, void* OutValues)
{
    if (!GameSettings.IsValid())
    {
        return MakeError("The project names no game settings file.");
    }
    const TResult<FString> File = Registry.FindSourcePath(GameSettings, FAssetsAssetTypes::Data);
    ENGINE_RETURN_IF_ERROR(File);
    const TResult<FString> Text = FFileSystem::ReadTextFile(File.GetValue());
    ENGINE_RETURN_IF_ERROR(Text);
    return FDataFiles::Read(Struct, OutValues, *Text, *File);
}

TResult<void> FApplicationSettings::WriteGameSettings(const MAssetRegistry& Registry, FAssetId GameSettings, const FStructInfo& Struct, const void* Values)
{
    if (!GameSettings.IsValid())
    {
        return MakeError("The project names no game settings file.");
    }
    const TResult<FString> File = Registry.FindSourcePath(GameSettings, FAssetsAssetTypes::Data);
    ENGINE_RETURN_IF_ERROR(File);
    ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Registry.FindAsset(GameSettings)));
    const TResult<FString> Before = FFileSystem::ReadTextFile(*File);
    return FFileSystem::WriteTextFile(*File, FDataFiles::Write(Struct, Values, Before.IsOk() ? FStringView(*Before) : FStringView()));
}
