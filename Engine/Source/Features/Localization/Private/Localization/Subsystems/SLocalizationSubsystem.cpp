#include "Localization/Subsystems/SLocalizationSubsystem.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Core/Strings/Libraries/LTextFormatLibrary.h"
#include "Core/Strings/Types/FTextArgument.h"
#include "Localization/Libraries/LLanguageFileLibrary.h"
#include "Localization/Libraries/LTestLanguageLibrary.h"
#include "Localization/Types/FLocalizationAssetTypes.h"
#include "Localization/Types/FTextSettings.h"
#include "Platform/Libraries/LPlatformLocaleLibrary.h"
#include "World/Objects/MSession.h"
#include "World/Registries/MComponentRegistry.h"

static constexpr FLogCategory LogLocalization = FLogCategory("Localization");

void SLocalizationSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Scope = ESubsystemScope::Session;
    Type.Phase = EFramePhase::BeforeRender;
    Types.RegisterSubsystem<SLocalizationSubsystem>(MoveTemp(Type));
}

void SLocalizationSubsystem::Initialize(MSession& Session)
{
    Assets = Session.FindSubsystem<const MAssetRegistry>();
    Settings = Session.FindSubsystem<const MSettingRegistry>();
    Reload();
}

void SLocalizationSubsystem::OnSettingsChanged(const FStructInfo& Struct)
{
    if (&Struct == &LReflectionLibrary::GetStruct<FTextSettings>())
    {
        Reload();
    }
}

void SLocalizationSubsystem::OnFrame([[maybe_unused]] float DeltaTime)
{
    // A language that is new has its type in the registry, and one that is gone is still in the list
    const bool bChanged = Assets != nullptr && Assets->GetChangedAssets().ContainsByPredicate([this](FAssetId Id)
    {
        const FAssetEntry* const Entry = Assets->FindAsset(Id);
        return (Entry != nullptr && Entry->Type == FLocalizationAssetTypes::Language) || Languages.ContainsByPredicate([Id](const FLanguageInfo& Info)
        {
            return Info.Asset == Id;
        });
    });
    if (bChanged)
    {
        Reload();
    }
}

void SLocalizationSubsystem::SetPreview(FStringView Code)
{
    if (Preview != Code)
    {
        Preview = FString(Code);
        Reload();
    }
}

FString SLocalizationSubsystem::GetText(const FText& Text) const
{
    const FTranslation Translation = Translate(Text);
    return LTextFormatLibrary::Format(Translation.Words, Translation.Language, [this, &Text](FStringView Name)
    {
        const FTextArgument* const Argument = Text.FindArgument(Name);
        if (Argument == nullptr)
        {
            return TOptional<FTextValue>();
        }
        FTextValue Value;
        Value.Words = Argument->Text.IsEmpty() ? Argument->Value : GetText(Argument->Text);
        Value.Form = Argument->Form;
        return TOptional<FTextValue>(MoveTemp(Value));
    });
}

FTranslation SLocalizationSubsystem::Translate(const FText& Text) const
{
    FTranslation Translation;
    const FString Id = Tables.IsEmpty() ? FString() : Text.GetId();
    for (const FTable& Table : Tables)
    {
        // A translation of other words can say something else, or miss a value
        const FLanguageText* const Found = Table.Texts.Find(Id);
        if (Found != nullptr && (Found->Source.IsEmpty() || Found->Source == Text.GetSource()))
        {
            Translation.Words = Found->Text;
            Translation.Language = Table.Code;
            return Translation;
        }
    }
    Translation.Words = Language == LTestLanguageLibrary::Code ? LTestLanguageLibrary::Translate(Text.GetSource()) : FString(Text.GetSource());
    Translation.Language = SourceLanguage;
    return Translation;
}

void SLocalizationSubsystem::Reload()
{
    const FString Before = Language;
    SourceLanguage = Settings != nullptr ? Settings->GetSettings<FTextSettings>().SourceLanguage : FTextSettings().SourceLanguage;
    FindLanguages();
    Language = PickLanguage();
    Tables.Clear();
    for (FStringView Code = Language; !Code.IsEmpty() && !Code.Equals(SourceLanguage, ECaseSensitivity::Insensitive); Code = GetParent(Code))
    {
        if (const FLanguageInfo* const Info = FindLanguage(Code); Info != nullptr && Info->Asset.IsValid())
        {
            LoadTable(*Info);
        }
    }
    ++Revision;
    if (Language != Before)
    {
        LLogLibrary::Info(LogLocalization, "The language is {}, with {} translated texts.", Language, Tables.IsEmpty() ? 0 : Tables[0].Texts.Num());
    }
}

void SLocalizationSubsystem::FindLanguages()
{
    Languages.Clear();
    for (const FAssetEntry& Entry : Assets != nullptr ? Assets->GetEntries(FLocalizationAssetTypes::Language) : TArray<FAssetEntry>())
    {
        TResult<FLanguage> Head = LLanguageFileLibrary::LoadHead(*Assets, Entry.Id);
        if (Head.IsError())
        {
            LLogLibrary::Error(LogLocalization, "A language is left out. {}", Head.GetError().Message);
            continue;
        }
        if (const FLanguageInfo* const Known = FindLanguage(Head->Code))
        {
            LLogLibrary::Warning(LogLocalization, "{} and {} are both the language {}. The game uses the first one: put the texts of the other in it.",
                Assets->GetDisplayPath(*Assets->FindAsset(Known->Asset)), Assets->GetDisplayPath(Entry), Head->Code);
            continue;
        }
        FLanguageInfo& Info = Languages.Emplace();
        Info.Code = Head->Code;
        Info.Name = Head->Name.IsEmpty() ? Head->Code : Head->Name;
        Info.Asset = Entry.Id;
    }
    if (FindLanguage(SourceLanguage) == nullptr)
    {
        FLanguageInfo& Info = Languages.Emplace();
        Info.Code = SourceLanguage;
        Info.Name = SourceLanguage;
    }
}

FString SLocalizationSubsystem::PickLanguage() const
{
    // A preview whose language is gone shows the one of the player
    if (Preview.Equals(LTestLanguageLibrary::Code, ECaseSensitivity::Insensitive))
    {
        return FString(LTestLanguageLibrary::Code);
    }
    if (const FLanguageInfo* const Previewed = FindClosest(Preview))
    {
        return Previewed->Code;
    }
    const FString Wanted = Settings != nullptr ? Settings->GetSettings<FTextSettings>().Language : FString();
    if (Wanted.IsEmpty())
    {
        // Automated runs read no options of a person, and act the same on every computer
        if (Settings == nullptr || Settings->GetFile(ESettingLayer::User).IsEmpty())
        {
            return SourceLanguage;
        }
        for (const FString& Preferred : LPlatformLocaleLibrary::GetPreferredLanguages())
        {
            if (const FLanguageInfo* const Found = FindClosest(Preferred))
            {
                return Found->Code;
            }
        }
        return SourceLanguage;
    }
    if (Wanted.Equals(LTestLanguageLibrary::Code, ECaseSensitivity::Insensitive))
    {
        return FString(LTestLanguageLibrary::Code);
    }
    if (const FLanguageInfo* const Found = FindClosest(Wanted))
    {
        return Found->Code;
    }
    LLogLibrary::Warning(LogLocalization, "text.Language is {}, which has no language file. The game shows {}.", Wanted, SourceLanguage);
    return SourceLanguage;
}

const FLanguageInfo* SLocalizationSubsystem::FindClosest(FStringView Code) const
{
    for (FStringView Tried = Code; !Tried.IsEmpty(); Tried = GetParent(Tried))
    {
        if (const FLanguageInfo* const Found = FindLanguage(Tried))
        {
            return Found;
        }
    }
    return nullptr;
}

const FLanguageInfo* SLocalizationSubsystem::FindLanguage(FStringView Code) const
{
    return Languages.FindByPredicate([Code](const FLanguageInfo& Info)
    {
        return Info.Code.Equals(Code, ECaseSensitivity::Insensitive);
    });
}

FStringView SLocalizationSubsystem::GetParent(FStringView Code)
{
    const int32 Dash = Code.FindLastChar('-');
    return Dash == IndexNone ? FStringView() : Code.Left(Dash);
}

void SLocalizationSubsystem::LoadTable(const FLanguageInfo& Info)
{
    TResult<FLanguage> File = LLanguageFileLibrary::Load(*Assets, Info.Asset);
    if (File.IsError())
    {
        LLogLibrary::Error(LogLocalization, "The texts of {} are not translated. {}", Info.Name, File.GetError().Message);
        return;
    }
    FTable& Table = Tables.Emplace();
    Table.Code = Info.Code;
    for (FLanguageText& Text : File->Texts)
    {
        if (!Text.Text.IsEmpty())
        {
            FString Id = Text.Id;
            Table.Texts.Add(MoveTemp(Id), MoveTemp(Text));
        }
    }
}
