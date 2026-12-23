#include "Platform/Library/FCodeEditor.h"

#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/Library/FSystem.h"
#include "Platform/Library/FPlatformShell.h"
#include "Platform/MProcess.h"
#include "Settings/MSettings.h"

void FCodeEditor::Register(MSettings& Settings)
{
    FSettingDesc EditorDesc;
    EditorDesc.Name = FString(EditorSetting);
    EditorDesc.Description = "The program that opens code: Automatic opens a line in the first of Rider, Visual Studio and VS Code that is installed, and a project in the "
        "program for .sln files, or else in VS Code";
    EditorDesc.Section = FString("Editor");
    EditorDesc.Options = {FString(Automatic), FString(Rider), FString(VisualStudio), FString(VsCode), FString(Command)};
    EditorDesc.bPreference = true;
    static_cast<void>(Settings.Register<FString>(EditorDesc, FString(Automatic)));

    FSettingDesc CommandDesc;
    CommandDesc.Name = FString(CommandSetting);
    CommandDesc.Description = "For Command: the command line that opens code, where {File} and {Line} stand for the line";
    CommandDesc.Section = FString("Editor");
    CommandDesc.bPreference = true;
    static_cast<void>(Settings.Register<FString>(CommandDesc, FString("code --goto {File}:{Line}")));
}

TResult<FString> FCodeEditor::OpenLine(const MSettings& Settings, FStringView File, int32 Line)
{
    const FString Place = FString::Format("{}:{}", FPath::GetFileName(File), Line);
    FString Editor = GetEditor(Settings);
    Editor = Editor == Automatic ? FindFirstInstalled() : Editor;
    TArray<FString> Arguments = GetLineArguments(Editor, File, Line);
    if (Editor == Command)
    {
        for (const FString& Word : GetWords(GetCommand(Settings)))
        {
            Arguments.Add(Word.Replace("{File}", File).Replace("{Line}", FString::Format("{}", Line)));
        }
    }

    // Without the chosen editor, the system's program opens the file at its top
    const TResult<void> Started = Arguments.IsEmpty() ? MakeError("{} is not installed where it usually is.", Editor.IsEmpty() ? FString("No code editor") : Editor)
                                                      : Launch(MoveTemp(Arguments));
    if (!Started.IsError())
    {
        return FString::Format("Opened {} in {}.", Place, GetName(Settings));
    }
    ENGINE_RETURN_IF_ERROR(FPlatformShell::OpenFile(File));
    return FString::Format("Opened {}, but not at its line. {}", Place, Started.GetError().Message);
}

TResult<FString> FCodeEditor::OpenSolution(const MSettings& Settings, FStringView Solution)
{
    const FString Name = FPath::GetFileName(Solution);
    const FString Folder = FPath::GetDirectory(Solution);
    const FString Editor = GetEditor(Settings);
    if (Editor == Command)
    {
        TArray<FString> Arguments;
        for (const FString& Word : GetWords(GetCommand(Settings)))
        {
            Arguments.Add(Word.Replace("{File}", Solution).Replace("{Line}", "1"));
        }
        ENGINE_RETURN_IF_ERROR(Launch(MoveTemp(Arguments)));
        return FString::Format("Opened {} with your command.", Name);
    }

    // Automatic: the system's program for solutions, else the folder in VS Code
    if (Editor == Automatic && FPlatformShell::HasProgramFor("sln"))
    {
        ENGINE_RETURN_IF_ERROR(FPlatformShell::OpenFile(Solution));
        return FString::Format("Opened {}.", Name);
    }
    const FString Chosen = Editor == Automatic ? FString(VsCode) : Editor;
    const FString Program = FindProgram(Chosen);
    if (Program.IsEmpty())
    {
        return MakeError("{} is not installed where it usually is. Pick another code editor in Settings > Editor.",
            Editor == Automatic ? FString("No program opens .sln files, and VS Code") : Chosen);
    }
    ENGINE_RETURN_IF_ERROR(Launch(TArray<FString>({Program, Chosen == VsCode ? Folder : FString(Solution)})));
    return FString::Format("Opened {} in {}.", Chosen == VsCode ? FPath::GetFileName(Folder) : Name, Chosen);
}

FString FCodeEditor::GetName(const MSettings& Settings)
{
    const FString Editor = GetEditor(Settings);
    if (Editor == Command)
    {
        const TArray<FString> Words = GetWords(GetCommand(Settings));
        return Words.IsEmpty() ? FString(Command) : FPath::GetFileName(Words[0]);
    }
    if (Editor != Automatic)
    {
        return Editor;
    }
    const FString Found = FindFirstInstalled();
    return Found.IsEmpty() ? FString("the program of the system") : Found;
}

TArray<FString> FCodeEditor::GetWords(FStringView CommandLine)
{
    TArray<FString> Words;
    FString Word;
    bool bQuoted = false;
    for (int32 Index = 0; Index < CommandLine.Len(); ++Index)
    {
        const char Letter = CommandLine[Index];
        if (Letter == '"')
        {
            bQuoted = !bQuoted;
        }
        else if (Letter != ' ' || bQuoted)
        {
            Word.Append(CommandLine.Mid(Index, 1));
        }
        else if (!Word.IsEmpty())
        {
            Words.Add(MoveTemp(Word));
            Word = FString();
        }
    }
    if (!Word.IsEmpty())
    {
        Words.Add(MoveTemp(Word));
    }
    return Words;
}

TArray<FString> FCodeEditor::GetLineArguments(FStringView Editor, FStringView File, int32 Line)
{
    const FString Program = FindProgram(Editor);
    if (Program.IsEmpty())
    {
        return TArray<FString>();
    }
    if (Editor == Rider)
    {
        return TArray<FString>({Program, FString("--line"), FString::Format("{}", Line), FString(File)});
    }
    if (Editor == VisualStudio)
    {
        return TArray<FString>({Program, FString("/Edit"), FString(File), FString("/Command"), FString::Format("Edit.GoTo {}", Line)});
    }
    return TArray<FString>({Program, FString("--goto"), FString::Format("{}:{}", File, Line)});
}

FString FCodeEditor::GetEditor(const MSettings& Settings)
{
    const TSetting<FString> Setting = Settings.Find<FString>(EditorSetting);
    return Setting.IsValid() ? Setting.Get() : FString(Automatic);
}

FString FCodeEditor::GetCommand(const MSettings& Settings)
{
    const TSetting<FString> Setting = Settings.Find<FString>(CommandSetting);
    return Setting.IsValid() ? Setting.Get() : FString();
}

FString FCodeEditor::FindFirstInstalled()
{
    const FStringView Editors[] = {Rider, VisualStudio, VsCode};
    for (const FStringView Editor : Editors)
    {
        if (!FindProgram(Editor).IsEmpty())
        {
            return FString(Editor);
        }
    }
    return FString();
}

FString FCodeEditor::FindProgram(FStringView Editor)
{
    const FString Local = FSystem::GetEnvironmentValue("LOCALAPPDATA");
    const FString Programs = FSystem::GetEnvironmentValue("ProgramFiles");
    TArray<FString> Places;
    if (Editor == Rider)
    {
        Places = {FPath::Combine(Local, "Programs/Rider/bin/rider64.exe"), FindInFolders(FPath::Combine(Programs, "JetBrains"), "bin/rider64.exe")};
    }
    else if (Editor == VisualStudio)
    {
        // Program Files/Microsoft Visual Studio/<version>/<edition>/Common7/IDE
        const TResult<TArray<FString>> Versions = FFileSystem::ListDirectories(FPath::Combine(Programs, "Microsoft Visual Studio"));
        for (int32 Index = Versions.IsOk() ? Versions->Num() - 1 : -1; Index >= 0; --Index)
        {
            Places.Add(FindInFolders((*Versions)[Index], "Common7/IDE/devenv.exe"));
        }
    }
    else if (Editor == VsCode)
    {
        Places = {FPath::Combine(Local, "Programs/Microsoft VS Code/Code.exe"), FPath::Combine(Programs, "Microsoft VS Code/Code.exe")};
    }
    for (const FString& Place : Places)
    {
        if (!Place.IsEmpty() && FFileSystem::IsFile(Place))
        {
            return Place;
        }
    }
    return FString();
}

FString FCodeEditor::FindInFolders(FStringView Directory, FStringView Inside)
{
    const TResult<TArray<FString>> Folders = FFileSystem::ListDirectories(Directory);
    for (int32 Index = Folders.IsOk() ? Folders->Num() - 1 : -1; Index >= 0; --Index)
    {
        const FString Place = FPath::Combine((*Folders)[Index], Inside);
        if (FFileSystem::IsFile(Place))
        {
            return Place;
        }
    }
    return FString();
}

TResult<void> FCodeEditor::Launch(TArray<FString> Arguments)
{
    FProcessDesc Desc;
    Desc.Arguments = MoveTemp(Arguments);
    return MProcess::Launch(Desc);
}
