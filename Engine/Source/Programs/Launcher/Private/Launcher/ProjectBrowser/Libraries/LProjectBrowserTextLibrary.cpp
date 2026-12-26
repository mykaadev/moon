#include "Launcher/ProjectBrowser/Libraries/LProjectBrowserTextLibrary.h"

#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"

FOutputView LProjectBrowserTextLibrary::GetOutput(const FProjectBrowserData& Data)
{
    FOutputView Output;
    if (Data.OpenTask.IsValid())
    {
        Output.Progress = Data.OpenTask->GetProgress();
        Output.bCanCancel = Data.OpenTask->IsBuilding();
        switch (Data.OpenTask->GetState())
        {
        case EBuildState::Building:
            Output.State = FString::Format("Building {} ({})…", LPathLibrary::GetFileName(Data.OpenTask->GetProjectDirectory()), Data.OpenTask->GetConfiguration());
            Output.StateTone = EUITone::Normal;
            break;
        case EBuildState::Succeeded:
        case EBuildState::Launched:
            Output.State = Data.OpenTask->GetTarget() == EBuildTarget::Editor ? "Build succeeded · editor started" : "Build succeeded · game started";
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
    return Output;
}

EUITone LProjectBrowserTextLibrary::GetLineTone(FStringView Line)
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

FString LProjectBrowserTextLibrary::GetBuildCommand(const FProjectBrowserData& Data, const FProjectEntry& Project)
{
    TArray<FString> Arguments = MProjectBuildTask::GetBuildArguments(Data.EngineDirectory, Project.Directory, Data.Settings.BuildConfiguration);
    for (FString& Argument : Arguments)
    {
        // cmd.exe takes a / for the start of an option, and PowerShell reads both
        Argument = ShortenPath(Data, Argument).Replace("/", "\\");
        if (Argument.Contains(" "))
        {
            // Without quotes, a shell cuts a folder at its first space
            Argument = FString::Format("\"{}\"", Argument);
        }
    }
    return FString::Join(Arguments, " ");
}

FString LProjectBrowserTextLibrary::GetCreateCommand(const FProjectBrowserData& Data)
{
    // With \ for cmd.exe, as in the build command
    const FString Program = LPathLibrary::Combine(Data.EngineDirectory, FString::Format("Binaries/{}/Launcher", Data.Settings.BuildConfiguration));
    const FString Launcher = ShortenPath(Data, Program).Replace("/", "\\");
    const FStringView Template = Data.Templates.IsValidIndex(Data.SelectedTemplate) ? FStringView(Data.Templates[Data.SelectedTemplate].Name) : FStringView("Blank");
    const FString Name = Data.NewProjectName.IsEmpty() ? FString("MyGame") : Data.NewProjectName;
    return FString::Format("{} -NewProject={} \"-Location={}\" \"-Template={}\"", Launcher, Name, LPathLibrary::Normalize(Data.NewProjectFolder), Template);
}

FString LProjectBrowserTextLibrary::GetNewProjectTree(const FProjectBrowserData& Data)
{
    static constexpr int32 ContentPrefixLength = FStringView("Content/").Len();
    const FString Name = Data.NewProjectName.IsEmpty() ? FString("MyGame") : Data.NewProjectName;
    TArray<FString> Paths;
    if (Data.Templates.IsValidIndex(Data.SelectedTemplate))
    {
        for (const FString& File : Data.Templates[Data.SelectedTemplate].Files)
        {
            // The content is told by its folders: what is in them has ids for names
            const int32 InContent = File.StartsWith("Content/") ? File.View().RightChop(ContentPrefixLength).FindChar('/') : IndexNone;
            Paths.AddUnique(InContent == IndexNone ? File.Replace("__ProjectName__", Name) : File.Left(ContentPrefixLength + InContent + 1));
        }
    }
    Paths.Sort();
    FString Tree = Name + "/";
    AppendTree(Tree, Paths, "");
    return Tree;
}

void LProjectBrowserTextLibrary::AppendTree(FString& Tree, const TArray<FString>& Paths, FStringView Indent)
{
    // Paths are sorted, so the paths under one folder sit together
    int32 Index = 0;
    while (Index < Paths.Num())
    {
        const int32 Slash = Paths[Index].View().FindChar('/');
        const FString Entry = Slash == IndexNone ? Paths[Index] : Paths[Index].Left(Slash);
        const FString Folder = Entry + "/";
        TArray<FString> Children;
        int32 Next = Index;
        while (Next < Paths.Num() && (Paths[Next] == Entry || Paths[Next].StartsWith(Folder)))
        {
            if (Paths[Next] != Entry && Paths[Next] != Folder)
            {
                Children.Add(Paths[Next].RightChop(Folder.Len()));
            }
            ++Next;
        }
        const bool bLast = Next == Paths.Num();
        Tree += FString::Format("\n{}{}{}", Indent, bLast ? "└─ " : "├─ ", Slash == IndexNone ? Entry : Folder);
        AppendTree(Tree, Children, FString::Format("{}{}", Indent, bLast ? "   " : "│  "));
        Index = Next;
    }
}

FString LProjectBrowserTextLibrary::ShortenPath(const FProjectBrowserData& Data, FStringView Path)
{
    const FString Root = LPathLibrary::Normalize(LPathLibrary::Combine(Data.EngineDirectory, ".."));
    const FString Prefix = Root + "/";
    if (Path.StartsWith(Prefix))
    {
        return FString(Path.RightChop(Prefix.Len()));
    }
    return FString(Path);
}

FString LProjectBrowserTextLibrary::FormatOpenedTime(int64 OpenedAt)
{
    if (OpenedAt <= 0)
    {
        return "—";
    }

    // Days are counted in local time, so "Yesterday" means the calendar day before today
    const FLocalTime Opened = LSystemLibrary::ToLocalTime(OpenedAt);
    const int64 Days = LSystemLibrary::ToLocalTime(LSystemLibrary::GetUnixSeconds()).DayNumber - Opened.DayNumber;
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

FString LProjectBrowserTextLibrary::GetInitials(FStringView Name)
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
