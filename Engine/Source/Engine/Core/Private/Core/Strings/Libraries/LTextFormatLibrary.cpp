#include "Core/Strings/Libraries/LTextFormatLibrary.h"

#include "Core/Strings/Libraries/LPluralRulesLibrary.h"

// The option for every value that no other option fits
static constexpr FStringView OtherOption = "other";

// The options that only a choice by number has
static constexpr FStringView PluralOptions[] = {"zero", "one", "two", "few", "many"};

// The numbers up to this one are of each plural group that a language has for whole numbers, but for the one of millions
static constexpr int32 HighestExample = 30;

FString LTextFormatLibrary::Format(FStringView Text, FStringView Language, const TFunction<TOptional<FTextValue>(FStringView)>& FindValue)
{
    FString Out;
    for (const FTextPiece& Piece : Split(Text))
    {
        const TOptional<FTextValue> Value = Piece.bPlaceholder ? FindValue(Piece.Name) : TOptional<FTextValue>();
        if (!Value.IsSet())
        {
            Out.Append(Piece.Text);
            continue;
        }
        const FString& Decider = Value->Form.IsEmpty() ? Value->Words : Value->Form;
        Out.Append(Piece.Options.IsEmpty() ? FStringView(Value->Words) : Choose(Piece.Options, Decider, Language).Get(Piece.Text));
    }
    return Out;
}

TArray<FTextPiece> LTextFormatLibrary::Split(FStringView Text)
{
    TArray<FTextPiece> Pieces;
    FStringView Rest = Text;
    while (!Rest.IsEmpty())
    {
        const int32 Open = Rest.FindChar('{');
        const int32 Length = Open == IndexNone ? IndexNone : Rest.RightChop(Open).FindChar('}');
        FTextPiece Words;
        Words.Text = Length == IndexNone ? Rest : Rest.Left(Open);
        if (!Words.Text.IsEmpty())
        {
            Pieces.Add(Words);
        }
        if (Length == IndexNone)
        {
            break;
        }
        const FStringView Inside = Rest.Mid(Open + 1, Length - 1);
        const int32 Bar = Inside.FindChar('|');
        FTextPiece Placeholder;
        Placeholder.Text = Rest.Mid(Open, Length + 1);
        Placeholder.bPlaceholder = true;
        Placeholder.Name = Bar == IndexNone ? Inside : Inside.Left(Bar);
        Placeholder.Options = Bar == IndexNone ? FStringView() : Inside.RightChop(Bar);
        Pieces.Add(Placeholder);
        Rest = Rest.RightChop(Open + Length + 1);
    }
    return Pieces;
}

TArray<LTextFormatLibrary::FOption> LTextFormatLibrary::ReadOptions(FStringView Options)
{
    TArray<FOption> Read;
    FStringView Rest = Options;
    while (!Rest.IsEmpty())
    {
        // Each option starts with its bar
        Rest = Rest.RightChop(1);
        const int32 End = Rest.FindChar('|');
        const FStringView Whole = End == IndexNone ? Rest : Rest.Left(End);
        const int32 Colon = Whole.FindChar(':');
        FOption Option;
        Option.Name = Colon == IndexNone ? FStringView() : Whole.Left(Colon).TrimStartAndEnd();
        Option.Words = Colon == IndexNone ? Whole : Whole.RightChop(Colon + 1);
        Read.Add(Option);
        Rest = End == IndexNone ? FStringView() : Rest.RightChop(End);
    }
    return Read;
}

TOptional<FStringView> LTextFormatLibrary::Choose(FStringView Options, FStringView Value, FStringView Language)
{
    const FStringView Group = LPluralRulesLibrary::GetGroup(Language, Value);
    const TArray<FOption> Read = ReadOptions(Options);
    for (const FStringView Wanted : {Value, Group, OtherOption})
    {
        const FOption* const Found = Wanted.IsEmpty() ? nullptr : Read.FindByPredicate([Wanted](const FOption& Option)
        {
            return Option.Name == Wanted;
        });
        if (Found != nullptr)
        {
            return Found->Words;
        }
    }
    return {};
}

TArray<FString> LTextFormatLibrary::GetPlaceholders(FStringView Text)
{
    TArray<FString> Names;
    for (const FTextPiece& Piece : Split(Text))
    {
        if (Piece.bPlaceholder)
        {
            Names.AddUnique(FString(Piece.Name));
        }
    }
    return Names;
}

TArray<FString> LTextFormatLibrary::FindMistakes(FStringView Text)
{
    TArray<FString> Mistakes;
    for (const FTextPiece& Piece : Split(Text))
    {
        if (!Piece.bPlaceholder)
        {
            if (Piece.Text.Contains("{"))
            {
                Mistakes.Add(FString("A { has no } after it."));
            }
            if (Piece.Text.Contains("}"))
            {
                Mistakes.Add(FString("A } has no { before it."));
            }
            continue;
        }
        if (Piece.Text.RightChop(1).Contains("{"))
        {
            Mistakes.Add(FString::Format("{} has a second {{. Close the first one, or take it out.", Piece.Text));
        }
        if (Piece.Name.TrimStartAndEnd().IsEmpty())
        {
            Mistakes.Add(FString::Format("{} has no name, such as {{Count}}.", Piece.Text));
        }
        if (!Piece.Options.IsEmpty())
        {
            AddChoiceMistakes(Piece, Mistakes);
        }
    }
    return Mistakes;
}

TArray<FString> LTextFormatLibrary::FindTranslationMistakes(FStringView Source, FStringView Translation, FStringView Language)
{
    const TArray<FString> SourceMistakes = FindMistakes(Source);
    TArray<FString> Mistakes = FindMistakes(Translation);
    Mistakes.RemoveAll([&SourceMistakes](const FString& Mistake)
    {
        return SourceMistakes.Contains(Mistake);
    });
    const TArray<FString> SourceNames = GetPlaceholders(Source);
    const TArray<FString> Names = GetPlaceholders(Translation);
    for (const FString& Name : SourceNames)
    {
        if (!Names.Contains(Name))
        {
            Mistakes.Add(FString::Format("{{{}}} is not in the translation.", Name));
        }
    }
    for (const FString& Name : Names)
    {
        if (!SourceNames.Contains(Name))
        {
            Mistakes.Add(FString::Format("{{{}}} is not in the source text.", Name));
        }
    }

    // Either text can tell that a choice goes by a number
    TArray<FString> PluralNames;
    AddPluralNames(Source, PluralNames);
    AddPluralNames(Translation, PluralNames);
    for (const FTextPiece& Piece : Split(Translation))
    {
        if (!Piece.Options.IsEmpty() && PluralNames.Contains(FString(Piece.Name)))
        {
            AddMissingGroups(Piece, Language, Mistakes);
        }
    }
    return Mistakes;
}

bool LTextFormatLibrary::HasWords(FStringView Text)
{
    for (const FTextPiece& Piece : Split(Text))
    {
        if (Piece.bPlaceholder)
        {
            if (!Piece.Options.IsEmpty())
            {
                return true;
            }
            continue;
        }
        for (const char Character : Piece.Text)
        {
            // The bytes of every letter outside of ASCII are above it
            if (LCharLibrary::IsAlpha(Character) || static_cast<uint8>(Character) >= 0x80)
            {
                return true;
            }
        }
    }
    return false;
}

void LTextFormatLibrary::AddPluralNames(FStringView Text, TArray<FString>& Names)
{
    for (const FTextPiece& Piece : Split(Text))
    {
        for (const FOption& Option : ReadOptions(Piece.Options))
        {
            for (const FStringView Plural : PluralOptions)
            {
                if (Option.Name == Plural)
                {
                    Names.AddUnique(FString(Piece.Name));
                }
            }
        }
    }
}

void LTextFormatLibrary::AddMissingGroups(const FTextPiece& Piece, FStringView Language, TArray<FString>& Mistakes)
{
    const TArray<FOption> Options = ReadOptions(Piece.Options);
    TArray<FStringView> Missing;
    for (int32 Number = 0; Number <= HighestExample; ++Number)
    {
        const FString Digits = FString::Format("{}", Number);
        const FStringView Group = LPluralRulesLibrary::GetGroup(Language, Digits);
        const bool bHas = Options.ContainsByPredicate([&Digits, Group](const FOption& Option)
        {
            return Option.Name == Digits || Option.Name == Group;
        });

        // FindMistakes tells a choice without other
        if (!bHas && Group != OtherOption && !Missing.Contains(Group))
        {
            Missing.Add(Group);
            Mistakes.Add(FString::Format("{} has no option {}, which a number such as {} takes in this language.", Piece.Text, Group, Number));
        }
    }
}

void LTextFormatLibrary::AddChoiceMistakes(const FTextPiece& Piece, TArray<FString>& Mistakes)
{
    TArray<FStringView> Names;
    for (const FOption& Option : ReadOptions(Piece.Options))
    {
        if (Option.Name.IsEmpty())
        {
            Mistakes.Add(FString::Format("{} has the option '{}' without a name, such as one:{}.", Piece.Text, Option.Words, Option.Words));
        }
        else if (Names.Contains(Option.Name))
        {
            Mistakes.Add(FString::Format("{} has two options named {}.", Piece.Text, Option.Name));
        }
        Names.Add(Option.Name);
    }
    if (!Names.Contains(OtherOption))
    {
        Mistakes.Add(FString::Format("{} has no option other, which every other value takes.", Piece.Text));
    }
}
