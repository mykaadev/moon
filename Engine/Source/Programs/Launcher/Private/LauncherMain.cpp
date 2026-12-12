#include "Application/Library/FApplicationCommandLine.h"
#include "Application/MApplication.h"
#include "AssetImport/Library/FAssetImporter.h"
#include "Assets/MAssetKinds.h"
#include "CoreMinimal.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "MLauncher.h"
#include "Misc/MCommandLine.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "Platform/Library/FPlatformPaths.h"
#include "Projects/Library/FProjects.h"

static constexpr FLogCategory LogLauncherMain{"Launcher"};

// What the launcher does from the command line, without a window
class FLauncherCommandLine final
{
public: // Functions
    FLauncherCommandLine() = delete;

    /** Creates the project that -NewProject, -Location and -Template describe. Returns the process exit code */
    static int32 CreateProject(const MCommandLine& CommandLine, FStringView EngineDirectory)
    {
        const FString Name = CommandLine.GetValue("NewProject").Get("");
        const FString Location = CommandLine.GetValue("Location").Get(FFileSystem::GetCurrentDirectory());
        const FString TemplateName = CommandLine.GetValue("Template").Get("Blank");

        const TResult<TArray<FProjectTemplate>> Templates = FProjects::FindTemplates(FPath::Combine(EngineDirectory, "Templates"));
        if (Templates.IsError())
        {
            FLog::Error(LogLauncherMain, "{}", Templates.GetError().Message);
            return 1;
        }

        const FProjectTemplate* const Template = Templates->FindByPredicate(
            [&TemplateName](const FProjectTemplate& Candidate)
        {
            return Candidate.Name.Equals(TemplateName, ECaseSensitivity::Insensitive);
        });
        if (Template == nullptr)
        {
            FLog::Error(LogLauncherMain, "There is no template named '{}'. Check the folders in the Templates folder of the engine.", TemplateName);
            return 1;
        }

        const TResult<FString> ProjectFile = FProjects::CreateFromTemplate(*Template, Name, FPath::MakeAbsolute(Location), EngineDirectory);
        if (ProjectFile.IsError())
        {
            FLog::Error(LogLauncherMain, "{}", ProjectFile.GetError().Message);
            return 1;
        }

        FLog::Info(LogLauncherMain, "Created '{}'.", ProjectFile.GetValue());
        return 0;
    }

    /** Gives the new content files of the project that -ImportContent names their .meta files. Returns the process exit code */
    static int32 ImportContent(const MCommandLine& CommandLine)
    {
        const FString ProjectFile = FPath::MakeAbsolute(CommandLine.GetValue("ImportContent").Get(""));
        if (!FFileSystem::IsFile(ProjectFile))
        {
            FLog::Error(LogLauncherMain, "-ImportContent needs the path of a .project file, for example -ImportContent=Projects/MoonMiner/MoonMiner.project.");
            return 1;
        }

        // The modules register their asset kinds, as at a program's start
        MRegistries Registries;
        MModule::RegisterAll(MModule::CreateLinked(), Registries);
        const TResult<int32> Imported = FAssetImporter::ImportNewFiles(FPath::Combine(FPath::GetDirectory(ProjectFile), "Content"), Registries.Get<MAssetKinds>());
        if (Imported.IsError())
        {
            FLog::Error(LogLauncherMain, "{}", Imported.GetError().Message);
            return 1;
        }

        FLog::Info(LogLauncherMain, "Imported {} new content file(s).", Imported.GetValue());
        return 0;
    }
};

/**
 * The launcher entry point
 *
 * Command-line options:
 *   -Verbose               show verbose log messages
 *   -NoSettings            do not read or write the settings file of the launcher
 *   -ExitAfterFrames=N     quit after N frames, for smoke tests
 *   -Screenshot=File       with -ExitAfterFrames, save the last frame as a PNG image
 *
 * Without a window:
 *   -NewProject=Name       create a project, then exit
 *   -Location=Folder       where -NewProject creates it (default: the current folder)
 *   -Template=Name         which template -NewProject uses (default: Blank)
 *   -ImportContent=File    give the new content files of the project File their .meta files, then exit
 */
int main(int ArgumentCount, char** Arguments)
{
    const MCommandLine CommandLine = MCommandLine::Parse(ArgumentCount, Arguments);
    if (CommandLine.HasFlag("Verbose"))
    {
        FLog::SetMinimumLevel(ELogLevel::Verbose);
    }

    // The launcher is in <Engine>/Binaries/<Configuration>
    const FString EngineDirectory = FPath::Normalize(FPath::Combine(FPlatformPaths::GetExecutableDirectory(), "../.."));
    if (!FFileSystem::IsFile(FPath::Combine(EngineDirectory, "CMake/EngineSettings.cmake")))
    {
        FLog::Error(LogLauncherMain, "Cannot find the engine folder next to the launcher (looked in '{}'). Run the launcher from <Engine>/Binaries/<Configuration>.", EngineDirectory);
        return 1;
    }

    if (CommandLine.HasFlag("NewProject"))
    {
        return FLauncherCommandLine::CreateProject(CommandLine, EngineDirectory);
    }
    if (CommandLine.HasFlag("ImportContent"))
    {
        return FLauncherCommandLine::ImportContent(CommandLine);
    }

    FApplicationDesc Desc;
    Desc.Title = "Project Browser";
    Desc.DeveloperTools = EDeveloperTools::None;
    Desc.WindowWidth = 1100;
    Desc.WindowHeight = 720;

    const TUniquePtr<MApplication> Application = FApplicationCommandLine::CreateApplication(Desc, CommandLine);
    if (!Application.IsValid())
    {
        return 1;
    }

    FString SettingsPath;
    if (!CommandLine.HasFlag("NoSettings"))
    {
        const TResult<FString> UserData = FPlatformPaths::GetUserDataDirectory("Engine");
        if (UserData.IsOk())
        {
            SettingsPath = FPath::Combine(UserData.GetValue(), "Launcher.toml");
        }
        else
        {
            FLog::Warning(LogLauncherMain, "{} Recent projects will not be remembered.", UserData.GetError().Message);
        }
    }

    MLauncher Launcher(EngineDirectory, SettingsPath);
    return Application->Run(Launcher);
}
