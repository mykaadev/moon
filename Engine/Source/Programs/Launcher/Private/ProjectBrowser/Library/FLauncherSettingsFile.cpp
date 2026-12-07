#include "ProjectBrowser/Library/FLauncherSettingsFile.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Toml/FTomlNode.h"
#include "Toml/Library/FTomlWriter.h"

static constexpr FLogCategory LogLauncherSettings{"Launcher"};

FLauncherSettings FLauncherSettingsFile::Load(FStringView FilePath)
{
    FLauncherSettings Settings;
    if (!FFileSystem::IsFile(FilePath))
    {
        return Settings;
    }

    const TResult<FTomlNode> Root = FTomlNode::ReadFile(FilePath);
    if (Root.IsError())
    {
        FLog::Warning(LogLauncherSettings, "Ignoring the launcher settings: {}", Root.GetError().Message);
        return Settings;
    }

    for (const FTomlNode& Entry : Root.GetValue()["RecentProjects"].GetItems())
    {
        if (const TOptional<FString> Path = Entry.GetString())
        {
            Settings.RecentProjects.Add(Path.GetValue());
        }
    }
    const FTomlNode Opened = Root.GetValue()["OpenedTimes"];
    for (const FString& Path : Opened.GetKeys())
    {
        if (const TOptional<int64> Seconds = Opened[Path].GetInteger())
        {
            Settings.OpenedTimes.Add(Path, Seconds.GetValue());
        }
    }
    Settings.LastNewProjectFolder = Root.GetValue()["LastNewProjectFolder"].GetString().Get(FString());
    Settings.BuildConfiguration = Root.GetValue()["BuildConfiguration"].GetString().Get(Settings.BuildConfiguration);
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
