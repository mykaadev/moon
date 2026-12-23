#include "Developer/ConsoleVariables/Library/FConsoleVariables.h"

TArray<FSettingInfo> FConsoleVariables::GetShownSettings(const FConsoleVariablesData& Data, const MSettings& Settings)
{
    TArray<FSettingInfo> Shown;
    for (const FSettingInfo& Setting : Settings.GetSettings())
    {
        const bool bTypeShown = Data.Type == 0 || (Data.Type == 1 && Setting.bCheat) || (Data.Type == 2 && Setting.bReadOnly);
        if (bTypeShown && (Data.Filter.IsEmpty() || Setting.Name.Contains(Data.Filter, ECaseSensitivity::Insensitive)))
        {
            Shown.Add(Setting);
        }
    }
    return Shown;
}

bool FConsoleVariables::CanKeepChanges(const MSettings& Settings)
{
    return Settings.HasValues(ESettingLayer::Console) && HasUserFile(Settings);
}

bool FConsoleVariables::HasUserFile(const MSettings& Settings)
{
    return !Settings.GetFile(ESettingLayer::User).IsEmpty();
}

TResult<void> FConsoleVariables::KeepChanges(MSettings& Settings)
{
    Settings.MoveValues(ESettingLayer::Console, ESettingLayer::User);
    return Settings.SaveFile(ESettingLayer::User);
}
