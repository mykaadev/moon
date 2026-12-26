#include "Application/ConsoleVariables/Libraries/LConsoleVariablesLibrary.h"

#include "Core/Strings/Libraries/LTextSearchLibrary.h"

TArray<FSettingInfo> LConsoleVariablesLibrary::GetShownSettings(const FConsoleVariablesData& Data, const MSettingRegistry& Settings)
{
    TArray<FSettingInfo> Shown;
    for (const FSettingInfo& Setting : Settings.GetSettings())
    {
        const bool bTypeShown = Data.Type == 0 || (Data.Type == 1 && Setting.bCheat) || (Data.Type == 2 && Setting.bReadOnly);
        if (bTypeShown && LTextSearchLibrary::Matches(Data.Filter, {Setting.Name}))
        {
            Shown.Add(Setting);
        }
    }
    return Shown;
}

bool LConsoleVariablesLibrary::CanKeepChanges(const MSettingRegistry& Settings)
{
    return Settings.HasValues(ESettingLayer::Console) && HasUserFile(Settings);
}

bool LConsoleVariablesLibrary::HasUserFile(const MSettingRegistry& Settings)
{
    return !Settings.GetFile(ESettingLayer::User).IsEmpty();
}

TResult<void> LConsoleVariablesLibrary::KeepChanges(MSettingRegistry& Settings)
{
    Settings.MoveValues(ESettingLayer::Console, ESettingLayer::User);
    return Settings.SaveFile(ESettingLayer::User);
}
