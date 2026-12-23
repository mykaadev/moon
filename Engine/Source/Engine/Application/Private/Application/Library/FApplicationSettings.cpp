#include "Application/Library/FApplicationSettings.h"

#include "Application/Data/FApplicationDesc.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/Library/FAssetFile.h"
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
        LoadFile(ESettingLayer::Project, FPath::Combine(Desc.ConfigDirectory, "Project.ini"));
        LoadFile(ESettingLayer::Platform, FPath::Combine(Desc.ConfigDirectory, FString::Format("Platforms/{}.ini", FPlatformPaths::GetPlatformName())));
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

void FApplicationSettings::LoadPlayerFile(MSettings& Settings, const FString& Path)
{
    const TResult<void> Loaded = Settings.LoadFile(ESettingLayer::User, Path);
    if (Loaded.IsOk())
    {
        return;
    }

    // A player does not correct a file, and the settings never write over one that cannot be read
    const FString Aside = FPath::Combine(FPath::GetDirectory(Path), FString::Format("{}.damaged.ini", FPath::GetBaseFileName(Path)));
    TResult<void> Moved = FFileSystem::DeleteFile(Aside);
    if (Moved.IsOk())
    {
        Moved = FFileSystem::Move(Path, Aside);
    }
    if (Moved.IsError())
    {
        FLog::Warning(LogApplication, "{} {} The game starts without the player's options, and does not save new ones.", Loaded.GetError().Message, Moved.GetError().Message);
        return;
    }
    FLog::Warning(LogApplication, "{} The game starts without the player's options, and the file is now '{}'.", Loaded.GetError().Message, Aside);
    static_cast<void>(Settings.LoadFile(ESettingLayer::User, Path));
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

TResult<FString> FApplicationSettings::GetUserFile(const FApplicationDesc& Desc, FStringView Folder)
{
    const TResult<FString> UserData = FPlatformPaths::GetEngineUserDirectory();
    ENGINE_RETURN_IF_ERROR(UserData);
    const FString& Name = Desc.UserFileName.IsEmpty() ? Desc.Title : Desc.UserFileName;
    return FPath::Combine(UserData.GetValue(), FString::Format("{}/{}.ini", Folder, Name));
}

TResult<const FStructInfo*> FApplicationSettings::FindGameSettingsStruct(const MAssetRegistry& Registry, const MComponentRegistry& Types, FAssetId GameSettings)
{
    if (!GameSettings.IsValid())
    {
        return MakeError("The project names no game settings file.");
    }
    const TResult<FString> File = Registry.FindFile(GameSettings, FAssetsAssetTypes::Data);
    ENGINE_RETURN_IF_ERROR(File);
    const TResult<FString> Text = FAssetFile::LoadText(File.GetValue());
    ENGINE_RETURN_IF_ERROR(Text);
    return FDataFiles::FindStruct(Types, *Text, *File);
}

TResult<void> FApplicationSettings::ReadGameSettings(const MAssetRegistry& Registry, FAssetId GameSettings, const FStructInfo& Struct, void* OutValues)
{
    if (!GameSettings.IsValid())
    {
        return MakeError("The project names no game settings file.");
    }
    const TResult<FString> File = Registry.FindFile(GameSettings, FAssetsAssetTypes::Data);
    ENGINE_RETURN_IF_ERROR(File);
    const TResult<FString> Text = FAssetFile::LoadText(File.GetValue());
    ENGINE_RETURN_IF_ERROR(Text);
    return FDataFiles::Read(Struct, OutValues, *Text, *File);
}

TResult<void> FApplicationSettings::WriteGameSettings(const MAssetRegistry& Registry, FAssetId GameSettings, const FStructInfo& Struct, const void* Values)
{
    if (!GameSettings.IsValid())
    {
        return MakeError("The project names no game settings file.");
    }
    const TResult<FString> File = Registry.FindFile(GameSettings, FAssetsAssetTypes::Data);
    ENGINE_RETURN_IF_ERROR(File);
    ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Registry.FindAsset(GameSettings)));
    const TResult<FString> Before = FAssetFile::LoadText(*File);
    return FAssetFile::SaveData(*File, FDataFiles::Write(Struct, Values, Before.IsOk() ? FStringView(*Before) : FStringView()));
}
