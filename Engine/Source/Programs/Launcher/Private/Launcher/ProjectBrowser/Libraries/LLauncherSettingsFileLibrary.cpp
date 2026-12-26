#include "Launcher/ProjectBrowser/Libraries/LLauncherSettingsFileLibrary.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Toml/Libraries/LTomlWriterLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"

static constexpr FLogCategory LogLauncherSettings = FLogCategory("Launcher");

FLauncherSettings LLauncherSettingsFileLibrary::Load(FStringView FilePath)
{
    FLauncherSettings Settings;
    if (!LFileSystemLibrary::IsFile(FilePath))
    {
        return Settings;
    }

    const TResult<FTomlNode> Root = FTomlNode::ReadFile(FilePath);
    if (Root.IsError())
    {
        LLogLibrary::Warning(LogLauncherSettings, "Ignoring the launcher settings: {}", Root.GetError().Message);
        return Settings;
    }

    Settings.RecentProjects = Root.GetValue()["RecentProjects"].GetStrings();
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

TResult<void> LLauncherSettingsFileLibrary::Save(const FLauncherSettings& Settings, FStringView FilePath)
{
    FString Text = LTomlWriterLibrary::Line("RecentProjects", LTomlWriterLibrary::Strings(Settings.RecentProjects));
    Text += LTomlWriterLibrary::Line("LastNewProjectFolder", LTomlWriterLibrary::String(Settings.LastNewProjectFolder));
    Text += LTomlWriterLibrary::Line("BuildConfiguration", LTomlWriterLibrary::String(Settings.BuildConfiguration));
    Text += LTomlWriterLibrary::Table("OpenedTimes");
    for (const FString& Project : Settings.RecentProjects)
    {
        if (const int64* const Seconds = Settings.OpenedTimes.Find(Project))
        {
            Text += LTomlWriterLibrary::Line(Project, LTomlWriterLibrary::Integer(*Seconds));
        }
    }

    return LFileSystemLibrary::WriteTextFile(FilePath, Text);
}

void LLauncherSettingsFileLibrary::AddRecentProject(FLauncherSettings& Settings, FStringView ProjectFile, int64 OpenedAt)
{
    const FString Normalized = LPathLibrary::Normalize(ProjectFile);
    Settings.RecentProjects.Remove(Normalized);
    Settings.RecentProjects.Insert(Normalized, 0);
    Settings.OpenedTimes.Add(Normalized, OpenedAt);
    while (Settings.RecentProjects.Num() > FLauncherSettings::MaxRecentProjects)
    {
        Settings.OpenedTimes.Remove(Settings.RecentProjects.Pop());
    }
}

void LLauncherSettingsFileLibrary::RemoveRecentProject(FLauncherSettings& Settings, FStringView ProjectFile)
{
    const FString Normalized = LPathLibrary::Normalize(ProjectFile);
    Settings.RecentProjects.Remove(Normalized);
    Settings.OpenedTimes.Remove(Normalized);
}
