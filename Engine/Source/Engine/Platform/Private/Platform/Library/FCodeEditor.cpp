#include "Platform/Library/FCodeEditor.h"

#include "FileSystem/Library/FPath.h"
#include "Platform/Library/FPlatformShell.h"
#include "Platform/MProcess.h"

TResult<FString> FCodeEditor::Open(FStringView CommandLine, FStringView File, int32 Line)
{
    const FString Place = FString::Format("{}:{}", FPath::GetFileName(File), Line);
    FProcessDesc Desc;
    Desc.WorkingDirectory = FString();
    for (const FString& Word : GetWords(CommandLine))
    {
        Desc.Arguments.Add(Word.Replace("{File}", File).Replace("{Line}", FString::Format("{}", Line)));
    }
    const TResult<void> Started = MProcess::Launch(Desc);
    if (!Started.IsError())
    {
        return FString::Format("Opened {} in {}.", Place, GetName(CommandLine));
    }

    ENGINE_RETURN_IF_ERROR(FPlatformShell::OpenFile(File));
    return FString::Format("Opened {}, but not at its line. {}", Place, Started.GetError().Message);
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

FString FCodeEditor::GetName(FStringView CommandLine)
{
    const TArray<FString> Words = GetWords(CommandLine);
    return Words.IsEmpty() ? FString() : FString(FPath::GetFileName(Words[0]));
}
