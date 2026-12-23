#include "Developer/ConsoleVariables/UI/SConsoleVariablesPanel.h"

#include "Developer/ConsoleVariables/Library/FConsoleVariables.h"
#include "UI/Widgets/SUI.h"

void SConsoleVariablesPanel::Draw(MSettings& Settings)
{
    // The filter first, then which types of settings show
    static constexpr FStringView EntryTypes[] = {"All", "Cheat", "Read at start"};
    SUI::SetNextWidth(SUI::GetAvailableSize().X - SUI::GetSegmentedWidth(EntryTypes) - SUI::GetItemSpacing().X);
    SUI::SearchBox("Filter", Data.Filter, "Filter, e.g. r. or game.");
    SUI::SameLine();
    static constexpr FStringView EntryTypeTips[] = {"All\nShows every setting.", "Cheat\nShows only settings that count as cheats.",
        "Read at start\nShows only settings that are read once, when the game starts."};
    SUI::Segmented("Type", EntryTypes, Data.Type, EntryTypeTips);

    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Name", 1.3f), FUIColumn::Stretched("Value"), FUIColumn::Fixed("Default", 80.0f),
        FUIColumn::Fixed("Set by", 104.0f), FUIColumn::Fixed("Flags", 90.0f)};
    const float FooterHeight = SUI::GetLineHeight(EUIFont::Text) + SUI::GetItemSpacing().Y * 4.0f + SUI::Scaled(8.0f);
    if (SUI::BeginTable("Variables", Columns, SUI::GetAvailableSize().Y - FooterHeight))
    {
        for (const FSettingInfo& Setting : FConsoleVariables::GetShownSettings(Data, Settings))
        {
            DrawRow(Settings, Setting);
        }
        SUI::EndTable();
    }
    DrawFooter(Settings);
}

void SConsoleVariablesPanel::DrawRow(MSettings& Settings, const FSettingInfo& Setting)
{
    SUI::TableRow();
    SUI::TableColumn();
    if (Setting.Value != Setting.DefaultValue)
    {
        SUI::MarkRowChanged();
    }
    SUI::TextMono(Setting.Name);
    SUI::Tooltip(Setting.Description);
    SUI::TableColumn();
    DrawValueEditor(Settings, Setting);
    SUI::TableColumn();
    SUI::TextMono(Setting.DefaultValue, EUITone::Faint);
    SUI::TableColumn();
    SUI::Tag(MSettings::GetLayerName(Setting.Source), GetLayerTone(Setting.Source));
    if (Setting.Source == ESettingLayer::Console)
    {
        SUI::SameLine();
        if (SUI::IconButton(EUIIcon::RotateCcw, FString::Format("Undo the console's change to {}", Setting.Name)))
        {
            Settings.ResetValue(Setting.Name, ESettingLayer::Console);
        }
    }
    SUI::TableColumn();
    if (Setting.bCheat)
    {
        SUI::TextInFont("Cheat", EUIFont::Small, EUITone::Error);
    }
    else if (Setting.bReadOnly)
    {
        SUI::TextInFont("Read at start", EUIFont::Small, EUITone::Warning);
    }
    else
    {
        SUI::TextInFont("\xE2\x80\x94", EUIFont::Small, EUITone::Dim);
    }
}

void SConsoleVariablesPanel::DrawFooter(MSettings& Settings)
{
    static constexpr FStringView SaveLabel = "Save Changes to User";
    const bool bHasUserFile = FConsoleVariables::HasUserFile(Settings);
    const float ButtonWidth = SUI::GetButtonWidth(SaveLabel);

    SUI::Separator();
    SUI::Space(2.0f);
    {
        const SUIFontScope Small(EUIFont::Small);
        SUI::AlignToFields();
        SUI::TextClipped("Console changes last until the game quits. Keep one by saving it to your User settings layer.", SUI::GetAvailableSize().X - ButtonWidth - SUI::GetItemSpacing().X, EUITone::Faint);
    }
    SUI::SameLine();
    SUI::AlignRight(ButtonWidth);
    {
        const SUIDisabledScope Disabled(!FConsoleVariables::CanKeepChanges(Settings));
        if (SUI::Button(SaveLabel, EUIButton::Outline))
        {
            if (const TResult<void> Kept = FConsoleVariables::KeepChanges(Settings); Kept.IsError())
            {
                SUI::Notify(EUINotify::Error, Kept.GetError().Message);
            }
            else
            {
                SUI::Notify(EUINotify::Success, "Saved the changes to your user settings.");
            }
        }
    }
    SUI::Tooltip(bHasUserFile ? "Save Changes to User\nMoves the console's changes into your user settings file." : "Save Changes to User\nThis run keeps no user settings, so there is nowhere to save.");
}

void SConsoleVariablesPanel::DrawValueEditor(MSettings& Settings, const FSettingInfo& Setting)
{
    const SUIDisabledScope Disabled(Setting.bReadOnly);
    const auto Apply = [&Settings, &Setting](FStringView Value)
    {
        if (const TResult<void> Set = Settings.SetValue(Setting.Name, Value, ESettingLayer::Console); Set.IsError())
        {
            SUI::Notify(EUINotify::Error, Set.GetError().Message);
        }
    };

    if (Setting.Type == ESettingType::Bool)
    {
        bool bValue = Setting.Value == "true";
        if (SUI::Checkbox(FString::Format("##{}", Setting.Name), bValue))
        {
            Apply(bValue ? "true" : "false");
        }
        SUI::Tooltip(FString::Format("{}\nTurns this setting on or off until the game quits.", Setting.Name));
        return;
    }
    if (!Setting.Options.IsEmpty())
    {
        TArray<FStringView> Options;
        TArray<FString> Tips;
        int32 Selected = 0;
        for (int32 Index = 0; Index < Setting.Options.Num(); ++Index)
        {
            Options.Add(Setting.Options[Index]);
            Tips.Add(FString::Format("{}\nSets {} to this value until the game quits.", Setting.Options[Index], Setting.Name));
            Selected = Setting.Options[Index] == Setting.Value ? Index : Selected;
        }
        TArray<FStringView> TipViews;
        for (const FString& Tip : Tips)
        {
            TipViews.Add(Tip);
        }
        if (SUI::Segmented(Setting.Name, Options, Selected, TipViews))
        {
            Apply(Setting.Options[Selected]);
        }
        return;
    }

    FString Text = Setting.Value;
    FUIValueField Options;
    Options.Font = EUIFont::Mono;
    Options.Check = [&Settings, &Setting](FStringView Typed)
    {
        return Settings.CheckValue(Setting.Name, Typed);
    };
    if (SUI::ValueField(Setting.Name, Text, Options) == EUIFieldEvent::Submitted && Text != Setting.Value)
    {
        Apply(Text);
    }
}

EUITone SConsoleVariablesPanel::GetLayerTone(ESettingLayer Layer)
{
    switch (Layer)
    {
    case ESettingLayer::Default:     return EUITone::Muted;
    case ESettingLayer::Project:     return EUITone::Accent;
    case ESettingLayer::Platform:    return EUITone::Accent;
    case ESettingLayer::User:        return EUITone::Ok;
    case ESettingLayer::CommandLine: return EUITone::Code;
    case ESettingLayer::Console:     return EUITone::Warning;
    }
    return EUITone::Muted;
}
