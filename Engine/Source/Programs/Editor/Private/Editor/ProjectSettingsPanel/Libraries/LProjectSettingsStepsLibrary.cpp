#include "Editor/ProjectSettingsPanel/Libraries/LProjectSettingsStepsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Projects/Libraries/LProjectsLibrary.h"

FString LProjectSettingsStepsLibrary::GetSectionOf(const FSettingInfo& Info)
{
    return Info.Section.IsEmpty() ? FString("Other") : Info.Section;
}

FString LProjectSettingsStepsLibrary::GetDisplayName(FStringView Name)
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
        if (Index > 0 && LCharLibrary::IsUpper(Character) && LCharLibrary::IsLower(Rest[Index - 1]))
        {
            Spaced += ' ';
        }
        Spaced += Character;
    }
    return Spaced;
}

FString LProjectSettingsStepsLibrary::GetLayerLabel(MEditor& Editor, ESettingLayer Layer)
{
    switch (Layer)
    {
    case ESettingLayer::Default:
        return FString("Default");
    case ESettingLayer::Project:
        return FString("Project");
    case ESettingLayer::Platform:
    {
        const FString& File = Editor.GetApplication().GetSubsystem<MSettingRegistry>().GetFile(ESettingLayer::Platform);
        return File.IsEmpty() ? FString("Platform") : LPathLibrary::GetBaseFileName(File);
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

EUITone LProjectSettingsStepsLibrary::GetLayerTone(ESettingLayer Layer)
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

ESettingLayer LProjectSettingsStepsLibrary::GetTarget(MEditor& Editor, FStringView Name)
{
    const TOptional<FSettingInfo> Info = Editor.GetApplication().GetSubsystem<MSettingRegistry>().FindSetting(Name);
    return Info.IsSet() && Info->bPreference ? ESettingLayer::User : ESettingLayer::Project;
}

bool LProjectSettingsStepsLibrary::IsListed(const FProjectSettingsData& Data, const FSettingInfo& Info)
{
    const FString Section = GetSectionOf(Info);
    if (Section == MEditor::ShortcutsSection)
    {
        return false;
    }
    if (Data.Search.IsEmpty())
    {
        return Section == Data.Section;
    }
    return LTextSearchLibrary::Matches(Data.Search, {Info.Name, Info.Description, Section});
}

void LProjectSettingsStepsLibrary::SetField(FSettingRowView& Row, const FSettingInfo& Info)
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
        Row.Text = Info.Value;
    }
}

void LProjectSettingsStepsLibrary::AddLayers(FSettingRowView& Row, MEditor& Editor, const FSettingInfo& Info)
{
    for (int32 Layer = 0; Layer < Info.LayerValues.Num(); ++Layer)
    {
        if (!Info.LayerValues[Layer].IsSet())
        {
            continue;
        }
        const ESettingLayer Type = static_cast<ESettingLayer>(Layer);
        const bool bInUse = Type == Info.Source;
        FSettingLayerView View;
        View.Label = FString::Format("   {}", GetLayerLabel(Editor, Type));
        View.Value = Info.LayerValues[Layer].GetValue();
        View.Note = FString(bInUse ? "in use" : "overridden");
        View.bInUse = bInUse;
        Row.Layers.Add(MoveTemp(View));
    }
}

TResult<FString> LProjectSettingsStepsLibrary::SaveProject(MEditor& Editor, const FProjectDescriptor& Project)
{
    const FString File = Editor.GetProjectFile();
    ENGINE_RETURN_IF_ERROR(LProjectsLibrary::SaveDescriptor(Project, File));
    return FString::Format("Saved {}. The game and the editor use it when they start.", LPathLibrary::GetFileName(File));
}
