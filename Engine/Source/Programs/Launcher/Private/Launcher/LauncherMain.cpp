#include "Application/Libraries/LApplicationCommandLineLibrary.h"
#include "Application/Objects/MApplication.h"
#include "Core/CoreMinimal.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Types/FCommandLine.h"
#include "Launcher/Objects/MLauncher.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"
#include "Platform/Libraries/LPlatformShellLibrary.h"
#include "Projects/Libraries/LProjectsLibrary.h"

static constexpr FLogCategory LogLauncherMain = FLogCategory("Launcher");

// What the launcher does from the command line, without a window
class LLauncherCommandLineLibrary final
{
public: // Functions
    LLauncherCommandLineLibrary() = delete;

    /** Creates the project that -NewProject, -Location and -Template describe */
    static int32 CreateProject(const FCommandLine& CommandLine, FStringView EngineDirectory)
    {
        const FString Name = CommandLine.GetValue("NewProject").Get("");
        const FString Location = CommandLine.GetValue("Location").Get(LFileSystemLibrary::GetCurrentDirectory());
        const FString TemplateName = CommandLine.GetValue("Template").Get("Blank");

        const TResult<TArray<FProjectTemplate>> Templates = LProjectsLibrary::FindTemplates(LPathLibrary::Combine(EngineDirectory, "Templates"));
        if (Templates.IsError())
        {
            LLogLibrary::Error(LogLauncherMain, "{}", Templates.GetError().Message);
            return 1;
        }

        const FProjectTemplate* const Template = Templates->FindByPredicate(
            [&TemplateName](const FProjectTemplate& Candidate)
        {
            return Candidate.Name.Equals(TemplateName, ECaseSensitivity::Insensitive);
        });
        if (Template == nullptr)
        {
            LLogLibrary::Error(LogLauncherMain, "There is no template named '{}'. Check the folders in the Templates folder of the engine.", TemplateName);
            return 1;
        }

        const TResult<FString> ProjectFile = LProjectsLibrary::CreateFromTemplate(*Template, Name, LPathLibrary::MakeAbsolute(Location), EngineDirectory);
        if (ProjectFile.IsError())
        {
            LLogLibrary::Error(LogLauncherMain, "{}", ProjectFile.GetError().Message);
            return 1;
        }

        LLogLibrary::Info(LogLauncherMain, "Created '{}'.", ProjectFile.GetValue());
        return 0;
    }
};

/** The launcher entry point */
int main(int ArgumentCount, char** Arguments)
{
    const FCommandLine CommandLine = FCommandLine::FromMain(ArgumentCount, Arguments);
    if (CommandLine.HasFlag("Verbose"))
    {
        LLogLibrary::SetMinimumLevel(ELogLevel::Verbose);
    }

    // The launcher is in <Engine>/Binaries/<Configuration>
    const FString EngineDirectory = LPathLibrary::Normalize(LPathLibrary::Combine(LPlatformPathsLibrary::GetExecutableDirectory(), "../.."));
    if (!LFileSystemLibrary::IsFile(LPathLibrary::Combine(EngineDirectory, "Version.txt")))
    {
        LLogLibrary::Error(LogLauncherMain, "Cannot find the engine folder next to the launcher (looked in '{}'). Run the launcher from <Engine>/Binaries/<Configuration>.", EngineDirectory);
        return 1;
    }

    if (CommandLine.HasFlag("NewProject"))
    {
        return LLauncherCommandLineLibrary::CreateProject(CommandLine, EngineDirectory);
    }

    FApplicationDesc Desc;
    Desc.Title = "Project Browser";
    Desc.DeveloperTools = EDeveloperTools::None;
    Desc.WindowWidth = 1100;
    Desc.WindowHeight = 720;

    const TUniquePtr<MApplication> Application = LApplicationCommandLineLibrary::CreateApplication(Desc, CommandLine);
    if (!Application.IsValid())
    {
        return 1;
    }

    FString SettingsPath;
    if (!CommandLine.HasFlag("NoSettings"))
    {
        const TResult<FString> UserData = LPlatformPathsLibrary::GetEngineUserDirectory();
        if (UserData.IsOk())
        {
            SettingsPath = LPathLibrary::Combine(UserData.GetValue(), "Launcher.ini");
        }
        else
        {
            LLogLibrary::Warning(LogLauncherMain, "{} Recent projects will not be remembered.", UserData.GetError().Message);
        }
    }

    // A double click on a .project file opens it, with the engine whose launcher ran last
    if (!SettingsPath.IsEmpty())
    {
        if (const TResult<void> Opens = LPlatformShellLibrary::OpenFilesWithThisProgram(FProjectDescriptor::FileExtension, "Moon project", "-Project"); Opens.IsError())
        {
            LLogLibrary::Warning(LogLauncherMain, "{}", Opens.GetError().Message);
        }
    }

    const TOptional<FString> ProjectFile = CommandLine.GetValue("Project");
    MLauncher Launcher(EngineDirectory, SettingsPath, ProjectFile.IsSet() ? LPathLibrary::MakeAbsolute(*ProjectFile) : FString());
    return Application->Run(Launcher);
}
