#include "Platform/Libraries/LCodeEditorLibrary.h"

#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Platform/Libraries/LPlatformShellLibrary.h"
#include "Platform/Objects/MProcess.h"

void LCodeEditorLibrary::Register(MSettingRegistry& Settings)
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

TResult<FString> LCodeEditorLibrary::OpenLine(const MSettingRegistry& Settings, FStringView File, int32 Line)
{
    const FString Place = FString::Format("{}:{}", LPathLibrary::GetFileName(File), Line);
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
    ENGINE_RETURN_IF_ERROR(LPlatformShellLibrary::OpenFile(File));
    return FString::Format("Opened {}, but not at its line. {}", Place, Started.GetError().Message);
}

TResult<FString> LCodeEditorLibrary::OpenSolution(const MSettingRegistry& Settings, FStringView Solution)
{
    const FString Name = LPathLibrary::GetFileName(Solution);
    const FString Folder = LPathLibrary::GetDirectory(Solution);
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
    if (Editor == Automatic && LPlatformShellLibrary::HasProgramFor("sln"))
    {
        ENGINE_RETURN_IF_ERROR(LPlatformShellLibrary::OpenFile(Solution));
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
    return FString::Format("Opened {} in {}.", Chosen == VsCode ? LPathLibrary::GetFileName(Folder) : Name, Chosen);
}

FString LCodeEditorLibrary::GetName(const MSettingRegistry& Settings)
{
    const FString Editor = GetEditor(Settings);
    if (Editor == Command)
    {
        const TArray<FString> Words = GetWords(GetCommand(Settings));
        return Words.IsEmpty() ? FString(Command) : LPathLibrary::GetFileName(Words[0]);
    }
    if (Editor != Automatic)
    {
        return Editor;
    }
    const FString Found = FindFirstInstalled();
    return Found.IsEmpty() ? FString("the program of the system") : Found;
}

TArray<FString> LCodeEditorLibrary::GetWords(FStringView CommandLine)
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

TArray<FString> LCodeEditorLibrary::GetLineArguments(FStringView Editor, FStringView File, int32 Line)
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

FString LCodeEditorLibrary::GetEditor(const MSettingRegistry& Settings)
{
    const TSetting<FString> Setting = Settings.Find<FString>(EditorSetting);
    return Setting.IsValid() ? Setting.Get() : FString(Automatic);
}

FString LCodeEditorLibrary::GetCommand(const MSettingRegistry& Settings)
{
    const TSetting<FString> Setting = Settings.Find<FString>(CommandSetting);
    return Setting.IsValid() ? Setting.Get() : FString();
}

FString LCodeEditorLibrary::FindFirstInstalled()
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

FString LCodeEditorLibrary::FindProgram(FStringView Editor)
{
    const FString Local = LSystemLibrary::GetEnvironmentValue("LOCALAPPDATA");
    const FString Programs = LSystemLibrary::GetEnvironmentValue("ProgramFiles");
    TArray<FString> Places;
    if (Editor == Rider)
    {
        Places = {LPathLibrary::Combine(Local, "Programs/Rider/bin/rider64.exe"), FindInFolders(LPathLibrary::Combine(Programs, "JetBrains"), "bin/rider64.exe")};
    }
    else if (Editor == VisualStudio)
    {
        // Program Files/Microsoft Visual Studio/<version>/<edition>/Common7/IDE
        const TResult<TArray<FString>> Versions = LFileSystemLibrary::ListDirectories(LPathLibrary::Combine(Programs, "Microsoft Visual Studio"));
        for (int32 Index = Versions.IsOk() ? Versions->Num() - 1 : -1; Index >= 0; --Index)
        {
            Places.Add(FindInFolders((*Versions)[Index], "Common7/IDE/devenv.exe"));
        }
    }
    else if (Editor == VsCode)
    {
        Places = {LPathLibrary::Combine(Local, "Programs/Microsoft VS Code/Code.exe"), LPathLibrary::Combine(Programs, "Microsoft VS Code/Code.exe")};
    }
    for (const FString& Place : Places)
    {
        if (!Place.IsEmpty() && LFileSystemLibrary::IsFile(Place))
        {
            return Place;
        }
    }
    return FString();
}

FString LCodeEditorLibrary::FindInFolders(FStringView Directory, FStringView Inside)
{
    const TResult<TArray<FString>> Folders = LFileSystemLibrary::ListDirectories(Directory);
    for (int32 Index = Folders.IsOk() ? Folders->Num() - 1 : -1; Index >= 0; --Index)
    {
        const FString Place = LPathLibrary::Combine((*Folders)[Index], Inside);
        if (LFileSystemLibrary::IsFile(Place))
        {
            return Place;
        }
    }
    return FString();
}

TResult<void> LCodeEditorLibrary::Launch(TArray<FString> Arguments)
{
    FProcessDesc Desc;
    Desc.Arguments = MoveTemp(Arguments);
    return MProcess::Launch(Desc);
}
