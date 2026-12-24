#include "LocalizationPanel/UI/STextDetails.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "EditorContext/MEditorContext.h"
#include "LocalizationPanel/Library/FLocalizationPanel.h"
#include "LocalizationPanel/Library/FTextPlaces.h"
#include "LocalizationPanel/UI/STextBrowser.h"
#include "TextFits/MTextFits.h"
#include "TextLists/Library/FTextLists.h"
#include "Translations/MTranslations.h"
#include "UI/Data/FUITextArea.h"
#include "UI/Widgets/SUI.h"

// The most places that show at once
static constexpr int32 ShownPlaces = 20;

void STextDetails::Draw(FLocalizationPanelData& Data, MTranslations& Translations, MTextFits& Fits, MEditorContext& Editor, FVector2 Size)
{
    SUI::BeginPanel("Localization.Details", Size, EUISurface::Panel);
    Data.bTyping = false;

    const FTranslationFile* const File = Translations.Find(Data.Query.Language);
    if (File == nullptr || Data.Picked.IsEmpty())
    {
        SUI::TextWrapped("Pick a text to translate it.", EUITone::Faint);
    }
    else if (Data.Query.Filter == ETextFilter::Unused)
    {
        DrawUnused(Data, Translations, *File);
    }
    else if (const FProjectText* const Text = Translations.GetTexts().Find(Data.Picked))
    {
        // A copy, as typing can bring in what a worker found meanwhile
        const FProjectText Shown = *Text;

        // Everything in it belongs to one text of one language, also the cursor in its field
        const SUIIdScope Scope(FString::Format("{}.{}", Data.Query.Language, Data.Picked));
        DrawText(Data, Translations, Fits, *File, Editor, Shown);
    }
    SUI::EndPanel();
}

void STextDetails::DrawText(FLocalizationPanelData& Data, MTranslations& Translations, MTextFits& Fits, const FTranslationFile& File, MEditorContext& Editor, const FProjectText& Text)
{
    const FTextStatus Status = File.Status.Texts[*Translations.GetTexts().Indices.Find(Text.Id)];
    const FString Language = File.Language.Code;
    DrawTitle(!Text.Key.IsEmpty() ? Text.Key : (!Text.Category.IsEmpty() ? Text.Category : FString("Text")), STextBrowser::GetStateName(Status.State),
        STextBrowser::GetStateTone(Status.State));
    SUI::Tooltip(STextBrowser::GetStateTooltip(Status.State));
    SUI::Space(4.0f);
    DrawLabel(Translations.GetSourceName());
    SUI::TextWrapped(Text.Source);
    SUI::Space(4.0f);
    DrawLabel(File.GetName());
    DrawTranslation(Data, Translations, File, Text, Status);

    // The field can have made everything new
    if (const FTranslationFile* const Now = Translations.Find(Language))
    {
        DrawParts(Data, *Now, Text);
        const FLanguageText* const Entry = Now->Find(Text.Id);
        DrawExamples(*Now, Text, Entry != nullptr ? Entry->Text : FString());
    }
    DrawNote(Data, Translations, Text);
    DrawPlaces(Data, Editor, Text);
    const FTranslationFile* const Last = Translations.Find(Language);
    const FLanguageText* const Entry = Last != nullptr ? Last->Find(Text.Id) : nullptr;
    DrawFits(Fits, Text, Entry != nullptr ? Entry->Text : FString());
}

void STextDetails::DrawTitle(FStringView Name, FStringView State, EUITone Tone)
{
    const float Width = SUI::MeasureText(State);
    SUI::AlignToFields();
    {
        const SUIFontScope Font(EUIFont::Strong);
        SUI::TextClipped(Name, SUI::GetAvailableSize().X - Width - SUI::GetItemSpacing().X);
    }
    SUI::SameLine();
    SUI::AlignRight(Width);
    SUI::Text(State, Tone);
}

void STextDetails::DrawLabel(FStringView Label)
{
    SUI::TextInFont(Label, EUIFont::Section, EUITone::Faint);
}

void STextDetails::DrawTranslation(
    FLocalizationPanelData& Data, MTranslations& Translations, const FTranslationFile& File, const FProjectText& Text, const FTextStatus& Status)
{
    const FLanguageText* const Entry = File.Find(Text.Id);
    FString Words = Entry != nullptr ? Entry->Text : FString();
    const FString Language = File.Language.Code;
    const FString Insert = Data.Insert;
    FUITextArea Field;
    Field.Hint = Status.State == ETextState::Missing ? FStringView("Write the translation") : (Status.Words.IsEmpty() ? FStringView("Needs no translation") : FStringView(Status.Words));
    Field.bFocus = Data.bFocusField;
    Field.Insert = Insert;
    Field.bUndo = false;
    Data.bFocusField = false;
    Data.Insert.Clear();
    {
        const SUIDisabledScope Disabled(!File.bRead);
        SUI::SetNextWidth(SUI::GetAvailableSize().X);
        if (SUI::TextArea("Translation", Words, Field))
        {
            FLocalizationPanel::Tell(Translations.SetTranslation(Language, Text.Id, Words));
        }
        Data.bTyping |= SUI::IsHeld();
    }
    if (!Status.Language.IsEmpty() && Status.Language != Language)
    {
        const FTranslationFile* const Parent = Translations.Find(Status.Language);
        SUI::TextWrapped(FString::Format("Players see the words of {}. Write a translation only where this language needs another one.",
            Parent != nullptr ? Parent->GetName() : FString("the source language")), EUITone::Faint);
    }
    for (const FString& Mistake : Status.Mistakes)
    {
        SUI::TextWrapped(Mistake, EUITone::Error);
    }
    if (Status.State == ETextState::Changed)
    {
        SUI::TextWrapped("The source text changed, so players see it until you look at this translation. Before, it was:", EUITone::Warning);
        SUI::TextWrapped(Status.OldSource, EUITone::Muted);
        if (SUI::Button("Still Right", EUIButton::Outline, EUIIcon::Check))
        {
            Translations.EndStep();
            FLocalizationPanel::Tell(Translations.SetTranslation(Language, Text.Id, Words));
        }
        SUI::Tooltip("Still Right\nKeeps the translation as it is, for the source text of now.");
        SUI::SameLine();
    }
    if (SUI::Button("Next", EUIButton::Outline, EUIIcon::ChevronDown))
    {
        FLocalizationPanel::PickNextLeft(Data, Translations);
    }
    SUI::Tooltip("Next (Ctrl Enter)\nGoes to the next text of the list that is left to do. Alt Down and Alt Up go to the texts beside this one.");
}

void STextDetails::DrawParts(FLocalizationPanelData& Data, const FTranslationFile& File, const FProjectText& Text)
{
    const TArray<FString> Parts = FTextLists::GetParts(Text.Source, File.Language.Code);
    if (Parts.IsEmpty())
    {
        return;
    }
    SUI::Space(4.0f);
    SUI::SectionLabel("Click to put in");
    const float Room = SUI::GetAvailableSize().X;
    float Used = 0.0f;
    const SUIFontScope Font(EUIFont::MonoSmall);
    for (const FString& Part : Parts)
    {
        // As many on a line as fit
        const float Width = SUI::GetButtonWidth(Part);
        if (Used > 0.0f && Used + SUI::GetItemSpacing().X + Width <= Room)
        {
            SUI::SameLine();
            Used += SUI::GetItemSpacing().X + Width;
        }
        else
        {
            Used = Width;
        }
        if (SUI::Button(Part, EUIButton::Outline))
        {
            Data.Insert = Part;
        }
        SUI::Tooltip(FString::Format("{}\n{}", Part, Part.Contains("|") ? "Puts in the word that fits the value, such as one for 1 and another for more. Write a word after each colon: {Count|one:coin|other:coins}."
                                                                        : "The game puts a value here."));
    }
}

void STextDetails::DrawExamples(const FTranslationFile& File, const FProjectText& Text, const FString& Words)
{
    const TArray<FTextExample> Examples = FTextLists::GetExamples(Text.Source, Words, File.Language.Code);
    if (Examples.IsEmpty())
    {
        return;
    }
    SUI::Space(4.0f);
    SUI::SectionLabel("In the game");
    static constexpr FUIColumn Columns[] = {FUIColumn::Fixed("Number", 54.0f), FUIColumn::Stretched("Words")};
    if (SUI::BeginTable("Examples", Columns, SUI::GetTableHeight(Examples.Num(), false), false))
    {
        for (const FTextExample& Example : Examples)
        {
            SUI::TableRow();
            SUI::TableColumn();
            SUI::AlignToFields();
            SUI::Text(FString::Format("With {}", Example.Number), EUITone::Faint);
            SUI::TableColumn();
            SUI::AlignToFields();
            SUI::TextClipped(Example.Words.Replace("\n", " "), SUI::GetAvailableSize().X);
            SUI::Tooltip(Example.Words);
        }
        SUI::EndTable();
    }
}

void STextDetails::DrawNote(FLocalizationPanelData& Data, MTranslations& Translations, const FProjectText& Text)
{
    SUI::Space(4.0f);
    SUI::SectionLabel("Note for the translator");
    FString Note = Translations.GetNote(Text.Id);
    FUITextArea Field;
    Field.Hint = "What must a translator know?";
    Field.MinLines = 1;
    Field.bUndo = false;
    SUI::SetNextWidth(SUI::GetAvailableSize().X);
    if (SUI::TextArea("Note", Note, Field))
    {
        FLocalizationPanel::Tell(Translations.SetNote(Text.Id, Note));
    }
    Data.bTyping |= SUI::IsHeld();
}

void STextDetails::DrawPlaces(FLocalizationPanelData& Data, MEditorContext& Editor, const FProjectText& Text)
{
    SUI::Space(4.0f);
    SUI::SectionLabel(FString::Format("Used in \xC2\xB7 {}", Text.Places.Num()));
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const int32 Count = FMath::Min(Text.Places.Num(), ShownPlaces);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const FTextPlace& Place = Text.Places[Index];
        const FTextPlaceView View = FTextPlaces::Describe(Place, Assets);
        const SUIIdScope Scope(FString::Format("Place.{}", Index));
        const float Button = View.Button.IsEmpty() ? 0.0f : SUI::GetButtonWidth(View.Button);
        const float Room = SUI::GetAvailableSize().X - Button - SUI::GetItemSpacing().X;
        const float Title = FMath::Min(SUI::MeasureText(View.Title), Room);
        SUI::AlignToFields();
        SUI::TextClipped(View.Title, Room);
        SUI::Tooltip(Place.ToText());
        const float Rest = Room - Title - SUI::Scaled(6.0f);
        if (!View.Detail.IsEmpty() && Rest > SUI::Scaled(20.0f))
        {
            SUI::SameLine(6.0f);
            SUI::TextClipped(View.Detail, Rest, EUITone::Faint);
            SUI::Tooltip(Place.ToText());
        }
        if (Button > 0.0f)
        {
            SUI::SameLine();
            SUI::AlignRight(Button);
            if (SUI::Button(View.Button, EUIButton::Outline))
            {
                FLocalizationPanel::Tell(FTextPlaces::Open(Data, Editor, Place));
            }
        }
    }
    if (Text.Places.Num() > Count)
    {
        SUI::Text(FString::Format("and {} more", Text.Places.Num() - Count), EUITone::Faint);
    }
}

void STextDetails::DrawFits(MTextFits& Fits, const FProjectText& Text, const FString& Words)
{
    const TArray<FTextFit> Found = Fits.Check(Text, Words);
    if (Found.IsEmpty())
    {
        return;
    }
    SUI::Space(4.0f);
    SUI::SectionLabel("Fits");
    for (const FTextFit& Fit : Found)
    {
        const float Room = SUI::GetAvailableSize().X;
        const float Detail = FMath::Min(SUI::MeasureText(Fit.Detail), Room * 0.7f);
        SUI::TextClipped(Fit.Title, Room - Detail - SUI::GetItemSpacing().X, EUITone::Faint);
        SUI::Tooltip(Fit.Tooltip);
        SUI::SameLine();
        SUI::AlignRight(Detail);
        SUI::TextClipped(Fit.Detail, Detail, Fit.bGood ? EUITone::Ok : EUITone::Error);
        SUI::Tooltip(Fit.Tooltip);
    }
}

void STextDetails::DrawUnused(FLocalizationPanelData& Data, MTranslations& Translations, const FTranslationFile& File)
{
    const FLanguageText* const Entry = File.Find(Data.Picked);
    if (Entry == nullptr)
    {
        SUI::TextWrapped("Pick a translation to see it.", EUITone::Faint);
        return;
    }
    const bool bUnsure = File.Status.Unsure.ContainsByPredicate([&Data](const FLanguageText& Each)
    {
        return Each.Id == Data.Picked;
    });
    DrawTitle(Entry->Id, bUnsure ? "Maybe used" : "Not used", bUnsure ? EUITone::Warning : EUITone::Faint);
    SUI::Space(4.0f);
    DrawLabel(Translations.GetSourceName());
    SUI::TextWrapped(Entry->Source);
    SUI::Space(4.0f);
    DrawLabel(File.GetName());
    SUI::TextWrapped(Entry->Text);
    if (!Entry->Place.IsEmpty())
    {
        SUI::Space(4.0f);
        SUI::SectionLabel("Was in");
        SUI::TextWrapped(Entry->Place, EUITone::Muted);
    }
    SUI::Space(6.0f);
    if (bUnsure)
    {
        SUI::TextWrapped("A file of the project cannot be read, or a module is missing, so a text may still use it.", EUITone::Muted);
        return;
    }
    SUI::TextWrapped("The project has no such text any more. The translation stays, in case the text comes back.", EUITone::Muted);
    const SUIDisabledScope Disabled(!File.bRead);
    if (SUI::Button("Remove Translation", EUIButton::Outline, EUIIcon::Trash))
    {
        const FString Id = Data.Picked;
        Data.Picked = FTextLists::FindBeside(Data.List, Id, 1);
        FLocalizationPanel::Tell(Translations.RemoveUnused(File.Language.Code, TArrayView<const FString>(&Id, 1)));
    }
    SUI::Tooltip("Remove Translation\nTakes it out of the file. Ctrl Z brings it back.");
}
