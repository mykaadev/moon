#include "Localization/Libraries/LTestLanguageLibrary.h"

#include "Core/Strings/Libraries/LTextFormatLibrary.h"

// Letters, and the same with an accent. All are in Latin-1, which almost every font has
static constexpr FStringView PlainLetters = "ACEINOUYaceinouy";
static constexpr FStringView AccentedLetters[] = {"Å", "Ç", "É", "Î", "Ñ", "Ö", "Û", "Ý", "å", "ç", "é", "î", "ñ", "ö", "û", "ý"};

// What makes a text longer, a third of its letters and the spaces between
static constexpr FStringView Filling[] = {" ", "å", "é", "î", "ö", "û"};

FString LTestLanguageLibrary::Translate(FStringView Source)
{
    if (Source.IsEmpty())
    {
        return FString();
    }
    FString Text = "[";
    int32 Letters = 0;
    for (const FTextPiece& Piece : LTextFormatLibrary::Split(Source))
    {
        if (Piece.bPlaceholder)
        {
            Text += Piece.Text;
            continue;
        }
        for (const char Character : Piece.Text)
        {
            const int32 Letter = PlainLetters.FindChar(Character);
            Text += Letter == IndexNone ? FStringView(&Character, 1) : AccentedLetters[Letter];
            Letters += LCharLibrary::IsAlphaNumeric(Character) ? 1 : 0;
        }
    }

    for (int32 Added = 0; Letters > 0 && Added <= (Letters + 2) / 3; ++Added)
    {
        Text += Filling[Added % std::size(Filling)];
    }
    return Text + "]";
}
