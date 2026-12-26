#include "Core/Strings/Libraries/LTextSearchLibrary.h"

bool LTextSearchLibrary::Matches(FStringView Search, std::initializer_list<FStringView> Texts)
{
    // Lists ask for every row in each frame, so the words are not copied
    FStringView Rest = Search.TrimStartAndEnd();
    while (!Rest.IsEmpty())
    {
        const int32 Space = Rest.FindChar(' ');
        const FStringView Word = Space == IndexNone ? Rest : Rest.Left(Space);
        if (!HasWord(Word, Texts))
        {
            return false;
        }
        Rest = Rest.RightChop(Word.Len()).TrimStart();
    }
    return true;
}

bool LTextSearchLibrary::HasWord(FStringView Word, std::initializer_list<FStringView> Texts)
{
    for (const FStringView Text : Texts)
    {
        if (Text.Contains(Word, ECaseSensitivity::Insensitive))
        {
            return true;
        }
    }
    return false;
}
