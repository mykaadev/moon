#include "Core/Misc/Types/FCommandLine.h"

#include "Core/Strings/Libraries/LWideTextLibrary.h"

#if defined(_WIN32)
    #include <corecrt_startup.h>
    #include <cstdlib>
#endif

FCommandLine FCommandLine::FromMain([[maybe_unused]] int32 ArgumentCount, [[maybe_unused]] const char* const* Arguments)
{
#if defined(_WIN32)
    // Those of main are in the code page of the computer. The C library also splits the line in UTF-16, by the same rules
    _configure_wide_argv(_crt_argv_unexpanded_arguments);
    FCommandLine CommandLine;
    for (int32 Index = 1; Index < __argc; ++Index)
    {
        CommandLine.AddArgument(LWideTextLibrary::ToUtf8(__wargv[Index]));
    }
    return CommandLine;
#else
    return Parse(ArgumentCount, Arguments);
#endif
}

FCommandLine FCommandLine::Parse(int32 ArgumentCount, const char* const* Arguments)
{
    FCommandLine CommandLine;

    // The first argument is the path of the program itself
    for (int32 Index = 1; Index < ArgumentCount; ++Index)
    {
        CommandLine.AddArgument(Arguments[Index]);
    }

    return CommandLine;
}

void FCommandLine::AddArguments(FStringView Text)
{
    for (const FString& Argument : FString(Text).Split(" ", true))
    {
        AddArgument(Argument.View());
    }
}

void FCommandLine::AddArgument(FStringView Argument)
{
    if (!Argument.StartsWith("-"))
    {
        Words.Emplace(Argument);
        return;
    }
    Argument = Argument.RightChop(Argument.StartsWith("--") ? 2 : 1);

    FEntry Entry;
    const int32 EqualsIndex = Argument.FindChar('=');
    if (EqualsIndex == IndexNone)
    {
        Entry.Name = FString(Argument);
    }
    else
    {
        Entry.Name = FString(Argument.Left(EqualsIndex));
        Entry.Value = FString(Argument.RightChop(EqualsIndex + 1));
        Entry.bHasValue = true;
    }

    if (!Entry.Name.IsEmpty())
    {
        Entries.Add(MoveTemp(Entry));
    }
}

bool FCommandLine::HasFlag(FStringView Name) const
{
    return FindOption(Name) != nullptr;
}

TOptional<FString> FCommandLine::GetValue(FStringView Name) const
{
    const FEntry* const Entry = FindOption(Name);
    if (Entry == nullptr || !Entry->bHasValue)
    {
        return {};
    }
    return Entry->Value;
}

TOptional<int64> FCommandLine::GetInt(FStringView Name) const
{
    const TOptional<FString> Text = GetValue(Name);
    if (!Text.IsSet())
    {
        return {};
    }
    return Text->ToInt64();
}

const FCommandLine::FEntry* FCommandLine::FindOption(FStringView Name) const
{
    for (int32 Index = Entries.Num() - 1; Index >= 0; --Index)
    {
        if (Entries[Index].Name.Equals(Name, ECaseSensitivity::Insensitive))
        {
            return &Entries[Index];
        }
    }
    return nullptr;
}

TArray<FString> FCommandLine::GetNames() const
{
    TArray<FString> Names;
    for (const FEntry& Entry : Entries)
    {
        Names.Add(Entry.Name);
    }
    return Names;
}
