#include "Misc/CommandLine.h"

FCommandLine FCommandLine::Parse(int32 ArgumentCount, const char* const* Arguments)
{
    FCommandLine CommandLine;

    // The first argument is the path of the program itself
    for (int32 Index = 1; Index < ArgumentCount; ++Index)
    {
        FStringView Argument = Arguments[Index];
        if (!Argument.StartsWith("-"))
        {
            continue;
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
            CommandLine.Entries.Add(MoveTemp(Entry));
        }
    }

    return CommandLine;
}

bool FCommandLine::HasFlag(FStringView Name) const
{
    return Find(Name) != nullptr;
}

TOptional<FString> FCommandLine::GetValue(FStringView Name) const
{
    const FEntry* const Entry = Find(Name);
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

const FCommandLine::FEntry* FCommandLine::Find(FStringView Name) const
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
