#include "Authoring/Commands/Types/FNumberedName.h"

FNumberedName::FNumberedName(FStringView Name, char Separator)
    : Stem(Name)
{
    int32 Digits = 0;
    while (Digits < Name.Len() && LCharLibrary::IsDigit(Name[Name.Len() - 1 - Digits]))
    {
        ++Digits;
    }
    if (Digits > 0 && Digits < Name.Len() && Name[Name.Len() - 1 - Digits] == Separator)
    {
        Stem = Name.Left(Name.Len() - Digits - 1);
        Number = static_cast<int32>(Name.Right(Digits).ToInt64().Get(1));
    }
}
