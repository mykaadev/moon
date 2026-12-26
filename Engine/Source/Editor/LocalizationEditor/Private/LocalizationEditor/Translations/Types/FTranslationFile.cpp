#include "LocalizationEditor/Translations/Types/FTranslationFile.h"

#include "Core/FileSystem/Libraries/LPathLibrary.h"

FString FTranslationFile::GetName() const
{
    if (!Language.Name.IsEmpty())
    {
        return Language.Name;
    }
    return Language.Code.IsEmpty() ? LPathLibrary::GetBaseFileName(Path) : Language.Code;
}

const FLanguageText* FTranslationFile::Find(const FString& Id) const
{
    const int32* const Index = Indices.Find(Id);
    return Index != nullptr ? &Language.Texts[*Index] : nullptr;
}
