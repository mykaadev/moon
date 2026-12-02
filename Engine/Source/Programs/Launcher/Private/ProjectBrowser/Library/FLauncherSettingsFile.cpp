#include "ProjectBrowser/Library/FLauncherSettingsFile.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"

#include <toml.hpp>

#include <optional>
#include <sstream>
#include <string>

static constexpr FLogCategory LogLauncherSettings{"Launcher"};

FLauncherSettings FLauncherSettingsFile::Load(FStringView FilePath)
{
    FLauncherSettings Settings;
    if (!FFileSystem::IsFile(FilePath))
    {
        return Settings;
    }

    const TResult<FString> Text = FFileSystem::ReadTextFile(FilePath);
    if (Text.IsError())
    {
        FLog::Warning(LogLauncherSettings, "{}", Text.GetError().Message);
        return Settings;
    }

    const toml::parse_result Parsed = toml::parse(Text.GetValue().ToStdString(), FString(FilePath).ToStdString());
    if (!Parsed)
    {
        FLog::Warning(LogLauncherSettings, "Ignoring '{}', because line {} is not valid: {}.", FilePath,
            Parsed.error().source().begin.line, Parsed.error().description());
        return Settings;
    }

    const toml::table& Root = Parsed.table();
    if (const toml::array* const Recent = Root["RecentProjects"].as_array())
    {
        for (const toml::node& Entry : *Recent)
        {
            if (const std::optional<std::string> Path = Entry.value<std::string>())
            {
                Settings.RecentProjects.Add(FString(*Path));
            }
        }
    }
    if (const toml::table* const Opened = Root["OpenedTimes"].as_table())
    {
        for (const auto& [Path, Seconds] : *Opened)
        {
            if (const std::optional<int64_t> Value = Seconds.value<int64_t>())
            {
                Settings.OpenedTimes.Add(FString(std::string(Path.str())), static_cast<int64>(*Value));
            }
        }
    }
    Settings.LastNewProjectFolder = FString(Root["LastNewProjectFolder"].value_or(std::string()));
    Settings.BuildConfiguration = FString(Root["BuildConfiguration"].value_or(std::string("Development")));
    return Settings;
}

TResult<void> FLauncherSettingsFile::Save(const FLauncherSettings& Settings, FStringView FilePath)
{
    toml::array Recent;
    for (const FString& Project : Settings.RecentProjects)
    {
        Recent.push_back(Project.ToStdString());
    }

    toml::table Opened;
    for (const FString& Project : Settings.RecentProjects)
    {
        if (const int64* const Seconds = Settings.OpenedTimes.Find(Project))
        {
            Opened.insert(Project.ToStdString(), static_cast<int64_t>(*Seconds));
        }
    }

    const toml::table Root{
        {"RecentProjects", Recent},
        {"OpenedTimes", Opened},
        {"LastNewProjectFolder", Settings.LastNewProjectFolder.ToStdString()},
        {"BuildConfiguration", Settings.BuildConfiguration.ToStdString()},
    };

    std::ostringstream Stream;
    Stream << toml::toml_formatter(Root, toml::format_flags::allow_unicode_strings) << '\n';

    if (const TResult<void> Created = FFileSystem::CreateDirectories(FPath::GetDirectory(FilePath)); Created.IsError())
    {
        return Created;
    }
    return FFileSystem::WriteTextFile(FilePath, FString(Stream.str()));
}

void FLauncherSettingsFile::AddRecentProject(FLauncherSettings& Settings, FStringView ProjectFile, int64 OpenedAt)
{
    const FString Normalized = FPath::Normalize(ProjectFile);
    Settings.RecentProjects.Remove(Normalized);
    Settings.RecentProjects.Insert(Normalized, 0);
    Settings.OpenedTimes.Add(Normalized, OpenedAt);
    while (Settings.RecentProjects.Num() > FLauncherSettings::MaxRecentProjects)
    {
        Settings.OpenedTimes.Remove(Settings.RecentProjects.Pop());
    }
}

void FLauncherSettingsFile::RemoveRecentProject(FLauncherSettings& Settings, FStringView ProjectFile)
{
    const FString Normalized = FPath::Normalize(ProjectFile);
    Settings.RecentProjects.Remove(Normalized);
    Settings.OpenedTimes.Remove(Normalized);
}
