#include "Application/ConsoleVariables/Widgets/WConsoleVariablesPanelWidget.h"

#include "Application/ConsoleVariables/Libraries/LConsoleVariablesLibrary.h"
#include "UI/Libraries/LUILibrary.h"

void WConsoleVariablesPanelWidget::Draw(MSettingRegistry& Settings)
{
    // The filter first, then which types of settings show
    static constexpr FStringView EntryTypes[] = {"All", "Cheat", "Read at start"};
    LUILibrary::SetNextWidth(LUILibrary::GetAvailableSize().X - LUILibrary::GetSegmentedWidth(EntryTypes) - LUILibrary::GetItemSpacing().X);
    LUILibrary::SearchBox("Filter", Data.Filter, "Filter, e.g. r. or game.");
    LUILibrary::SameLine();
    static constexpr FStringView EntryTypeTips[] = {"All\nShows every setting.", "Cheat\nShows only settings that count as cheats.",
        "Read at start\nShows only settings that are read once, when the game starts."};
    LUILibrary::Segmented("Type", EntryTypes, Data.Type, EntryTypeTips);

    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Name", 1.3f), FUIColumn::Stretched("Value"), FUIColumn::Fixed("Default", 80.0f),
        FUIColumn::Fixed("Set by", 104.0f), FUIColumn::Fixed("Flags", 90.0f)};
    const float FooterHeight = LUILibrary::GetLineHeight(EUIFont::Text) + LUILibrary::GetItemSpacing().Y * 4.0f + LUILibrary::Scaled(8.0f);
    if (LUILibrary::BeginTable("Variables", Columns, LUILibrary::GetAvailableSize().Y - FooterHeight))
    {
        for (const FSettingInfo& Setting : LConsoleVariablesLibrary::GetShownSettings(Data, Settings))
        {
            DrawRow(Settings, Setting);
        }
        LUILibrary::EndTable();
    }
    DrawFooter(Settings);
}

void WConsoleVariablesPanelWidget::DrawRow(MSettingRegistry& Settings, const FSettingInfo& Setting)
{
    LUILibrary::TableRow();
    LUILibrary::TableColumn();
    if (Setting.Value != Setting.DefaultValue)
    {
        LUILibrary::MarkRowChanged();
    }
    LUILibrary::TextMono(Setting.Name);
    LUILibrary::Tooltip(Setting.Description);
    LUILibrary::TableColumn();
    DrawValueEditor(Settings, Setting);
    LUILibrary::TableColumn();
    LUILibrary::TextMono(Setting.DefaultValue, EUITone::Faint);
    LUILibrary::TableColumn();
    LUILibrary::Tag(MSettingRegistry::GetLayerName(Setting.Source), GetLayerTone(Setting.Source));
    if (Setting.Source == ESettingLayer::Console)
    {
        LUILibrary::SameLine();
        if (LUILibrary::IconButton(EUIIcon::RotateCcw, FString::Format("Undo the console's change to {}", Setting.Name)))
        {
            Settings.ResetValue(Setting.Name, ESettingLayer::Console);
        }
    }
    LUILibrary::TableColumn();
    if (Setting.bCheat)
    {
        LUILibrary::TextInFont("Cheat", EUIFont::Small, EUITone::Error);
    }
    else if (Setting.bReadOnly)
    {
        LUILibrary::TextInFont("Read at start", EUIFont::Small, EUITone::Warning);
    }
    else
    {
        LUILibrary::TextInFont("\xE2\x80\x94", EUIFont::Small, EUITone::Dim);
    }
}

void WConsoleVariablesPanelWidget::DrawFooter(MSettingRegistry& Settings)
{
    static constexpr FStringView SaveLabel = "Save Changes to User";
    const bool bHasUserFile = LConsoleVariablesLibrary::HasUserFile(Settings);
    const float ButtonWidth = LUILibrary::GetButtonWidth(SaveLabel);

    LUILibrary::Separator();
    LUILibrary::Space(2.0f);
    {
        const MUIFontScope Small(EUIFont::Small);
        LUILibrary::AlignToFields();
        LUILibrary::TextClipped("Console changes last until the game quits. Keep one by saving it to your User settings layer.", LUILibrary::GetAvailableSize().X - ButtonWidth - LUILibrary::GetItemSpacing().X, EUITone::Faint);
    }
    LUILibrary::SameLine();
    LUILibrary::AlignRight(ButtonWidth);
    {
        const MUIDisabledScope Disabled(!LConsoleVariablesLibrary::CanKeepChanges(Settings));
        if (LUILibrary::Button(SaveLabel, EUIButton::Outline))
        {
            if (const TResult<void> Kept = LConsoleVariablesLibrary::KeepChanges(Settings); Kept.IsError())
            {
                LUILibrary::Notify(EUINotify::Error, Kept.GetError().Message);
            }
            else
            {
                LUILibrary::Notify(EUINotify::Success, "Saved the changes to your user settings.");
            }
        }
    }
    LUILibrary::Tooltip(bHasUserFile ? "Save Changes to User\nMoves the console's changes into your user settings file." : "Save Changes to User\nThis run keeps no user settings, so there is nowhere to save.");
}

void WConsoleVariablesPanelWidget::DrawValueEditor(MSettingRegistry& Settings, const FSettingInfo& Setting)
{
    const MUIDisabledScope Disabled(Setting.bReadOnly);
    const auto Apply = [&Settings, &Setting](FStringView Value)
    {
        if (const TResult<void> Set = Settings.SetValue(Setting.Name, Value, ESettingLayer::Console); Set.IsError())
        {
            LUILibrary::Notify(EUINotify::Error, Set.GetError().Message);
        }
    };

    if (Setting.Type == ESettingType::Bool)
    {
        bool bValue = Setting.Value == "true";
        if (LUILibrary::Checkbox(FString::Format("##{}", Setting.Name), bValue))
        {
            Apply(bValue ? "true" : "false");
        }
        LUILibrary::Tooltip(FString::Format("{}\nTurns this setting on or off until the game quits.", Setting.Name));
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
        if (LUILibrary::Segmented(Setting.Name, Options, Selected, TipViews))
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
    if (LUILibrary::ValueField(Setting.Name, Text, Options) == EUIFieldEvent::Submitted && Text != Setting.Value)
    {
        Apply(Text);
    }
}

EUITone WConsoleVariablesPanelWidget::GetLayerTone(ESettingLayer Layer)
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
