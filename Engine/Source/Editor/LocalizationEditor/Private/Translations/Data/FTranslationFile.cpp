#include "Translations/Data/FTranslationFile.h"

#include "FileSystem/Library/FPath.h"

FString FTranslationFile::GetName() const
{
    if (!Language.Name.IsEmpty())
    {
        return Language.Name;
    }
    return Language.Code.IsEmpty() ? FPath::GetBaseFileName(Path) : Language.Code;
}

const FLanguageText* FTranslationFile::Find(const FString& Id) const
{
    const int32* const Index = Indices.Find(Id);
    return Index != nullptr ? &Language.Texts[*Index] : nullptr;
}
