#include "ProjectBrowser/Library/FProjectBrowserText.h"

#include "FileSystem/Library/FPath.h"
#include "Misc/Library/FSystem.h"

FOutputView FProjectBrowserText::GetOutput(const FProjectBrowserData& Data)
{
    // The header: the state in its tone, and the progress
    FOutputView Output;
    if (Data.OpenTask.IsValid())
    {
        Output.Progress = Data.OpenTask->GetProgress();
        Output.bCanCancel = Data.OpenTask->IsBuilding();
        switch (Data.OpenTask->GetState())
        {
        case EBuildState::Building:
            Output.State = FString::Format("Building {} ({})\xE2\x80\xA6", FPath::GetFileName(Data.OpenTask->GetProjectDirectory()), Data.OpenTask->GetConfiguration());
            Output.StateTone = EUITone::Normal;
            break;
        case EBuildState::Succeeded:
        case EBuildState::Launched:
            Output.State = Data.OpenTask->GetTarget() == EBuildTarget::Editor ? "Build succeeded \xC2\xB7 editor started" : "Build succeeded \xC2\xB7 game started";
            Output.StateTone = EUITone::Ok;
            Output.BarTone = EUITone::Ok;
            Output.Progress = 1.0f;
            break;
        case EBuildState::Failed:
            Output.State = "Build failed";
            Output.StateTone = EUITone::Error;
            Output.BarTone = EUITone::Error;
            break;
        case EBuildState::Canceled:
            Output.State = "Canceled";
            Output.StateTone = EUITone::Warning;
            Output.BarTone = EUITone::Warning;
            break;
        }
    }

    // The lines, each in the tone of what it tells; a note while there are none
    if (!Data.OpenTask.IsValid() || Data.LogLines.IsEmpty())
    {
        if (Data.OutputNote.IsEmpty())
        {
            Output.Lines.Add({"Opening a project builds it first; the build output appears here.", EUITone::Faint});
        }
        else
        {
            Output.Lines.Add({Data.OutputNote, EUITone::Ok});
        }
    }
    for (const FString& Line : Data.LogLines)
    {
        Output.Lines.Add({Line, GetLineTone(Line)});
    }
    return Output;
}

EUITone FProjectBrowserText::GetLineTone(FStringView Line)
{
    if (Line.StartsWith("> ") || Line.StartsWith("$ "))
    {
        return EUITone::Accent;
    }
    if (Line.Contains("error", ECaseSensitivity::Insensitive) || Line.Contains("failed", ECaseSensitivity::Insensitive))
    {
        return EUITone::Error;
    }
    if (Line.Contains("warning", ECaseSensitivity::Insensitive))
    {
        return EUITone::Warning;
    }
    if (Line.Contains("succeeded", ECaseSensitivity::Insensitive) || Line.StartsWith("Started") || Line.StartsWith("Imported"))
    {
        return EUITone::Ok;
    }
    return Line.StartsWith("[") ? EUITone::Normal : EUITone::Muted;
}

FString FProjectBrowserText::GetBuildCommand(const FProjectBrowserData& Data, const FProjectEntry& Project)
{
    return FString::Format("{} {} --project {} --run", ShortenPath(Data, FPath::Combine(Data.EngineDirectory, "Build.sh")), Data.Settings.BuildConfiguration, ShortenPath(Data, Project.Directory));
}

FString FProjectBrowserText::GetCreateCommand(const FProjectBrowserData& Data)
{
    const FString Launcher = ShortenPath(Data, FPath::Combine(Data.EngineDirectory, FString::Format("Binaries/{}/Launcher", Data.Settings.BuildConfiguration)));
    const FStringView Template = Data.Templates.IsValidIndex(Data.SelectedTemplate) ? FStringView(Data.Templates[Data.SelectedTemplate].Name) : FStringView("Blank");
    const FString Name = Data.NewProjectName.IsEmpty() ? FString("MyGame") : Data.NewProjectName;
    return FString::Format("{} -NewProject={} -Location={} -Template={}", Launcher, Name, FPath::Normalize(Data.NewProjectFolder), Template);
}

FString FProjectBrowserText::GetNewProjectTree(const FProjectBrowserData& Data)
{
    const FString Name = Data.NewProjectName.IsEmpty() ? FString("MyGame") : Data.NewProjectName;
    return FString::Format(
        "{0}/\n"
        "\xE2\x94\x9C\xE2\x94\x80 {0}.project\n"
        "\xE2\x94\x9C\xE2\x94\x80 CMakeLists.txt\n"
        "\xE2\x94\x9C\xE2\x94\x80 CMakePresets.json\n"
        "\xE2\x94\x9C\xE2\x94\x80 Content/\n"
        "\xE2\x94\x94\xE2\x94\x80 Source/{0}/\n"
        "   \xE2\x94\x9C\xE2\x94\x80 CMakeLists.txt\n"
        "   \xE2\x94\x94\xE2\x94\x80 Private/Game/M{0}Game.h, .cpp   class M{0}Game",
        Name);
}

TArray<FToolchainLine> FProjectBrowserText::GetToolchain()
{
#if defined(__cpp_impl_reflection)
    static constexpr FStringView Reflection = "reflection on";
    static constexpr bool bReflection = true;
#else
    static constexpr FStringView Reflection = "reflection off";
    static constexpr bool bReflection = false;
#endif
    TArray<FToolchainLine> Lines;
    Lines.Add({FString::Format("GCC {}.{} \xC2\xB7 {}", __GNUC__, __GNUC_MINOR__, Reflection), bReflection});
    Lines.Add({FString::Format("CMake {} \xC2\xB7 {}", LAUNCHER_CMAKE_VERSION, LAUNCHER_CMAKE_GENERATOR), true});
    Lines.Add({FString(LAUNCHER_HAS_CCACHE ? "ccache found" : "ccache not found"), LAUNCHER_HAS_CCACHE != 0});
    return Lines;
}

FString FProjectBrowserText::ShortenPath(const FProjectBrowserData& Data, FStringView Path)
{
    const FString Root = FPath::Normalize(FPath::Combine(Data.EngineDirectory, ".."));
    const FString Prefix = Root + "/";
    if (Path.StartsWith(Prefix))
    {
        return FString(Path.RightChop(Prefix.Len()));
    }
    return FString(Path);
}

FString FProjectBrowserText::FormatOpenedTime(int64 OpenedAt)
{
    if (OpenedAt <= 0)
    {
        return "\xE2\x80\x94";
    }

    // Days are counted in local time, so "Yesterday" means the calendar day before today
    const FLocalTime Opened = FSystem::ToLocalTime(OpenedAt);
    const int64 Days = FSystem::ToLocalTime(FSystem::GetUnixSeconds()).DayNumber - Opened.DayNumber;
    if (Days <= 0)
    {
        return FString::Format("Today, {:02}:{:02}", Opened.Hour, Opened.Minute);
    }
    if (Days == 1)
    {
        return "Yesterday";
    }
    if (Days < 14)
    {
        return FString::Format("{} days ago", Days);
    }
    if (Days < 60)
    {
        return FString::Format("{} weeks ago", Days / 7);
    }
    return FString::Format("{} months ago", Days / 30);
}

FColor FProjectBrowserText::GetTileColor(FStringView Name)
{
    static constexpr uint32 Palette[] = {0x2C4A7A, 0x4A3A1C, 0x2E5A48, 0x4A2E5A, 0x5A2E36, 0x2E4F5A};
    uint64 Hash = 1469598103934665603ull;
    for (const char Character : Name)
    {
        Hash = (Hash ^ static_cast<uint8>(Character)) * 1099511628211ull;
    }
    return FColor::FromHex(Palette[Hash % 6]);
}

FString FProjectBrowserText::GetInitials(FStringView Name)
{
    FString Initials;
    for (int32 Index = 0; Index < Name.Len() && Initials.Len() < 2; ++Index)
    {
        const char Character = Name[Index];
        const bool bUpper = Character >= 'A' && Character <= 'Z';
        if (Index == 0 || bUpper)
        {
            Initials.AppendChar(Character);
        }
    }
    return Initials.ToUpper();
}
