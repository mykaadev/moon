#include "DeveloperTools/UI/SDeveloperConsole.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/Data/FApplicationPanels.h"
    #include "Application/MApplication.h"
    #include "Console/MConsole.h"
    #include "DeveloperTools/Library/FDeveloperConsole.h"
    #include "Settings/MSettings.h"
    #include "UI/MUIContext.h"
    #include "UI/Widgets/SUI.h"

SDeveloperConsole::SDeveloperConsole(MApplication& InApplication, TOptional<EKey> InToggleKey)
    : Application(InApplication)
{
    Data.ToggleKey = InToggleKey;
}

SDeveloperConsole::~SDeveloperConsole()
{
    ENGINE_CHECKF(!Data.bStarted, "SDeveloperConsole::Stop was not called before it was destroyed.");
}

void SDeveloperConsole::Start()
{
    FDeveloperConsole::Start(Data, Application);
    FUIPanelDesc Variables(FApplicationPanels::ConsoleVariables, "Console Variables");
    Variables.Group = FUIPanelGroups::Debug;
    Variables.MenuOrder = 30;
    Variables.Icon = EUIIcon::Settings;
    Variables.DefaultDock = EUIDock::Bottom;
    Variables.bOpenByDefault = false;
    Variables.Draw = [this]()
    {
        DrawVariablesPanel();
    };
    Application.GetUI().GetPanels().Register(MoveTemp(Variables));
}

void SDeveloperConsole::Stop()
{
    if (Data.bStarted)
    {
        Application.GetUI().GetPanels().Unregister(FApplicationPanels::ConsoleVariables);
    }
    FDeveloperConsole::Stop(Data, Application);
}

void SDeveloperConsole::Update()
{
    FDeveloperConsole::Update(Data, Application);
    if (Data.bOpen)
    {
        DrawConsole();
    }
    if (FDeveloperConsole::IsStatsShown(Data))
    {
        DrawStats();
    }
}

void SDeveloperConsole::DrawConsole()
{
    // A see-through strip over the top half of the game, with an accent edge below
    const FVector2 WorkPosition = SUI::GetWorkPosition();
    const FVector2 WorkSize = SUI::GetWorkSize();
    const float Height = FMath::Max(WorkSize.Y * 0.52f, SUI::Scaled(220.0f));
    ConsoleBottom = WorkPosition.Y + Height;
    SUI::BeginOverlay("Console", WorkPosition, FVector2(WorkSize.X, Height), EUIOverlay::Strip, true);
    const float InputHeight = SUI::GetItemSpacing().Y * 3.0f + SUI::Scaled(2.0f) + SUI::GetFieldHeight(EUIFont::Mono) + SUI::Scaled(2.0f);
    SUI::BeginLog("Output", FVector2(0.0f, SUI::GetAvailableSize().Y - InputHeight), EUILog::Plain);
    for (const FConsoleLine& Line : Application.GetConsole().GetLines())
    {
        SUI::LogLine(Line.Text, GetLineTone(Line.Tone));
    }
    SUI::EndLog(true);

    // The input line: a rule above it, the prompt and the field
    SUI::Separator();
    SUI::Space(2.0f);
    SUI::Indent(10.0f);
    {
        const SUIFontScope Mono(EUIFont::Mono);
        SUI::AlignToFields();
        SUI::Text("\xE2\x80\xBA", EUITone::Accent);
    }
    SUI::SameLine(8.0f);
    const FString Before = Data.Input;
    FString Input = Data.Input;
    const EUIFieldEvent Event = SUI::CommandField("Input", Input, "Type a command or variable. Tab completes, \xE2\x86\x91 \xE2\x86\x93 history", Data.bFocusInput,
        [this](EUIFieldKey Key)
    {
        return FDeveloperConsole::OnFieldKey(Data, Application, Key);
    });
    SUI::Unindent(10.0f);
    FDeveloperConsole::FocusHandled(Data);
    FDeveloperConsole::SetInput(Data, Input, Before);
    if (Event == EUIFieldEvent::Submitted)
    {
        FDeveloperConsole::Submit(Data, Application);
    }
    else if (Event == EUIFieldEvent::Cancelled)
    {
        FDeveloperConsole::Close(Data);
    }
    SUI::EndOverlay();

    if (Data.bOpen && !Data.Suggestions.IsEmpty())
    {
        DrawSuggestions(WorkPosition.Y + Height);
    }
}

void SDeveloperConsole::DrawSuggestions(float Top)
{
    // Under the typed text, in the columns name, type, value and description
    static constexpr FUIColumn Columns[] = {FUIColumn::Fixed("Name", 170.0f), FUIColumn::Fixed("Type", 70.0f), FUIColumn::Fixed("Value", 70.0f), FUIColumn::Stretched("Description")};
    const float Width = FMath::Min(SUI::Scaled(520.0f), SUI::GetWorkSize().X - SUI::Scaled(34.0f));
    SUI::BeginOverlay("ConsoleSuggestions", FVector2(SUI::GetWorkPosition().X + SUI::Scaled(24.0f),
        Top - SUI::Scaled(2.0f)), FVector2(Width, 0.0f), EUIOverlay::Popup, true);
    if (SUI::BeginTable("Suggestions", Columns, SUI::GetTableHeight(Data.Suggestions.Num(), false), false))
    {
        for (int32 Index = 0; Index < Data.Suggestions.Num(); ++Index)
        {
            const FConsoleSuggestion& Suggestion = Data.Suggestions[Index];
            SUI::TableRow();
            SUI::TableColumn();
            if (SUI::SelectableRow(Suggestion.Label, Index == Data.SelectedSuggestion))
            {
                FDeveloperConsole::PickSuggestion(Data, Index);
            }
            SUI::TextMono(Suggestion.Label);
            SUI::TableColumn();
            SUI::TextInFont(Suggestion.Type, EUIFont::MonoSmall, EUITone::Code);
            SUI::TableColumn();
            SUI::TextMono(Suggestion.Value, EUITone::Warning);
            SUI::TableColumn();
            SUI::TextInFont(Suggestion.Description, EUIFont::Small, EUITone::Faint);
        }
        SUI::EndTable();
    }
    SUI::EndOverlay();
}

void SDeveloperConsole::DrawStats()
{
    // Measured each frame, so the corner fits its text
    const TArray<FString> Lines = FDeveloperConsole::GetStatsLines(Data, Application);
    float Width = 0.0f;
    for (const FString& Line : Lines)
    {
        Width = FMath::Max(Width, SUI::MeasureText(Line, EUIFont::Mono));
    }
    Width += SUI::Scaled(18.0f);

    // The top-right corner of the game, between the docked panels and below the console
    const float Top = FMath::Max(SUI::GetCentralPosition().Y, Data.bOpen ? ConsoleBottom : 0.0f);
    const FVector2 Position = FVector2(SUI::GetCentralPosition().X + SUI::GetCentralSize().X - Width - SUI::Scaled(10.0f), Top + SUI::Scaled(10.0f));
    SUI::BeginOverlay("Stats", Position, FVector2(Width, 0.0f), EUIOverlay::Corner, false);
    for (const FString& Line : Lines)
    {
        SUI::TextMono(Line, Line == "Insights paused" ? EUITone::Warning : EUITone::Ok);
    }
    SUI::EndOverlay();
}

void SDeveloperConsole::DrawVariablesPanel()
{
    // The filter first, then which types of settings show
    static constexpr FStringView EntryTypes[] = {"All", "Cheat", "Read at start"};
    SUI::SetNextWidth(SUI::GetAvailableSize().X - SUI::GetSegmentedWidth(EntryTypes) - SUI::GetItemSpacing().X);
    FString Filter = Data.VariableFilter;
    if (SUI::SearchBox("Filter", Filter, "Filter, e.g. r. or game."))
    {
        FDeveloperConsole::SetVariableFilter(Data, Filter);
    }
    SUI::SameLine();
    int32 Type = Data.VariableTypeFilter;
    if (SUI::Segmented("Type", EntryTypes, Type))
    {
        FDeveloperConsole::SetVariableType(Data, Type);
    }

    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Name", 1.3f), FUIColumn::Stretched("Value"), FUIColumn::Fixed("Default", 80.0f),
        FUIColumn::Fixed("Set by", 104.0f), FUIColumn::Fixed("Flags", 90.0f)};
    const float FooterHeight = SUI::GetLineHeight(EUIFont::Text) + SUI::GetItemSpacing().Y * 4.0f + SUI::Scaled(8.0f);
    if (SUI::BeginTable("Variables", Columns, SUI::GetAvailableSize().Y - FooterHeight))
    {
        for (const FSettingInfo& Setting : FDeveloperConsole::GetShownSettings(Data, Application.GetSubsystem<MSettings>()))
        {
            DrawVariableRow(Setting);
        }
        SUI::EndTable();
    }
    DrawVariablesFooter();
}

void SDeveloperConsole::DrawVariableRow(const FSettingInfo& Setting)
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
    DrawValueEditor(Setting);
    SUI::TableColumn();
    SUI::TextMono(Setting.DefaultValue, EUITone::Faint);
    SUI::TableColumn();
    SUI::Tag(MSettings::GetLayerName(Setting.Source), GetLayerTone(Setting.Source));
    if (Setting.Source == ESettingLayer::Console)
    {
        SUI::SameLine();
        if (SUI::IconButton(EUIIcon::RotateCcw, FString::Format("Undo the console's change to {}", Setting.Name)))
        {
            FDeveloperConsole::ResetValue(Application, Setting.Name);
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

void SDeveloperConsole::DrawVariablesFooter()
{
    static constexpr FStringView SaveLabel = "Save Changes to User";
    const bool bHasUserFile = FDeveloperConsole::HasUserFile(Application.GetSubsystem<MSettings>());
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
        const SUIDisabledScope Disabled(!FDeveloperConsole::CanKeepChanges(Application.GetSubsystem<MSettings>()));
        if (SUI::Button(SaveLabel, EUIButton::Outline))
        {
            if (const TResult<void> Kept = FDeveloperConsole::KeepChanges(Application); Kept.IsError())
            {
                SUI::Notify(EUINotify::Error, Kept.GetError().Message);
            }
            else
            {
                SUI::Notify(EUINotify::Success, "Saved the changes to your user settings.");
            }
        }
    }
    SUI::Tooltip(bHasUserFile ? "Moves the console's changes into your user settings file." : "This run keeps no user settings, so there is nowhere to save.");
}

void SDeveloperConsole::DrawValueEditor(const FSettingInfo& Setting)
{
    const SUIDisabledScope Disabled(Setting.bReadOnly);
    const auto Apply = [this, &Setting](FStringView Value)
    {
        if (const TResult<void> Set = FDeveloperConsole::SetValue(Application, Setting.Name, Value); Set.IsError())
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
        return;
    }
    if (!Setting.Options.IsEmpty())
    {
        TArray<FStringView> Options;
        int32 Selected = 0;
        for (int32 Index = 0; Index < Setting.Options.Num(); ++Index)
        {
            Options.Add(Setting.Options[Index]);
            Selected = Setting.Options[Index] == Setting.Value ? Index : Selected;
        }
        if (SUI::Segmented(Setting.Name, Options, Selected))
        {
            Apply(Setting.Options[Selected]);
        }
        return;
    }

    FString Text = Setting.Value;
    FUIValueField Options;
    Options.Font = EUIFont::Mono;
    Options.Check = [this, &Setting](FStringView Typed)
    {
        return Application.GetSubsystem<MSettings>().CheckValue(Setting.Name, Typed);
    };
    if (SUI::ValueField(Setting.Name, Text, Options) == EUIFieldEvent::Submitted && Text != Setting.Value)
    {
        Apply(Text);
    }
}

EUITone SDeveloperConsole::GetLineTone(EConsoleTone Tone)
{
    switch (Tone)
    {
    case EConsoleTone::Normal:  return EUITone::Muted;
    case EConsoleTone::Input:   return EUITone::Normal;
    case EConsoleTone::Muted:   return EUITone::Faint;
    case EConsoleTone::Success: return EUITone::Ok;
    case EConsoleTone::Warning: return EUITone::Warning;
    case EConsoleTone::Error:   return EUITone::Error;
    }
    return EUITone::Normal;
}

EUITone SDeveloperConsole::GetLayerTone(ESettingLayer Layer)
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

#endif
