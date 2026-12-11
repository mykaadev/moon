#include "ProjectSettingsPanel/Library/FProjectSettingsSteps.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Projects/Library/FProjects.h"
#include "Settings/MSettings.h"

FString FProjectSettingsSteps::GetSectionOf(const FSettingInfo& Info)
{
    return Info.Section.IsEmpty() ? FString("Other") : Info.Section;
}

bool FProjectSettingsSteps::IsPreference(MEditor& Editor, FStringView Section)
{
    for (const FSettingInfo& Info : Editor.GetApplication().Get<MSettings>().GetSettings())
    {
        if (Info.bPreference && GetSectionOf(Info) == Section)
        {
            return true;
        }
    }
    return false;
}

FString FProjectSettingsSteps::GetDisplayName(FStringView Name)
{
    const int32 Dot = Name.Find(".");
    const FString Rest(Dot == IndexNone ? Name : Name.Mid(Dot + 1));
    FString Spaced;
    for (int32 Index = 0; Index < Rest.Len(); ++Index)
    {
        const char Character = Rest[Index];
        if (Character == '.')
        {
            Spaced += " \xC2\xB7 ";
            continue;
        }
        if (Index > 0 && FChar::IsUpper(Character) && FChar::IsLower(Rest[Index - 1]))
        {
            Spaced += ' ';
        }
        Spaced += Character;
    }
    return Spaced;
}

FString FProjectSettingsSteps::GetLayerLabel(MEditor& Editor, ESettingLayer Layer)
{
    switch (Layer)
    {
    case ESettingLayer::Default:
        return FString("Default");
    case ESettingLayer::Project:
        return FString("Project");
    case ESettingLayer::Platform:
    {
        const FString& File = Editor.GetApplication().Get<MSettings>().GetFile(ESettingLayer::Platform);
        return File.IsEmpty() ? FString("Platform") : FPath::GetBaseFileName(File);
    }
    case ESettingLayer::User:
        return FString("User");
    case ESettingLayer::CommandLine:
        return FString("Command line");
    case ESettingLayer::Console:
        return FString("Console");
    }
    return FString();
}

EUITone FProjectSettingsSteps::GetLayerTone(ESettingLayer Layer)
{
    switch (Layer)
    {
    case ESettingLayer::Default:
        return EUITone::Muted;
    case ESettingLayer::Project:
        return EUITone::Accent;
    case ESettingLayer::Platform:
        return EUITone::Normal;
    case ESettingLayer::User:
        return EUITone::Ok;
    case ESettingLayer::CommandLine:
    case ESettingLayer::Console:
        return EUITone::Code;
    }
    return EUITone::Muted;
}

ESettingLayer FProjectSettingsSteps::GetTarget(const FProjectSettingsData& Data, MEditor& Editor, FStringView Name)
{
    const TOptional<FSettingInfo> Info = Editor.GetApplication().Get<MSettings>().FindSetting(Name);
    return Info.IsSet() && Info->bPreference ? ESettingLayer::User : Data.Target;
}

FRunResult FProjectSettingsSteps::Warn(const TResult<void>& Result)
{
    if (Result.IsOk())
    {
        return {};
    }
    return {.Message = Result.GetError().Message, .Kind = EUINotify::Warning};
}

FString FProjectSettingsSteps::GetDraft(FProjectSettingsData& Data, FStringView Key, FStringView Value, bool bEditing)
{
    FString& Draft = Data.Drafts.FindOrAdd(FString(Key));
    if (!bEditing || Draft.IsEmpty())
    {
        Draft = FString(Value);
    }
    return Draft;
}

void FProjectSettingsSteps::DescribeAsset(MEditor& Editor, FAssetId Id, EAssetType Type, FString& OutLabel,
    TArray<FAssetChoiceView>& OutChoices)
{
    const MAssetRegistry& Registry = Editor.GetApplication().Get<MAssetRegistry>();
    const FAssetEntry* const Entry = Id.IsValid() ? Registry.Find(Id) : nullptr;
    if (!Id.IsValid())
    {
        OutLabel = FString("None");
    }
    else if (Entry != nullptr)
    {
        OutLabel = MAssetRegistry::GetDisplayName(*Entry);
    }
    else
    {
        OutLabel = FString("Missing");
    }
    OutChoices.Add({.Id = FAssetId(), .Label = FString("None"), .bChosen = !Id.IsValid()});
    for (const FAssetEntry& Candidate : Registry.GetEntries())
    {
        if (Candidate.Type == Type)
        {
            OutChoices.Add({.Id = Candidate.Id,
                .Label = MAssetRegistry::GetDisplayName(Candidate),
                .Path = Registry.GetDisplayPath(Candidate),
                .bChosen = Candidate.Id == Id});
        }
    }
}

bool FProjectSettingsSteps::IsListed(const FProjectSettingsData& Data, const FSettingInfo& Info)
{
    const FString Section = GetSectionOf(Info);
    if (Section == ShortcutsSection || (Data.bModifiedOnly && Info.Source == ESettingLayer::Default))
    {
        return false;
    }
    if (Data.Search.IsEmpty())
    {
        return Section == Data.Section;
    }
    return Info.Name.Contains(Data.Search, ECaseSensitivity::Insensitive)
        || Info.Description.Contains(Data.Search, ECaseSensitivity::Insensitive)
        || Section.Contains(Data.Search, ECaseSensitivity::Insensitive);
}

void FProjectSettingsSteps::SetField(FSettingRowView& Row, FProjectSettingsData& Data, const FSettingInfo& Info, bool bEditing)
{
    if (Info.Type == ESettingType::Bool)
    {
        Row.Field = ESettingField::Check;
        Row.bOn = Info.Value == "true";
    }
    else if (!Info.Options.IsEmpty() && Info.Options.Num() <= 4)
    {
        Row.Field = ESettingField::Choices;
        for (int32 Index = 0; Index < Info.Options.Num(); ++Index)
        {
            Row.Choices.Add(Info.Options[Index]);
            Row.Chosen = Info.Options[Index].Equals(Info.Value, ECaseSensitivity::Insensitive) ? Index : Row.Chosen;
        }
    }
    else
    {
        Row.Field = ESettingField::Text;
        Row.Text = GetDraft(Data, Info.Name, Info.Value, bEditing);
    }
}

void FProjectSettingsSteps::AddLayers(FSettingRowView& Row, MEditor& Editor, const FSettingInfo& Info)
{
    for (int32 Layer = 0; Layer < Info.LayerValues.Num(); ++Layer)
    {
        if (!Info.LayerValues[Layer].IsSet())
        {
            continue;
        }
        const ESettingLayer Kind = static_cast<ESettingLayer>(Layer);
        const bool bInUse = Kind == Info.Source;
        const FString& File = Editor.GetApplication().Get<MSettings>().GetFile(Kind);
        FString Note("in use");
        if (!bInUse)
        {
            Note = File.IsEmpty() ? FString("overridden") : FString::Format("overridden \xC2\xB7 {}", FPath::GetFileName(File));
        }
        Row.Layers.Add({
            .Label = FString::Format("   {}", GetLayerLabel(Editor, Kind)),
            .Value = Info.LayerValues[Layer].GetValue(),
            .Note = MoveTemp(Note),
            .bInUse = bInUse,
        });
    }
}

FRunResult FProjectSettingsSteps::SaveProject(MEditor& Editor, const FProjectDescriptor& Project)
{
    const FString File = Editor.GetProjectFile();
    if (const TResult<void> Saved = FProjects::SaveDescriptor(Project, File); Saved.IsError())
    {
        return Warn(Saved);
    }
    return {
        .Message = FString::Format("Saved {}. The game and the editor use it when they start.", FPath::GetFileName(File)),
        .Kind = EUINotify::Success,
    };
}
