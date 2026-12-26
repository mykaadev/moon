#include "LocalizationEditor/LocalizationPanel/Widgets/WTextDetailsWidget.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "LocalizationEditor/LocalizationPanel/Libraries/LLocalizationPanelLibrary.h"
#include "LocalizationEditor/LocalizationPanel/Libraries/LTextPlacesLibrary.h"
#include "LocalizationEditor/LocalizationPanel/Widgets/WTextBrowserWidget.h"
#include "LocalizationEditor/TextFits/Objects/MTextFits.h"
#include "LocalizationEditor/TextLists/Libraries/LTextListsLibrary.h"
#include "LocalizationEditor/Translations/Objects/MTranslations.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Types/FUITextArea.h"

// The most places that show at once
static constexpr int32 ShownPlaces = 20;

void WTextDetailsWidget::Draw(FLocalizationPanelData& Data, MTranslations& Translations, MTextFits& Fits, IEditorContext& Editor, FVector2 Size)
{
    LUILibrary::BeginPanel("Localization.Details", Size, EUISurface::Panel);
    Data.bTyping = false;

    const FTranslationFile* const File = Translations.Find(Data.Query.Language);
    if (File == nullptr || Data.Picked.IsEmpty())
    {
        LUILibrary::TextWrapped("Pick a text to translate it.", EUITone::Faint);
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
        const MUIIdScope Scope(FString::Format("{}.{}", Data.Query.Language, Data.Picked));
        DrawText(Data, Translations, Fits, *File, Editor, Shown);
    }
    LUILibrary::EndPanel();
}

void WTextDetailsWidget::DrawText(FLocalizationPanelData& Data, MTranslations& Translations, MTextFits& Fits, const FTranslationFile& File, IEditorContext& Editor, const FProjectText& Text)
{
    const FTextStatus Status = File.Status.Texts[*Translations.GetTexts().Indices.Find(Text.Id)];
    const FString Language = File.Language.Code;
    DrawTitle(!Text.Key.IsEmpty() ? Text.Key : (!Text.Category.IsEmpty() ? Text.Category : FString("Text")), WTextBrowserWidget::GetStateName(Status.State),
        WTextBrowserWidget::GetStateTone(Status.State));
    LUILibrary::Tooltip(WTextBrowserWidget::GetStateTooltip(Status.State));
    LUILibrary::Space(4.0f);
    DrawLabel(Translations.GetSourceName());
    LUILibrary::TextWrapped(Text.Source);
    LUILibrary::Space(4.0f);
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

void WTextDetailsWidget::DrawTitle(FStringView Name, FStringView State, EUITone Tone)
{
    const float Width = LUILibrary::MeasureText(State);
    LUILibrary::AlignToFields();
    {
        const MUIFontScope Font(EUIFont::Strong);
        LUILibrary::TextClipped(Name, LUILibrary::GetAvailableSize().X - Width - LUILibrary::GetItemSpacing().X);
    }
    LUILibrary::SameLine();
    LUILibrary::AlignRight(Width);
    LUILibrary::Text(State, Tone);
}

void WTextDetailsWidget::DrawLabel(FStringView Label)
{
    LUILibrary::TextInFont(Label, EUIFont::Section, EUITone::Faint);
}

void WTextDetailsWidget::DrawTranslation(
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
        const MUIDisabledScope Disabled(!File.bRead);
        LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X);
        if (LUILibrary::TextArea("Translation", Words, Field))
        {
            LLocalizationPanelLibrary::Tell(Translations.SetTranslation(Language, Text.Id, Words));
        }
        Data.bTyping |= LUILibrary::IsHeld();
    }
    if (!Status.Language.IsEmpty() && Status.Language != Language)
    {
        const FTranslationFile* const Parent = Translations.Find(Status.Language);
        LUILibrary::TextWrapped(FString::Format("Players see the words of {}. Write a translation only where this language needs another one.",
            Parent != nullptr ? Parent->GetName() : FString("the source language")), EUITone::Faint);
    }
    for (const FString& Mistake : Status.Mistakes)
    {
        LUILibrary::TextWrapped(Mistake, EUITone::Error);
    }
    if (Status.State == ETextState::Changed)
    {
        LUILibrary::TextWrapped("The source text changed, so players see it until you look at this translation. Before, it was:", EUITone::Warning);
        LUILibrary::TextWrapped(Status.OldSource, EUITone::Muted);
        if (LUILibrary::Button("Still Right", EUIButton::Outline, EUIIcon::Check))
        {
            Translations.EndStep();
            LLocalizationPanelLibrary::Tell(Translations.SetTranslation(Language, Text.Id, Words));
        }
        LUILibrary::Tooltip("Still Right\nKeeps the translation as it is, for the source text of now.");
        LUILibrary::SameLine();
    }
    if (LUILibrary::Button("Next", EUIButton::Outline, EUIIcon::ChevronDown))
    {
        LLocalizationPanelLibrary::PickNextLeft(Data, Translations);
    }
    LUILibrary::Tooltip("Next (Ctrl Enter)\nGoes to the next text of the list that is left to do. Alt Down and Alt Up go to the texts beside this one.");
}

void WTextDetailsWidget::DrawParts(FLocalizationPanelData& Data, const FTranslationFile& File, const FProjectText& Text)
{
    const TArray<FString> Parts = LTextListsLibrary::GetParts(Text.Source, File.Language.Code);
    if (Parts.IsEmpty())
    {
        return;
    }
    LUILibrary::Space(4.0f);
    LUILibrary::SectionLabel("Click to put in");
    const float Room = LUILibrary::GetAvailableSize().X;
    float Used = 0.0f;
    const MUIFontScope Font(EUIFont::MonoSmall);
    for (const FString& Part : Parts)
    {
        // As many on a line as fit
        const float Width = LUILibrary::GetButtonWidth(Part);
        if (Used > 0.0f && Used + LUILibrary::GetItemSpacing().X + Width <= Room)
        {
            LUILibrary::SameLine();
            Used += LUILibrary::GetItemSpacing().X + Width;
        }
        else
        {
            Used = Width;
        }
        if (LUILibrary::Button(Part, EUIButton::Outline))
        {
            Data.Insert = Part;
        }
        LUILibrary::Tooltip(FString::Format("{}\n{}", Part, Part.Contains("|") ? "Puts in the word that fits the value, such as one for 1 and another for more. Write a word after each colon: {Count|one:coin|other:coins}."
                                                                        : "The game puts a value here."));
    }
}

void WTextDetailsWidget::DrawExamples(const FTranslationFile& File, const FProjectText& Text, const FString& Words)
{
    const TArray<FTextExample> Examples = LTextListsLibrary::GetExamples(Text.Source, Words, File.Language.Code);
    if (Examples.IsEmpty())
    {
        return;
    }
    LUILibrary::Space(4.0f);
    LUILibrary::SectionLabel("In the game");
    static constexpr FUIColumn Columns[] = {FUIColumn::Fixed("Number", 54.0f), FUIColumn::Stretched("Words")};
    if (LUILibrary::BeginTable("Examples", Columns, LUILibrary::GetTableHeight(Examples.Num(), false), false))
    {
        for (const FTextExample& Example : Examples)
        {
            LUILibrary::TableRow();
            LUILibrary::TableColumn();
            LUILibrary::AlignToFields();
            LUILibrary::Text(FString::Format("With {}", Example.Number), EUITone::Faint);
            LUILibrary::TableColumn();
            LUILibrary::AlignToFields();
            LUILibrary::TextClipped(Example.Words.Replace("\n", " "), LUILibrary::GetAvailableSize().X);
            LUILibrary::Tooltip(Example.Words);
        }
        LUILibrary::EndTable();
    }
}

void WTextDetailsWidget::DrawNote(FLocalizationPanelData& Data, MTranslations& Translations, const FProjectText& Text)
{
    LUILibrary::Space(4.0f);
    LUILibrary::SectionLabel("Note for the translator");
    FString Note = Translations.GetNote(Text.Id);
    FUITextArea Field;
    Field.Hint = "What must a translator know?";
    Field.MinLines = 1;
    Field.bUndo = false;
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X);
    if (LUILibrary::TextArea("Note", Note, Field))
    {
        LLocalizationPanelLibrary::Tell(Translations.SetNote(Text.Id, Note));
    }
    Data.bTyping |= LUILibrary::IsHeld();
}

void WTextDetailsWidget::DrawPlaces(FLocalizationPanelData& Data, IEditorContext& Editor, const FProjectText& Text)
{
    LUILibrary::Space(4.0f);
    LUILibrary::SectionLabel(FString::Format("Used in \xC2\xB7 {}", Text.Places.Num()));
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const int32 Count = LMathLibrary::Min(Text.Places.Num(), ShownPlaces);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const FTextPlace& Place = Text.Places[Index];
        const FTextPlaceView View = LTextPlacesLibrary::Describe(Place, Assets);
        const MUIIdScope Scope(FString::Format("Place.{}", Index));
        const float Button = View.Button.IsEmpty() ? 0.0f : LUILibrary::GetButtonWidth(View.Button);
        const float Room = LUILibrary::GetAvailableSize().X - Button - LUILibrary::GetItemSpacing().X;
        const float Title = LMathLibrary::Min(LUILibrary::MeasureText(View.Title), Room);
        LUILibrary::AlignToFields();
        LUILibrary::TextClipped(View.Title, Room);
        LUILibrary::Tooltip(Place.ToText());
        const float Rest = Room - Title - LUILibrary::Scaled(6.0f);
        if (!View.Detail.IsEmpty() && Rest > LUILibrary::Scaled(20.0f))
        {
            LUILibrary::SameLine(6.0f);
            LUILibrary::TextClipped(View.Detail, Rest, EUITone::Faint);
            LUILibrary::Tooltip(Place.ToText());
        }
        if (Button > 0.0f)
        {
            LUILibrary::SameLine();
            LUILibrary::AlignRight(Button);
            if (LUILibrary::Button(View.Button, EUIButton::Outline))
            {
                LLocalizationPanelLibrary::Tell(LTextPlacesLibrary::Open(Data, Editor, Place));
            }
        }
    }
    if (Text.Places.Num() > Count)
    {
        LUILibrary::Text(FString::Format("and {} more", Text.Places.Num() - Count), EUITone::Faint);
    }
}

void WTextDetailsWidget::DrawFits(MTextFits& Fits, const FProjectText& Text, const FString& Words)
{
    const TArray<FTextFit> Found = Fits.Check(Text, Words);
    if (Found.IsEmpty())
    {
        return;
    }
    LUILibrary::Space(4.0f);
    LUILibrary::SectionLabel("Fits");
    for (const FTextFit& Fit : Found)
    {
        const float Room = LUILibrary::GetAvailableSize().X;
        const float Detail = LMathLibrary::Min(LUILibrary::MeasureText(Fit.Detail), Room * 0.7f);
        LUILibrary::TextClipped(Fit.Title, Room - Detail - LUILibrary::GetItemSpacing().X, EUITone::Faint);
        LUILibrary::Tooltip(Fit.Tooltip);
        LUILibrary::SameLine();
        LUILibrary::AlignRight(Detail);
        LUILibrary::TextClipped(Fit.Detail, Detail, Fit.bGood ? EUITone::Ok : EUITone::Error);
        LUILibrary::Tooltip(Fit.Tooltip);
    }
}

void WTextDetailsWidget::DrawUnused(FLocalizationPanelData& Data, MTranslations& Translations, const FTranslationFile& File)
{
    const FLanguageText* const Entry = File.Find(Data.Picked);
    if (Entry == nullptr)
    {
        LUILibrary::TextWrapped("Pick a translation to see it.", EUITone::Faint);
        return;
    }
    const bool bUnsure = File.Status.Unsure.ContainsByPredicate([&Data](const FLanguageText& Each)
    {
        return Each.Id == Data.Picked;
    });
    DrawTitle(Entry->Id, bUnsure ? "Maybe used" : "Not used", bUnsure ? EUITone::Warning : EUITone::Faint);
    LUILibrary::Space(4.0f);
    DrawLabel(Translations.GetSourceName());
    LUILibrary::TextWrapped(Entry->Source);
    LUILibrary::Space(4.0f);
    DrawLabel(File.GetName());
    LUILibrary::TextWrapped(Entry->Text);
    if (!Entry->Place.IsEmpty())
    {
        LUILibrary::Space(4.0f);
        LUILibrary::SectionLabel("Was in");
        LUILibrary::TextWrapped(Entry->Place, EUITone::Muted);
    }
    LUILibrary::Space(6.0f);
    if (bUnsure)
    {
        LUILibrary::TextWrapped("A file of the project cannot be read, or a module is missing, so a text may still use it.", EUITone::Muted);
        return;
    }
    LUILibrary::TextWrapped("The project has no such text any more. The translation stays, in case the text comes back.", EUITone::Muted);
    const MUIDisabledScope Disabled(!File.bRead);
    if (LUILibrary::Button("Remove Translation", EUIButton::Outline, EUIIcon::Trash))
    {
        const FString Id = Data.Picked;
        Data.Picked = LTextListsLibrary::FindBeside(Data.List, Id, 1);
        LLocalizationPanelLibrary::Tell(Translations.RemoveUnused(File.Language.Code, TArrayView<const FString>(&Id, 1)));
    }
    LUILibrary::Tooltip("Remove Translation\nTakes it out of the file. Ctrl Z brings it back.");
}
