#include "Strings/Library/FTextFormat.h"

#include "Strings/Library/FPluralRules.h"

// The option for every value that no other option fits
static constexpr FStringView OtherOption = "other";

FString FTextFormat::Format(FStringView Text, FStringView Language, const TFunction<TOptional<FTextValue>(FStringView)>& FindValue)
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

TArray<FTextPiece> FTextFormat::Split(FStringView Text)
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

TArray<FTextFormat::FOption> FTextFormat::ReadOptions(FStringView Options)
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

TOptional<FStringView> FTextFormat::Choose(FStringView Options, FStringView Value, FStringView Language)
{
    const FStringView Group = FPluralRules::GetGroup(Language, Value);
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

TArray<FString> FTextFormat::GetPlaceholders(FStringView Text)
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

TArray<FString> FTextFormat::FindMistakes(FStringView Text)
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

void FTextFormat::AddChoiceMistakes(const FTextPiece& Piece, TArray<FString>& Mistakes)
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
