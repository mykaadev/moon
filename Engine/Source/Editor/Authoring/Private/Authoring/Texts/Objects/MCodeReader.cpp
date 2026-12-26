#include "Authoring/Texts/Objects/MCodeReader.h"

// The escapes of one letter, and what each means
static constexpr FStringView SimpleEscapes = "'\"?\\abfnrtv";
static constexpr FStringView SimpleValues = "'\"?\\\a\b\f\n\r\t\v";

MCodeReader::MCodeReader(FStringView InCode)
    : Code(InCode)
{
    SkipJoinedLines();
}

FCodeToken MCodeReader::Next()
{
    SkipBlank();
    FCodeToken Token;
    Token.Line = Line;
    if (IsAtEnd())
    {
        return Token;
    }
    const char First = Peek();
    if (First == '"')
    {
        Token.Type = ECodeToken::Text;
        ReadQuoted(Token);
        return Token;
    }
    Token.Type = ECodeToken::Other;
    if (First == '\'')
    {
        ReadQuoted(Token);
        return Token;
    }
    if (LCharLibrary::IsDigit(First))
    {
        // A ' between two digits belongs to the number
        while (LCharLibrary::IsAlphaNumeric(Peek()) || Peek() == '_' || Peek() == '.' || (Peek() == '\'' && LCharLibrary::IsAlphaNumeric(Peek(1))))
        {
            Token.Text += Take();
        }
        return Token;
    }
    if (!LCharLibrary::IsAlpha(First) && First != '_')
    {
        Token.Text += Take();
        return Token;
    }
    Token.Type = ECodeToken::Name;
    while (LCharLibrary::IsAlphaNumeric(Peek()) || Peek() == '_')
    {
        Token.Text += Take();
    }

    // The name right before a quote can be the prefix of a string
    if (Peek() == '"')
    {
        const FString Prefix = MoveTemp(Token.Text);
        Token.Text = FString();
        Token.Type = ECodeToken::Text;
        Token.bPlain = Prefix.IsEmpty() || Prefix == "R";
        if (Prefix == "R" || Prefix == "LR" || Prefix == "uR" || Prefix == "UR" || Prefix == "u8R")
        {
            ReadRaw(Token);
        }
        else if (Prefix == "L" || Prefix == "u" || Prefix == "U" || Prefix == "u8")
        {
            ReadQuoted(Token);
        }
        else
        {
            Token.Type = ECodeToken::Name;
            Token.Text = Prefix;
            Token.bPlain = true;
        }
    }
    return Token;
}

char MCodeReader::Take()
{
    const char Character = Code[Position];
    Line += Character == '\n' ? 1 : 0;
    ++Position;
    SkipJoinedLines();
    return Character;
}

void MCodeReader::SkipJoinedLines()
{
    while (Peek() == '\\' && (Peek(1) == '\n' || (Peek(1) == '\r' && Peek(2) == '\n')))
    {
        Position += Peek(1) == '\n' ? 2 : 3;
        ++Line;
    }
}

void MCodeReader::SkipBlank()
{
    while (!IsAtEnd())
    {
        if (LCharLibrary::IsWhitespace(Peek()))
        {
            (void)Take();
        }
        else if (Peek() == '/' && Peek(1) == '/')
        {
            while (!IsAtEnd() && Peek() != '\n')
            {
                (void)Take();
            }
        }
        else if (Peek() == '/' && Peek(1) == '*')
        {
            (void)Take();
            (void)Take();
            while (!IsAtEnd() && !(Peek() == '*' && Peek(1) == '/'))
            {
                (void)Take();
            }
            if (!IsAtEnd())
            {
                (void)Take();
                (void)Take();
            }
        }
        else
        {
            return;
        }
    }
}

void MCodeReader::ReadQuoted(FCodeToken& Token)
{
    const char Quote = Take();
    while (Peek() != Quote)
    {
        // No literal goes on in the next line, so one without an end hides nothing after it
        if (IsAtEnd() || Peek() == '\n')
        {
            Token.bPlain = false;
            return;
        }
        if (Peek() == '\\')
        {
            (void)Take();
            ReadEscape(Token);
        }
        else
        {
            Token.Text += Take();
        }
    }
    (void)Take();
}

void MCodeReader::ReadRaw(FCodeToken& Token)
{
    // R"mark(text)mark" holds the text as it stands, also a backslash at the end of a line
    const FStringView Rest = Code.Mid(Position + 1);
    const int32 Open = Rest.FindChar('(');
    const FString End = FString::Format("){}\"", Rest.Left(LMathLibrary::Max(Open, 0)));
    const int32 Close = Open != IndexNone ? Rest.Find(End, ECaseSensitivity::Sensitive, Open) : IndexNone;
    if (Close == IndexNone)
    {
        Token.bPlain = false;
        Position = Code.Len();
        return;
    }
    const FString Text(Rest.Mid(Open + 1, Close - Open - 1));
    Line += Text.Split("\n").Num() - 1;
    Token.Text = Text.Replace("\r\n", "\n");
    Position += 1 + Close + End.Len();
    SkipJoinedLines();
}

void MCodeReader::ReadEscape(FCodeToken& Token)
{
    if (IsAtEnd() || Peek() == '\n')
    {
        Token.bPlain = false;
        return;
    }
    if (LCharLibrary::IsDigit(Peek()))
    {
        const TOptional<uint32> Byte = ReadNumber(8, 3);
        Token.bPlain = Token.bPlain && Byte.IsSet() && *Byte <= 0xFF;
        Token.Text += static_cast<char>(Byte.Get(0));
        if (!Byte.IsSet())
        {
            (void)Take();
        }
        return;
    }
    const char Letter = Take();
    if (const int32 Simple = SimpleEscapes.FindChar(Letter); Simple != IndexNone)
    {
        Token.Text += SimpleValues[Simple];
    }
    else if (Letter == 'x' || Letter == 'o')
    {
        // One byte of the text
        const TOptional<uint32> Byte = Letter == 'x' ? ReadNumber(16, INT32_MAX) : ReadNumber(8, 0);
        Token.bPlain = Token.bPlain && Byte.IsSet() && *Byte <= 0xFF;
        Token.Text += static_cast<char>(Byte.Get(0));
    }
    else if (Letter == 'u' || Letter == 'U')
    {
        const TOptional<uint32> Number = ReadNumber(16, Letter == 'u' ? 4 : 8);
        Token.bPlain = Number.IsSet() && AddCharacter(Token.Text, *Number) && Token.bPlain;
    }
    else
    {
        // Such as \N{NAME}, whose character only the compiler knows
        Token.bPlain = false;
    }
}

TOptional<uint32> MCodeReader::ReadNumber(uint32 Base, int32 MaxDigits)
{
    const bool bBraces = Peek() == '{';
    if (bBraces)
    {
        (void)Take();
    }
    uint32 Number = 0;
    int32 Digits = 0;
    while (bBraces || Digits < MaxDigits)
    {
        const int32 Digit = LCharLibrary::GetHexValue(Peek());
        if (Digit < 0 || static_cast<uint32>(Digit) >= Base)
        {
            break;
        }

        // Far above every character, and it stays there
        Number = LMathLibrary::Min(Number * Base + static_cast<uint32>(Digit), 0x0FFFFFFFu);
        ++Digits;
        (void)Take();
    }
    const bool bEnded = !bBraces || Peek() == '}';
    if (bBraces && bEnded)
    {
        (void)Take();
    }
    return Digits > 0 && bEnded ? TOptional<uint32>(Number) : TOptional<uint32>();
}

bool MCodeReader::AddCharacter(FString& Text, uint32 Number)
{
    const bool bHalf = Number >= 0xD800 && Number <= 0xDFFF;
    if (Number > 0x10FFFF || bHalf)
    {
        return false;
    }
    if (Number < 0x80)
    {
        Text += static_cast<char>(Number);
        return true;
    }

    // The first byte tells how many follow, each with six bits
    const int32 More = Number < 0x800 ? 1 : Number < 0x10000 ? 2 : 3;
    const uint32 Mark = More == 1 ? 0xC0u : More == 2 ? 0xE0u : 0xF0u;
    Text += static_cast<char>(Mark | (Number >> (6 * More)));
    for (int32 Index = More - 1; Index >= 0; --Index)
    {
        Text += static_cast<char>(0x80u | ((Number >> (6 * Index)) & 0x3Fu));
    }
    return true;
}
