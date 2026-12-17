#include "Misc/MCommandLine.h"

MCommandLine MCommandLine::Parse(int32 ArgumentCount, const char* const* Arguments)
{
    MCommandLine CommandLine;

    // The first argument is the path of the program itself
    for (int32 Index = 1; Index < ArgumentCount; ++Index)
    {
        CommandLine.AddArgument(Arguments[Index]);
    }

    return CommandLine;
}

void MCommandLine::AddArguments(FStringView Text)
{
    for (const FString& Argument : FString(Text).Split(" ", true))
    {
        AddArgument(Argument.View());
    }
}

void MCommandLine::AddArgument(FStringView Argument)
{
    if (!Argument.StartsWith("-"))
    {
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

bool MCommandLine::HasFlag(FStringView Name) const
{
    return FindOption(Name) != nullptr;
}

TOptional<FString> MCommandLine::GetValue(FStringView Name) const
{
    const FEntry* const Entry = FindOption(Name);
    if (Entry == nullptr || !Entry->bHasValue)
    {
        return {};
    }
    return Entry->Value;
}

TOptional<int64> MCommandLine::GetInt(FStringView Name) const
{
    const TOptional<FString> Text = GetValue(Name);
    if (!Text.IsSet())
    {
        return {};
    }
    return Text->ToInt64();
}

const MCommandLine::FEntry* MCommandLine::FindOption(FStringView Name) const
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

TArray<FString> MCommandLine::GetNames() const
{
    TArray<FString> Names;
    for (const FEntry& Entry : Entries)
    {
        Names.Add(Entry.Name);
    }
    return Names;
}
