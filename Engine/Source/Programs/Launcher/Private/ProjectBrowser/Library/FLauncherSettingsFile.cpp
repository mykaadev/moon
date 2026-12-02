#include "ProjectBrowser/Library/FLauncherSettingsFile.h"
#include "Toml/Library/FTomlWriter.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"

#include <toml.hpp>

#include <optional>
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
    FString Text = FTomlWriter::Line("RecentProjects", FTomlWriter::Strings(Settings.RecentProjects));
    Text += FTomlWriter::Line("LastNewProjectFolder", FTomlWriter::String(Settings.LastNewProjectFolder));
    Text += FTomlWriter::Line("BuildConfiguration", FTomlWriter::String(Settings.BuildConfiguration));
    Text += FTomlWriter::Table("OpenedTimes");
    for (const FString& Project : Settings.RecentProjects)
    {
        if (const int64* const Seconds = Settings.OpenedTimes.Find(Project))
        {
            Text += FTomlWriter::Line(Project, FTomlWriter::Integer(*Seconds));
        }
    }

    if (const TResult<void> Created = FFileSystem::CreateDirectories(FPath::GetDirectory(FilePath)); Created.IsError())
    {
        return Created;
    }
    return FFileSystem::WriteTextFile(FilePath, Text);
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
