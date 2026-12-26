#include "LocalizationEditor/LocalizationPanel/Widgets/WAddLanguageDialogWidget.h"

#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "LocalizationEditor/Translations/Libraries/LCommonLanguagesLibrary.h"
#include "LocalizationEditor/Translations/Objects/MTranslations.h"
#include "UI/Libraries/LUILibrary.h"

// The dialog
static constexpr FStringView DialogId = "Localization.AddLanguage";

// The languages that the list shows without scrolling
static constexpr int32 ShownLanguages = 8;

void WAddLanguageDialogWidget::Open(FLocalizationPanelData& Data)
{
    Data.Adding = FAddLanguageData();
    Data.Adding.bOpen = true;
}

void WAddLanguageDialogWidget::Draw(FLocalizationPanelData& Data, MTranslations& Translations)
{
    // A dialog opens where it is drawn, over all panels
    if (Data.Adding.bOpen)
    {
        Data.Adding.bOpen = false;
        LUILibrary::OpenConfirm(DialogId);
    }
    if (!LUILibrary::BeginDialog(DialogId, "Add Language"))
    {
        return;
    }
    FAddLanguageData& Adding = Data.Adding;
    LUILibrary::TextWrapped("Pick a language, or write its code. It gets a file in the project's Content folder, which you can share with a translator.", EUITone::Muted);
    LUILibrary::Space(6.0f);
    LUILibrary::SetNextWidth(LUILibrary::GetDialogWidth());
    (void)LUILibrary::SearchBox("Localization.Languages", Adding.Search, "Search languages");
    LUILibrary::BeginPanel("Localization.LanguageList", FVector2(LUILibrary::GetDialogWidth(), LUILibrary::GetTableHeight(ShownLanguages)));
    DrawList(Adding, Translations);
    LUILibrary::EndPanel();
    LUILibrary::Space(6.0f);
    const float Half = (LUILibrary::GetDialogWidth() - LUILibrary::GetItemSpacing().X) * 0.5f;
    LUILibrary::SetNextWidth(Half);
    (void)LUILibrary::TextField("Localization.Code", Adding.Code, "Code, such as fr or pt-BR");
    LUILibrary::SameLine();
    LUILibrary::SetNextWidth(Half);
    (void)LUILibrary::TextField("Localization.Name", Adding.Name, "Its name in its own words");
    if (!Adding.Problem.IsEmpty())
    {
        LUILibrary::TextWrapped(Adding.Problem, EUITone::Error);
    }
    const EUIConfirm Answer = LUILibrary::DialogButtons("Add Language", EUIButton::Primary, !Adding.Code.TrimStartAndEnd().IsEmpty());
    bool bClose = Answer == EUIConfirm::Cancelled;
    if (Answer == EUIConfirm::Confirmed)
    {
        const FString Code = Adding.Code.TrimStartAndEnd();
        if (const TResult<void> Added = Translations.AddLanguage(Code, Adding.Name); Added.IsError())
        {
            Adding.Problem = Added.GetError().Message;
        }
        else
        {
            Data.Query.Language = Code;
            bClose = true;
        }
    }
    if (bClose)
    {
        LUILibrary::CloseDialog();
    }
    LUILibrary::EndDialog();
}

void WAddLanguageDialogWidget::DrawList(FAddLanguageData& Adding, const MTranslations& Translations)
{
    TArray<FCommonLanguage> Found;
    for (const FCommonLanguage& Language : LCommonLanguagesLibrary::GetAll())
    {
        const bool bThere = Language.Code.Equals(Translations.GetSourceLanguage(), ECaseSensitivity::Insensitive) || Translations.Find(Language.Code) != nullptr;
        if (!bThere && LTextSearchLibrary::Matches(Adding.Search, {Language.Name, Language.EnglishName, Language.Code}))
        {
            Found.Add(Language);
        }
    }
    if (Found.IsEmpty())
    {
        LUILibrary::TextWrapped("Not in this list. Write its code and name below. Letters other than Latin, Greek and Cyrillic need a font of the game that has them.", EUITone::Faint);
        return;
    }
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Language"), FUIColumn::Stretched("Own name"), FUIColumn::Fixed("Code", 70.0f)};
    if (!LUILibrary::BeginTable("Localization.List", Columns, LUILibrary::GetAvailableSize().Y))
    {
        return;
    }
    for (const FCommonLanguage& Language : Found)
    {
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        if (LUILibrary::SelectableRow(Language.Code, Adding.Code == Language.Code))
        {
            Adding.Code = FString(Language.Code);
            Adding.Name = FString(Language.Name);
            Adding.Problem.Clear();
        }
        LUILibrary::Text(Language.EnglishName);
        LUILibrary::TableColumn();
        LUILibrary::Text(Language.Name, EUITone::Muted);
        LUILibrary::TableColumn();
        LUILibrary::TextInFont(Language.Code, EUIFont::MonoSmall, EUITone::Faint);
    }
    LUILibrary::EndTable();
}
