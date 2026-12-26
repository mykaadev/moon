#include "LocalizationEditor/Translations/Libraries/LCommonLanguagesLibrary.h"

// Those whose letters the editor can show, so that people can also translate into them here
static constexpr FCommonLanguage Languages[] = {
    FCommonLanguage("bg", "Български", "Bulgarian"),
    FCommonLanguage("ca", "Català", "Catalan"),
    FCommonLanguage("hr", "Hrvatski", "Croatian"),
    FCommonLanguage("cs", "Čeština", "Czech"),
    FCommonLanguage("da", "Dansk", "Danish"),
    FCommonLanguage("nl", "Nederlands", "Dutch"),
    FCommonLanguage("en", "English", "English"),
    FCommonLanguage("et", "Eesti", "Estonian"),
    FCommonLanguage("fi", "Suomi", "Finnish"),
    FCommonLanguage("fr", "Français", "French"),
    FCommonLanguage("de", "Deutsch", "German"),
    FCommonLanguage("el", "Ελληνικά", "Greek"),
    FCommonLanguage("hu", "Magyar", "Hungarian"),
    FCommonLanguage("id", "Bahasa Indonesia", "Indonesian"),
    FCommonLanguage("it", "Italiano", "Italian"),
    FCommonLanguage("lv", "Latviešu", "Latvian"),
    FCommonLanguage("lt", "Lietuvių", "Lithuanian"),
    FCommonLanguage("nb", "Norsk bokmål", "Norwegian"),
    FCommonLanguage("pl", "Polski", "Polish"),
    FCommonLanguage("pt", "Português", "Portuguese"),
    FCommonLanguage("pt-BR", "Português (Brasil)", "Portuguese (Brazil)"),
    FCommonLanguage("ro", "Română", "Romanian"),
    FCommonLanguage("ru", "Русский", "Russian"),
    FCommonLanguage("sk", "Slovenčina", "Slovak"),
    FCommonLanguage("sl", "Slovenščina", "Slovenian"),
    FCommonLanguage("es", "Español", "Spanish"),
    FCommonLanguage("es-419", "Español (Latinoamérica)", "Spanish (Latin America)"),
    FCommonLanguage("sv", "Svenska", "Swedish"),
    FCommonLanguage("tr", "Türkçe", "Turkish"),
    FCommonLanguage("uk", "Українська", "Ukrainian"),
    FCommonLanguage("vi", "Tiếng Việt", "Vietnamese"),
};

TArrayView<const FCommonLanguage> LCommonLanguagesLibrary::GetAll()
{
    return Languages;
}

const FCommonLanguage* LCommonLanguagesLibrary::Find(FStringView Code)
{
    for (const FCommonLanguage& Language : Languages)
    {
        if (Language.Code.Equals(Code, ECaseSensitivity::Insensitive))
        {
            return &Language;
        }
    }
    return nullptr;
}

FString LCommonLanguagesLibrary::GetName(FStringView Code)
{
    const FCommonLanguage* const Known = Find(Code);
    return FString(Known != nullptr ? Known->Name : Code);
}
