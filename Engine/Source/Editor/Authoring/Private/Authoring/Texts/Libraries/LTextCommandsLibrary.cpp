#include "Authoring/Texts/Libraries/LTextCommandsLibrary.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Texts/Libraries/LLanguageJoinLibrary.h"
#include "Authoring/Texts/Objects/MProjectTextSearch.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Localization/Libraries/LLanguageFileLibrary.h"
#include "Localization/Types/FLocalizationAssetTypes.h"
#include "Localization/Types/FTextSettings.h"

// The word for each ETextState in the list
static constexpr FStringView StateNames[] = {"Translated", "Changed", "Wrong", "Missing"};

void LTextCommandsLibrary::Register(MCommandRegistry& Commands, const FAuthoringCommandContext& Context)
{
    FCommandDesc Check("text.check", "Check Translations");
    Check.Category = "Text";
    Check.Description = "Lists what is not translated in each language, for automated checks.";
    Check.Inputs = {
        FCommandInput::MakeOptional("language", "text", "The code of the only language to check, such as fr"),
        FCommandInput::MakeOptional("strict", "bool", "Fail when a text has a problem or cannot be checked, or a translation is missing, changed or wrong"),
    };
    Check.bReadsOnly = true;
    Check.Run = MCommandRegistry::Bind(&LTextCommandsLibrary::Check, Context);
    Commands.Register(MoveTemp(Check));
}

TResult<FCommandResult> LTextCommandsLibrary::Check(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    if (Context.Assets == nullptr || Context.Types == nullptr)
    {
        return MakeError("There is no project, so there are no texts to check.");
    }
    const FString Source = Context.ProjectFile.IsEmpty() ? FString() : LPathLibrary::Combine(LPathLibrary::GetDirectory(Context.ProjectFile), "Source");
    MJobSystem Jobs(MJobSystem::GetDefaultWorkerCount());
    MProjectTextSearch Search(*Context.Assets, *Context.Types, Source, Jobs);
    Search.Finish();
    const FProjectTexts& Texts = Search.GetTexts();
    const TResult<FString> SourceLanguage = GetSourceLanguage(Context);
    ENGINE_RETURN_IF_ERROR(SourceLanguage);
    const TResult<TArray<FLanguage>> Languages = LoadLanguages(Context, *SourceLanguage);
    ENGINE_RETURN_IF_ERROR(Languages);
    const FString Wanted = Arguments.GetArgumentOr("language", "");
    bool bFound = Wanted.IsEmpty();
    TArray<FString> Codes;
    TArray<FString> Lines = {FString::FormatCount(Texts.Texts.Num(), "text", "texts") + " for players."};
    bool bLeft = AddProblems(Texts, Lines);
    for (const FLanguage& Language : *Languages)
    {
        Codes.Add(Language.Code);
        if (Wanted.IsEmpty() || Language.Code.Equals(Wanted, ECaseSensitivity::Insensitive))
        {
            bFound = true;
            bLeft = AddLanguage(Texts, Language, *Languages, *SourceLanguage, Lines) || bLeft;
        }
    }
    if (!bFound)
    {
        return MakeError("The project has no translations for the language '{}'. {}", Wanted,
            Codes.IsEmpty() ? FString("It has no language file yet.") : FString::Format("It has: {}.", FString::Join(Codes, ", ")));
    }
    const FString Report = FString::Join(Lines, "\n");
    if (bLeft && Arguments.IsOn("strict"))
    {
        return MakeError("{}", Report);
    }
    return FCommandResult(Report);
}

TResult<TArray<FLanguage>> LTextCommandsLibrary::LoadLanguages(const FAuthoringCommandContext& Context, FStringView SourceLanguage)
{
    TArray<FLanguage> Languages;
    for (const FAssetEntry& Entry : Context.Assets->GetEntries(FLocalizationAssetTypes::Language))
    {
        TResult<FLanguage> Language = LLanguageFileLibrary::Load(*Context.Assets, Entry.Id);
        ENGINE_RETURN_IF_ERROR(Language);
        if (!Language->Code.Equals(SourceLanguage, ECaseSensitivity::Insensitive))
        {
            Languages.Add(Language.StealValue());
        }
    }
    return Languages;
}

bool LTextCommandsLibrary::AddProblems(const FProjectTexts& Texts, TArray<FString>& Lines)
{
    for (const FTextProblem& Problem : Texts.Problems)
    {
        // Entity files have names of numbers, and two modules can have a code file of one name, so a person needs the file
        const FTextPlace& Place = Problem.Place;
        const FString Where = !Place.File.IsEmpty() && (Problem.bUnread || Place.Line > 0) ? Place.File : Place.ToText();
        Lines.Add(FString::Format("  {}{}: {}", Where, Place.Line > 0 ? FString::Format(", line {}", Place.Line) : FString(), Problem.Message));
    }

    // One line for all words of a value whose type nobody knows
    FString Last;
    for (const FUnknownText& Unknown : Texts.Unknown)
    {
        FTextPlace Place = Unknown.Place;
        Place.Property = Place.Property.Left(LMathLibrary::Max(Place.Property.FindLast("."), 0));
        const FString Where = Place.ToText();
        if (Where != Last && (Last.IsEmpty() || !Where.StartsWith(Last + ".")))
        {
            Lines.Add(FString::Format("  {}: No module has this type now, so nobody can check its texts. Turn on the module that has it, or remove it.", Where));
            Last = Where;
        }
    }
    return !Texts.Problems.IsEmpty() || !Texts.Unknown.IsEmpty();
}

bool LTextCommandsLibrary::AddLanguage(const FProjectTexts& Texts, const FLanguage& Language, const TArray<FLanguage>& Languages, FStringView SourceLanguage, TArray<FString>& Lines)
{
    const FLanguageStatus Status = LLanguageJoinLibrary::Check(Texts, Language, Languages, SourceLanguage);
    const FTextCoverage& Whole = Status.Coverage[0];
    Lines.Add(FString::Format("{} ({}): {} of {} translated, {} %.", Language.Name.IsEmpty() ? Language.Code : Language.Name, Language.Code,
        Whole.Translated, Whole.Texts, Whole.GetPercent()));
    for (int32 Index = 0; Index < Texts.Texts.Num(); ++Index)
    {
        const FTextStatus& Each = Status.Texts[Index];
        if (Each.State == ETextState::Translated)
        {
            continue;
        }
        const FProjectText& Text = Texts.Texts[Index];
        Lines.Add(FString::Format("  {}: {} \"{}\" in {}{}{}", StateNames[static_cast<int32>(Each.State)], Text.Category, Text.Source,
            Text.Places[0].ToText(), Each.Mistakes.IsEmpty() ? "" : ". ", FString::Join(Each.Mistakes, " ")));
    }

    // A translation under an old id counts as missing, as players do not see it
    FLanguage Next = Language;
    TSet<FString> Old;
    for (const FMovedTranslation& Each : LLanguageJoinLibrary::MoveAlong(Texts, Next))
    {
        Old.Add(Each.From);
        Lines.Add(FString::Format("  Moved: {} is {} now. Write its translation under the new id in the language file.", Each.From, Each.To));
    }
    for (const FLanguageText& Each : Status.Unused)
    {
        if (!Old.Contains(Each.Id))
        {
            Lines.Add(FString::Format("  Unused: {} \"{}\"", Each.Id, Each.Text));
        }
    }
    return Whole.Translated < Whole.Texts;
}

TResult<FString> LTextCommandsLibrary::GetSourceLanguage(const FAuthoringCommandContext& Context)
{
    MSettingRegistry Settings;
    const FTextSettings& Texts = Settings.Register<FTextSettings>();
    if (!Context.ProjectFile.IsEmpty())
    {
        ENGINE_RETURN_IF_ERROR(Settings.LoadFile(ESettingLayer::Project, LPathLibrary::Combine(LPathLibrary::GetDirectory(Context.ProjectFile), "Config/Project.ini")));
    }
    return Texts.SourceLanguage;
}
