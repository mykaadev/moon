#include "Authoring/Texts/Libraries/LCodeTextsLibrary.h"

#include "Authoring/Texts/Objects/MCodeReader.h"

// The name of the macro
static constexpr FStringView TextMark = "MTEXT";

FFoundTexts LCodeTextsLibrary::Find(FStringView Code)
{
    // Most files have none
    FFoundTexts Found;
    if (!Code.Contains(TextMark))
    {
        return Found;
    }
    MCodeReader Reader(Code);
    for (FCodeToken Token = Reader.Next(); Token.Type != ECodeToken::End; Token = Reader.Next())
    {
        if (Token.Type != ECodeToken::Name || Token.Text != TextMark)
        {
            continue;
        }

        // Reads on with a copy, so that a mark which cannot be read hides none after it
        MCodeReader Inside = Reader;
        FTextPlace Place;
        Place.Line = Token.Line;
        Token = Inside.Next();
        if (Token.Text != "(" || Token.Type != ECodeToken::Other)
        {
            continue;
        }
        Token = Inside.Next();
        FString Key;
        FString Source;
        bool bRead = ReadLiterals(Inside, Token, Key) && Token.Type == ECodeToken::Other && Token.Text == ",";
        if (bRead)
        {
            Token = Inside.Next();
            bRead = ReadLiterals(Inside, Token, Source) && Token.Type == ECodeToken::Other && Token.Text == ")";
        }
        if (!bRead || Source.IsEmpty() || !FTextLiteral::IsKey(Key))
        {
            FTextProblem& Problem = Found.Problems.Emplace();
            Problem.Message = "This MTEXT cannot be read. Write the key and the text in it as string literals, such as MTEXT(\"Hud.Score\", \"Score\").";
            Problem.Place = MoveTemp(Place);
            Problem.bUnread = true;
            continue;
        }
        const FString Category = Key.Left(Key.FindLast("."));
        Found.Texts.Add(FFoundText(MoveTemp(Key), Category, MoveTemp(Source), MoveTemp(Place)));
        Reader = Inside;
    }
    return Found;
}

bool LCodeTextsLibrary::ReadLiterals(MCodeReader& Reader, FCodeToken& Token, FString& OutText)
{
    bool bPlain = Token.Type == ECodeToken::Text;
    while (Token.Type == ECodeToken::Text)
    {
        bPlain = bPlain && Token.bPlain;
        OutText += Token.Text;
        Token = Reader.Next();
    }
    return bPlain;
}
