#include "LocalizationPanel/Library/FLocalizationCommands.h"

#include "Application/MApplication.h"
#include "Commands/MCommandArguments.h"
#include "EditorContext/MEditorContext.h"
#include "LocalizationPanel/Library/FLocalizationPanel.h"
#include "LocalizationPanel/Library/FTextPlaces.h"
#include "LocalizationPanel/UI/SLocalizationPanel.h"
#include "TextLists/Library/FTextLists.h"
#include "Translations/MTranslations.h"
#include "UI/MUIContext.h"

// The names of each ETextFilter in text.show
static constexpr FStringView FilterNames[] = {"All", "Missing", "Changed", "Wrong", "Unused"};

void FLocalizationCommands::Register(MEditorTool& Tool, FLocalizationPanelData& Data, MTranslations& Translations, MEditorContext& Editor)
{
    const FCommandInput Text = FCommandInput::MakeRequired("text", "text", "The key of the text, or its words in the source language");
    const FCommandInput Language = FCommandInput::MakeRequired("language", "text", "The code of the language, such as fr");

    FCommandDesc ShowDesc("text.show", "Show Texts");
    ShowDesc.Category = "Text";
    ShowDesc.Description = "Shows the texts of the project in the Localization window.";
    ShowDesc.Inputs = {
        FCommandInput::MakeOptional("language", "text", "The code of the language, such as fr; left out, the one that shows"),
        FCommandInput::MakeOptional("category", "text", "Only this category, such as Items.Names"),
        FCommandInput::MakeOptional("filter", "text", "All, Missing, Changed, Wrong or Unused"),
        FCommandInput::MakeOptional("text", "text", "The key or the words of the text to pick"),
    };
    ShowDesc.Run = [&Data, &Translations, &Editor](const MCommandArguments& Arguments)
    {
        return Show(Arguments, Data, Translations, Editor);
    };
    Tool.RegisterCommand(MoveTemp(ShowDesc));

    FCommandDesc TranslateDesc("text.translate", "Translate Text");
    TranslateDesc.Category = "Text";
    TranslateDesc.Description = "Translates one text into one language and saves it.";
    TranslateDesc.Inputs = {Text, Language, FCommandInput::MakeRequired("to", "text", "The translation; empty takes it away")};
    TranslateDesc.Run = [&Translations](const MCommandArguments& Arguments)
    {
        return Translate(Arguments, Translations);
    };
    Tool.RegisterCommand(MoveTemp(TranslateDesc));

    FCommandDesc NoteDesc("text.note", "Set Note for Translators");
    NoteDesc.Category = "Text";
    NoteDesc.Description = "Tells translators what they must know about a text.";
    NoteDesc.Inputs = {Text, FCommandInput::MakeRequired("to", "text", "The note; empty takes it away")};
    NoteDesc.Run = [&Translations](const MCommandArguments& Arguments)
    {
        return SetNote(Arguments, Translations);
    };
    Tool.RegisterCommand(MoveTemp(NoteDesc));

    FCommandDesc OpenDesc("text.open", "Open Place of Text");
    OpenDesc.Category = "Text";
    OpenDesc.Description = "Goes to a place where a text stands: an entity, an asset or a line of code.";
    OpenDesc.Inputs = {Text, FCommandInput::MakeOptional("place", "number", "Which of its places, from 1; left out, the first")};
    OpenDesc.Run = [&Data, &Translations, &Editor](const MCommandArguments& Arguments)
    {
        return Open(Arguments, Data, Translations, Editor);
    };
    Tool.RegisterCommand(MoveTemp(OpenDesc));

    FCommandDesc PreviewDesc("text.preview", "Preview Language");
    PreviewDesc.Category = "Text";
    PreviewDesc.Description = "Shows the game and the scene in a language until the editor closes. No setting is saved.";
    PreviewDesc.Inputs = {FCommandInput::MakeOptional("language", "text", "The code of the language, or test; left out, the preview ends")};
    PreviewDesc.Run = [&Editor](const MCommandArguments& Arguments)
    {
        return Preview(Arguments, Editor);
    };
    Tool.RegisterCommand(MoveTemp(PreviewDesc));

    FCommandDesc AddDesc("text.addLanguage", "Add Language");
    AddDesc.Category = "Text";
    AddDesc.Description = "Makes the file of a language to translate the project into.";
    AddDesc.Inputs = {Language, FCommandInput::MakeOptional("name", "text", "Its name in its own words; left out, the known one or the code")};
    AddDesc.Run = [&Translations](const MCommandArguments& Arguments)
    {
        return AddLanguage(Arguments, Translations);
    };
    Tool.RegisterCommand(MoveTemp(AddDesc));
}

TResult<FCommandResult> FLocalizationCommands::Show(
    const MCommandArguments& Arguments, FLocalizationPanelData& Data, MTranslations& Translations, MEditorContext& Editor)
{
    Translations.Finish();
    FTextQuery Query;
    Query.Language = Arguments.GetArgumentOr("language", Data.Query.Language);
    Query.Category = Arguments.GetArgumentOr("category", "");
    if (Arguments.FindArgument("language") != nullptr && Translations.Find(Query.Language) == nullptr)
    {
        return MakeError("The project has no translations for the language '{}'. Add the language first.", Query.Language);
    }
    const FString Filter = Arguments.GetArgumentOr("filter", FilterNames[0]);
    int32 Found = IndexNone;
    for (int32 Index = 0; Index < GetArrayCount(FilterNames); ++Index)
    {
        Found = FilterNames[Index].Equals(Filter, ECaseSensitivity::Insensitive) ? Index : Found;
    }
    if (Found == IndexNone)
    {
        return MakeError("'{}' is no filter. Use All, Missing, Changed, Wrong or Unused.", Filter);
    }
    Query.Filter = static_cast<ETextFilter>(Found);
    const FString* const Named = Arguments.FindArgument("text");
    const TResult<const FProjectText*> Text = Named != nullptr ? FindText(Translations, *Named) : TResult<const FProjectText*>(nullptr);
    ENGINE_RETURN_IF_ERROR(Text);
    FLocalizationPanel::ShowTexts(Data, MoveTemp(Query));
    FLocalizationPanel::Update(Data, Translations);
    if (*Text != nullptr)
    {
        if (!Data.List.Ids.Contains((*Text)->Id))
        {
            return MakeError("The text '{}' is not among the ones that show.", *Named);
        }
        FLocalizationPanel::Pick(Data, (*Text)->Id, true);
    }
    Editor.GetApplication().GetUI().FocusPanel(SLocalizationPanel::ToolId);
    return FCommandResult(FString::Format("Showing {}.", FString::FormatCount(Data.List.Ids.Num(), "text", "texts")));
}

TResult<FCommandResult> FLocalizationCommands::Translate(const MCommandArguments& Arguments, MTranslations& Translations)
{
    Translations.Finish();
    const TResult<const FProjectText*> Text = FindText(Translations, Arguments.GetArgument("text"));
    ENGINE_RETURN_IF_ERROR(Text);
    const FString Id = (*Text)->Id;
    ENGINE_RETURN_IF_ERROR(Translations.SetTranslation(Arguments.GetArgument("language"), Id, Arguments.GetArgument("to")));
    Translations.EndStep();
    Translations.Finish();
    const FTranslationFile& File = *Translations.Find(Arguments.GetArgument("language"));
    if (File.HasEdits())
    {
        return MakeError("{} is not saved. {}", File.Title, File.Problem);
    }
    return FCommandResult(FString::Format("Translated {} into {}.", Id, File.GetName()));
}

TResult<FCommandResult> FLocalizationCommands::SetNote(const MCommandArguments& Arguments, MTranslations& Translations)
{
    Translations.Finish();
    const TResult<const FProjectText*> Text = FindText(Translations, Arguments.GetArgument("text"));
    ENGINE_RETURN_IF_ERROR(Text);
    const FString Id = (*Text)->Id;
    ENGINE_RETURN_IF_ERROR(Translations.SetNote(Id, Arguments.GetArgument("to")));
    Translations.EndStep();
    Translations.Finish();
    if (Translations.GetSource().HasEdits())
    {
        return MakeError("{} is not saved. {}", Translations.GetSource().Title, Translations.GetSource().Problem);
    }
    return FCommandResult(FString::Format("Set the note of {}.", Id));
}

TResult<FCommandResult> FLocalizationCommands::Open(
    const MCommandArguments& Arguments, FLocalizationPanelData& Data, MTranslations& Translations, MEditorContext& Editor)
{
    Translations.Finish();
    const TResult<const FProjectText*> Text = FindText(Translations, Arguments.GetArgument("text"));
    ENGINE_RETURN_IF_ERROR(Text);
    const TOptional<int32> Number = Arguments.GetArgumentOr("place", "1").ToInt32();
    const TArray<FTextPlace>& Places = (*Text)->Places;
    if (!Number.IsSet() || !Places.IsValidIndex(*Number - 1))
    {
        return MakeError("The text stands in {}, so the place is a number up to that.", FString::FormatCount(Places.Num(), "place", "places"));
    }
    const FTextPlace Place = Places[*Number - 1];
    ENGINE_RETURN_IF_ERROR(FTextPlaces::Open(Data, Editor, Place));
    return FCommandResult(FString::Format("Opened {}.", Place.ToText()));
}

TResult<FCommandResult> FLocalizationCommands::Preview(const MCommandArguments& Arguments, MEditorContext& Editor)
{
    ENGINE_RETURN_IF_ERROR(FLocalizationPanel::Preview(Editor, Arguments.GetArgumentOr("language", "")));
    return FCommandResult(FString::Format("The game shows {}.", FLocalizationPanel::GetShownLanguage(Editor)));
}

TResult<FCommandResult> FLocalizationCommands::AddLanguage(const MCommandArguments& Arguments, MTranslations& Translations)
{
    Translations.Finish();
    ENGINE_RETURN_IF_ERROR(Translations.AddLanguage(Arguments.GetArgument("language"), Arguments.GetArgumentOr("name", "")));
    const FTranslationFile* const File = Translations.Find(Arguments.GetArgument("language").TrimStartAndEnd());
    return FCommandResult(FString::Format("Made {}.", File != nullptr ? File->Title : FString("the language")));
}

TResult<const FProjectText*> FLocalizationCommands::FindText(const MTranslations& Translations, const FString& Named)
{
    if (const FProjectText* const Text = Translations.GetTexts().Find(Named))
    {
        return Text;
    }
    const FProjectText* const Text = Translations.GetTexts().Texts.FindByPredicate([&Named](const FProjectText& Each)
    {
        return Each.Source == Named;
    });
    if (Text == nullptr)
    {
        return MakeError("The project has no text '{}'. Give its key, or its words in the source language.", Named);
    }
    return Text;
}
