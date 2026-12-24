#include "LocalizationPanel/UI/SAddLanguageDialog.h"

#include "Strings/Library/FTextSearch.h"
#include "Translations/Library/FCommonLanguages.h"
#include "Translations/MTranslations.h"
#include "UI/Widgets/SUI.h"

// The dialog
static constexpr FStringView DialogId = "Localization.AddLanguage";

// The languages that the list shows without scrolling
static constexpr int32 ShownLanguages = 8;

void SAddLanguageDialog::Open(FLocalizationPanelData& Data)
{
    Data.Adding = FAddLanguageData();
    Data.Adding.bOpen = true;
}

void SAddLanguageDialog::Draw(FLocalizationPanelData& Data, MTranslations& Translations)
{
    // A dialog opens where it is drawn, over all panels
    if (Data.Adding.bOpen)
    {
        Data.Adding.bOpen = false;
        SUI::OpenConfirm(DialogId);
    }
    if (!SUI::BeginDialog(DialogId, "Add Language"))
    {
        return;
    }
    FAddLanguageData& Adding = Data.Adding;
    SUI::TextWrapped("Pick a language, or write its code. It gets a file in the project's Content folder, which you can share with a translator.", EUITone::Muted);
    SUI::Space(6.0f);
    SUI::SetNextWidth(SUI::GetDialogWidth());
    (void)SUI::SearchBox("Localization.Languages", Adding.Search, "Search languages");
    SUI::BeginPanel("Localization.LanguageList", FVector2(SUI::GetDialogWidth(), SUI::GetTableHeight(ShownLanguages)));
    DrawList(Adding, Translations);
    SUI::EndPanel();
    SUI::Space(6.0f);
    const float Half = (SUI::GetDialogWidth() - SUI::GetItemSpacing().X) * 0.5f;
    SUI::SetNextWidth(Half);
    (void)SUI::TextField("Localization.Code", Adding.Code, "Code, such as fr or pt-BR");
    SUI::SameLine();
    SUI::SetNextWidth(Half);
    (void)SUI::TextField("Localization.Name", Adding.Name, "Its name in its own words");
    if (!Adding.Problem.IsEmpty())
    {
        SUI::TextWrapped(Adding.Problem, EUITone::Error);
    }
    const EUIConfirm Answer = SUI::DialogButtons("Add Language", EUIButton::Primary, !Adding.Code.TrimStartAndEnd().IsEmpty());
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
        SUI::CloseDialog();
    }
    SUI::EndDialog();
}

void SAddLanguageDialog::DrawList(FAddLanguageData& Adding, const MTranslations& Translations)
{
    TArray<FCommonLanguage> Found;
    for (const FCommonLanguage& Language : FCommonLanguages::GetAll())
    {
        const bool bThere = Language.Code.Equals(Translations.GetSourceLanguage(), ECaseSensitivity::Insensitive) || Translations.Find(Language.Code) != nullptr;
        if (!bThere && FTextSearch::Matches(Adding.Search, {Language.Name, Language.EnglishName, Language.Code}))
        {
            Found.Add(Language);
        }
    }
    if (Found.IsEmpty())
    {
        SUI::TextWrapped("Not in this list. Write its code and name below. Letters other than Latin, Greek and Cyrillic need a font of the game that has them.", EUITone::Faint);
        return;
    }
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Language"), FUIColumn::Stretched("Own name"), FUIColumn::Fixed("Code", 70.0f)};
    if (!SUI::BeginTable("Localization.List", Columns, SUI::GetAvailableSize().Y))
    {
        return;
    }
    for (const FCommonLanguage& Language : Found)
    {
        SUI::TableRow();
        SUI::TableColumn();
        if (SUI::SelectableRow(Language.Code, Adding.Code == Language.Code))
        {
            Adding.Code = FString(Language.Code);
            Adding.Name = FString(Language.Name);
            Adding.Problem.Clear();
        }
        SUI::Text(Language.EnglishName);
        SUI::TableColumn();
        SUI::Text(Language.Name, EUITone::Muted);
        SUI::TableColumn();
        SUI::TextInFont(Language.Code, EUIFont::MonoSmall, EUITone::Faint);
    }
    SUI::EndTable();
}
