#include "LocalizationPanel/Library/FLocalizationPanel.h"

#include "Application/MApplication.h"
#include "EditorContext/MEditorContext.h"
#include "Localization/Library/FTestLanguage.h"
#include "Localization/MLocalization.h"
#include "TextLists/Library/FTextLists.h"
#include "Translations/Library/FCommonLanguages.h"
#include "Translations/MTranslations.h"
#include "UI/Widgets/SUI.h"

void FLocalizationPanel::Update(FLocalizationPanelData& Data, const MTranslations& Translations)
{
    // Its code as the file spells it, which a person can have written in another way
    const FTranslationFile* const Shown = FindShown(Data, Translations);
    Data.Query.Language = Shown != nullptr ? Shown->Language.Code : FString();
    const bool bMade = FTextLists::Update(Data.List, Data.Query, Translations, Data.Picked);
    if (Data.Picked.IsEmpty() || (bMade && !Data.List.Ids.Contains(Data.Picked)))
    {
        Data.Picked = Data.List.Ids.IsEmpty() ? FString() : Data.List.Ids[0];
        Data.bReveal = true;
    }
}

const FTranslationFile* FLocalizationPanel::FindShown(const FLocalizationPanelData& Data, const MTranslations& Translations)
{
    const FTranslationFile* const Wanted = Translations.Find(Data.Query.Language);
    return Wanted != nullptr ? Wanted : Translations.GetLanguages().FindByPredicate([](const FTranslationFile& File)
    {
        return File.IsLanguage();
    });
}

void FLocalizationPanel::ShowTexts(FLocalizationPanelData& Data, FTextQuery Query)
{
    Data.bTexts = true;
    Data.Query = MoveTemp(Query);
    Data.Picked.Clear();
    Data.bReveal = true;
}

void FLocalizationPanel::Pick(FLocalizationPanelData& Data, const FString& Id, bool bType)
{
    Data.Picked = Id;
    Data.bReveal = true;
    Data.bFocusField = bType;
}

void FLocalizationPanel::PickNextLeft(FLocalizationPanelData& Data, const MTranslations& Translations)
{
    const FString Next = FTextLists::FindNextLeft(Data.List, Data.Picked, Translations);
    if (Next.IsEmpty())
    {
        SUI::Notify(EUINotify::Success, "No other text in this list is left to do.");
        Data.bFocusField = true;
        return;
    }
    Pick(Data, Next, true);
}

void FLocalizationPanel::MoveStep(FLocalizationPanelData& Data, MTranslations& Translations, bool bBack)
{
    if ((bBack ? Translations.GetUndo() : Translations.GetRedo()) == nullptr)
    {
        return;
    }
    if (const TResult<void> Moved = bBack ? Translations.Undo() : Translations.Redo(); Moved.IsError())
    {
        Tell(Moved);
        return;
    }
    const FTranslationStep& Step = bBack ? *Translations.GetRedo() : *Translations.GetUndo();
    SUI::Notify(EUINotify::Info, FString::Format("{}: {}", bBack ? "Undone" : "Done again", Step.Label));

    // The text comes into view, also when it is of another language or was filtered out
    const FTranslationChange& Change = Step.Changes[0];
    for (const FTranslationFile& File : Translations.GetLanguages())
    {
        if (File.Asset == Change.File && File.Language.Code != Data.Query.Language)
        {
            Data.Query.Language = File.Language.Code;
        }
    }
    if (Translations.GetTexts().Find(Change.Id) != nullptr)
    {
        if (!Data.List.Ids.Contains(Change.Id))
        {
            FTextQuery Query;
            Query.Language = Data.Query.Language;
            ShowTexts(Data, MoveTemp(Query));
            Update(Data, Translations);
        }
        Pick(Data, Change.Id, true);
    }
}

void FLocalizationPanel::Tell(const TResult<void>& Result)
{
    if (Result.IsError())
    {
        SUI::Notify(EUINotify::Warning, Result.GetError().Message);
    }
}

FString FLocalizationPanel::GetName(const FLanguageInfo& Info)
{
    return Info.Name == Info.Code ? FCommonLanguages::GetName(Info.Code) : Info.Name;
}

FString FLocalizationPanel::GetShownLanguage(MEditorContext& Editor)
{
    const MLocalization& Localization = Editor.GetApplication().GetSubsystem<MLocalization>();
    if (Localization.GetLanguage() == FTestLanguage::Code)
    {
        return FString("Test language");
    }
    for (const FLanguageInfo& Info : Localization.GetLanguages())
    {
        if (Info.Code == Localization.GetLanguage())
        {
            return GetName(Info);
        }
    }
    return Localization.GetLanguage();
}

bool FLocalizationPanel::IsPreviewing(MEditorContext& Editor)
{
    return !Editor.GetApplication().GetSubsystem<MLocalization>().GetPreview().IsEmpty();
}

TResult<void> FLocalizationPanel::Preview(MEditorContext& Editor, FStringView Code)
{
    MLocalization& Localization = Editor.GetApplication().GetSubsystem<MLocalization>();
    const bool bKnown = Code.IsEmpty() || Code == FTestLanguage::Code || Localization.GetLanguages().ContainsByPredicate([Code](const FLanguageInfo& Info)
    {
        return Info.Code == Code;
    });
    if (!bKnown)
    {
        return MakeError("The project has no language '{}' to show.", Code);
    }
    Localization.SetPreview(Code);
    return {};
}
