#include "Application/UI/SDeveloperConsole.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/MApplication.h"
    #include "UI/Widgets/SUI.h"
    #include "UI/MUIContext.h"

// The id of the Console Variables panel
static constexpr FStringView VariablesPanelId = "Debug.ConsoleVariables";

SDeveloperConsole::SDeveloperConsole(MApplication& InApplication, TOptional<EKey> InToggleKey)
    : Application(InApplication)
    , ToggleKey(InToggleKey)
{
}

SDeveloperConsole::~SDeveloperConsole()
{
    ENGINE_CHECKF(!bStarted, "SDeveloperConsole::Stop was not called before it was destroyed.");
}

void SDeveloperConsole::Start()
{
    MConsole& Console = Application.GetConsole();
    Console.RegisterCommand({
        .Name = "stat fps",
        .Description = "Show or hide the frame rate",
        .Run = [this](MConsole&, TArrayView<const FString>)
        {
            bShowFrameRate = !bShowFrameRate;
        },
    });
    Console.RegisterCommand({
        .Name = "stat unit",
        .Description = "Show or hide the frame, game, render and UI times",
        .Run = [this](MConsole&, TArrayView<const FString>)
        {
            bShowFrameTimes = !bShowFrameTimes;
        },
    });
    Console.RegisterCommand({
        .Name = "stat none",
        .Description = "Hide the stats",
        .Run = [this](MConsole&, TArrayView<const FString>)
        {
            bShowFrameRate = false;
            bShowFrameTimes = false;
        },
    });

    Application.GetUI().GetPanels().Register({
        .Id = FString(VariablesPanelId),
        .Title = "Console Variables",
        .Group = "Debug",
        .Icon = EUIIcon::Settings,
        .DefaultDock = EUIDock::Bottom,
        .bOpenByDefault = false,
        .Draw = [this]()
        {
            DrawVariablesPanel();
        },
    });
    #if ENGINE_BUILD_DEBUG
    static constexpr FStringView BuildName = "Debug";
    #else
    static constexpr FStringView BuildName = "Development";
    #endif
    Application.GetConsole().Print(FString::Format("{} \xC2\xB7 {} \xC2\xB7 console ready. Type help.", Application.GetTitle(), BuildName), EConsoleTone::Muted);
    bStarted = true;
}

void SDeveloperConsole::Stop()
{
    if (!bStarted)
    {
        return;
    }
    MConsole& Console = Application.GetConsole();
    Console.UnregisterCommand("stat fps");
    Console.UnregisterCommand("stat unit");
    Console.UnregisterCommand("stat none");
    Application.GetUI().GetPanels().Unregister(VariablesPanelId);
    bStarted = false;
}

void SDeveloperConsole::Update()
{
    bJustOpened = false;
    if (ToggleKey.IsSet() && Application.GetInput().WasKeyPressed(ToggleKey.GetValue()))
    {
        bOpen = !bOpen;
        bJustOpened = bOpen;
        bFocusInput = bOpen;
    }
    if (bOpen)
    {
        DrawConsole();
    }
    if (bShowFrameRate || bShowFrameTimes)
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
    MConsole& Console = Application.GetConsole();

    ConsoleBottom = WorkPosition.Y + Height;
    SUI::BeginOverlay("Console", WorkPosition, {WorkSize.X, Height}, EUIOverlay::Strip, true);
    // The input line: a rule, a little space, the field, and the accent edge under it
    const float InputHeight = SUI::GetItemSpacing().Y * 3.0f + SUI::Scaled(2.0f) + SUI::GetFieldHeight(EUIFont::Mono) + SUI::Scaled(2.0f);
    SUI::BeginLog("Output", {0.0f, SUI::GetAvailableSize().Y - InputHeight}, EUILog::Plain);
    for (const FConsoleLine& Line : Console.GetLines())
    {
        SUI::LogLine(Line.Text, GetLineTone(Line.Tone));
    }
    SUI::EndLog(true);

    // The suggestions follow what was typed by the last frame, so Tab completes what the user sees
    Suggestions = Console.GetSuggestions(Input, MaxSuggestions);
    SelectedSuggestion = FMath::Clamp(SelectedSuggestion, 0, FMath::Max(Suggestions.Num() - 1, 0));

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
    const FString Before = Input;
    const EUIFieldEvent Event = SUI::CommandField("Input", Input, "Type a command or variable. Tab completes, \xE2\x86\x91 \xE2\x86\x93 history", bFocusInput,
        [this](EUIFieldKey Key)
        {
            return OnFieldKey(Key);
        });
    SUI::Unindent(10.0f);
    bFocusInput = false;

    // The key that opened the console does not type into it
    if (bJustOpened)
    {
        Input = Before;
    }
    if (Input != Before)
    {
        SelectedSuggestion = 0;
    }
    if (Event == EUIFieldEvent::Submitted)
    {
        Console.Execute(Input);
        Input.Clear();
        HistoryIndex = -1;
        SelectedSuggestion = 0;
        bFocusInput = true;
    }
    else if (Event == EUIFieldEvent::Cancelled)
    {
        bOpen = false;
    }
    SUI::EndOverlay();

    if (bOpen && !Suggestions.IsEmpty())
    {
        DrawSuggestions(WorkPosition.Y + Height);
    }
}

void SDeveloperConsole::DrawSuggestions(float Top)
{
    // Under the typed text, in the columns name, type, value and description
    static constexpr FUIColumn Columns[] = {{"Name", 170.0f}, {"Type", 70.0f}, {"Value", 70.0f}, {"Description", 0.0f, 1.0f}};
    const float Width = FMath::Min(SUI::Scaled(520.0f), SUI::GetWorkSize().X - SUI::Scaled(34.0f));
    SUI::BeginOverlay("ConsoleSuggestions", {SUI::GetWorkPosition().X + SUI::Scaled(24.0f), Top - SUI::Scaled(2.0f)}, {Width, 0.0f}, EUIOverlay::Popup, true);
    if (SUI::BeginTable("Suggestions", Columns, SUI::GetTableHeight(Suggestions.Num(), false), false))
    {
        for (int32 Index = 0; Index < Suggestions.Num(); ++Index)
        {
            const FConsoleSuggestion& Suggestion = Suggestions[Index];
            SUI::TableRow();
            SUI::TableColumn();
            if (SUI::SelectableRow(Suggestion.Label, Index == SelectedSuggestion))
            {
                Input = Suggestion.Completion;
                SelectedSuggestion = 0;
                bFocusInput = true;
            }
            SUI::TextMono(Suggestion.Label);
            SUI::TableColumn();
            SUI::TextInFont(Suggestion.Type, EUIFont::MonoSmall, EUITone::Prefab);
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
    TArray<FString> Lines;
    const float FrameRate = Application.GetFrameRate();
    if (bShowFrameRate)
    {
        Lines.Add(FrameRate > 0.0f ? FString::Format("{:.0f} fps  {:.2f} ms", FrameRate, 1000.0f / FrameRate) : FString("measuring\xE2\x80\xA6"));
    }
    if (bShowFrameTimes)
    {
        // The newest complete frame of the trace: the loop records its own zones
        const TOptional<FSettingInfo> MaxStepsSetting = Application.GetSettings().FindSetting("p.MaxStepsPerFrame");
        const FString MaxSteps = MaxStepsSetting.IsSet() ? MaxStepsSetting->Value : FString("?");
        FTrace::ReadFrames([&Lines, &MaxSteps](TArrayView<const FTraceFrame> Frames)
        {
            if (Frames.IsEmpty())
            {
                return;
            }
            const FTraceFrame& Frame = Frames[Frames.Num() - 1];
            double Game = 0.0;
            double Render = 0.0;
            double Tools = 0.0;
            int32 Steps = 0;
            for (const FTraceTimer& Timer : Frame.ComputeTimers())
            {
                if (Timer.Name == "Update" || Timer.Name == "FixedUpdate")
                {
                    Game += Timer.InclusiveMilliseconds;
                }
                Render += Timer.Name == "Render" ? Timer.InclusiveMilliseconds : 0.0;
                Tools += Timer.Name == "UI" ? Timer.InclusiveMilliseconds : 0.0;
                Steps += Timer.Name == "FixedUpdate" ? Timer.Count : 0;
            }
            Lines.Add(FString::Format("Frame  {:6.2f} ms", Frame.GetMilliseconds()));
            Lines.Add(FString::Format("Game   {:6.2f} ms", Game));
            Lines.Add(FString::Format("Render {:6.2f} ms", Render));
            Lines.Add(FString::Format("UI     {:6.2f} ms", Tools));
            Lines.Add(FString::Format("Steps  {} / {}", Steps, MaxSteps));
        });
        if (Lines.Num() <= (bShowFrameRate ? 1 : 0))
        {
            Lines.Add("measuring\xE2\x80\xA6");
        }
        if (!FTrace::IsRecording())
        {
            Lines.Add("Insights paused");
        }
    }

    // Measured each frame, so the corner fits its text
    float Width = 0.0f;
    for (const FString& Line : Lines)
    {
        Width = FMath::Max(Width, SUI::MeasureText(Line, EUIFont::Mono));
    }
    Width += SUI::Scaled(18.0f);
    // The top-right corner of the game, between the docked panels and below the console
    const float Top = FMath::Max(SUI::GetCentralPosition().Y, bOpen ? ConsoleBottom : 0.0f);
    const FVector2 Position{SUI::GetCentralPosition().X + SUI::GetCentralSize().X - Width - SUI::Scaled(10.0f), Top + SUI::Scaled(10.0f)};
    SUI::BeginOverlay("Stats", Position, {Width, 0.0f}, EUIOverlay::Corner, false);
    for (const FString& Line : Lines)
    {
        SUI::TextMono(Line, Line == "Insights paused" ? EUITone::Warning : EUITone::Ok);
    }
    SUI::EndOverlay();
}

void SDeveloperConsole::DrawVariablesPanel()
{
    MSettings& Settings = Application.GetSettings();

    // The filter first, then which kinds of settings show
    static constexpr FStringView Kinds[] = {"All", "Cheat", "Read at start"};
    SUI::SetNextWidth(SUI::GetAvailableSize().X - SUI::GetSegmentedWidth(Kinds) - SUI::GetItemSpacing().X);
    (void)SUI::SearchBox("Filter", VariableFilter, "Filter, e.g. r. or game.");
    SUI::SameLine();
    (void)SUI::Segmented("Kind", Kinds, VariableKindFilter);

    static constexpr FUIColumn Columns[] = {{"Name", 0.0f, 1.3f}, {"Value", 0.0f, 1.0f}, {"Default", 80.0f}, {"Set by", 104.0f}, {"Flags", 90.0f}};
    const float FooterHeight = SUI::GetLineHeight(EUIFont::Text) + SUI::GetItemSpacing().Y * 4.0f + SUI::Scaled(8.0f);
    if (SUI::BeginTable("Variables", Columns, SUI::GetAvailableSize().Y - FooterHeight))
    {
        for (const FSettingInfo& Setting : Settings.GetSettings())
        {
            const bool bKindShown = VariableKindFilter == 0 || (VariableKindFilter == 1 && Setting.bCheat) || (VariableKindFilter == 2 && Setting.bReadOnly);
            if (!bKindShown || (!VariableFilter.IsEmpty() && !Setting.Name.Contains(VariableFilter, ECaseSensitivity::Insensitive)))
            {
                continue;
            }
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
            SUI::TextMono(Setting.DefaultValue, EUITone::Quiet);
            SUI::TableColumn();
            SUI::Tag(MSettings::GetLayerName(Setting.Source), GetLayerTone(Setting.Source));
            if (Setting.Source == ESettingLayer::Console)
            {
                SUI::SameLine();
                if (SUI::IconButton(EUIIcon::Reset, FString::Format("Undo the console's change to {}", Setting.Name)))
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
        SUI::EndTable();
    }
    DrawVariablesFooter();
}

void SDeveloperConsole::DrawVariablesFooter()
{
    MSettings& Settings = Application.GetSettings();
    static constexpr FStringView SaveLabel = "Save Changes to User";
    const bool bHasUserFile = !Settings.GetFile(ESettingLayer::User).IsEmpty();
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
    const bool bCanSave = Settings.HasValues(ESettingLayer::Console) && bHasUserFile;
    {
        const SUIDisabledScope Disabled(!bCanSave);
        if (SUI::Button(SaveLabel, EUIButton::Outline))
        {
            Settings.MoveValues(ESettingLayer::Console, ESettingLayer::User);
            if (const TResult<void> Saved = Settings.SaveFile(ESettingLayer::User); Saved.IsError())
            {
                Application.GetUI().Notify(EUINotify::Error, Saved.GetError().Message);
            }
            else
            {
                Application.GetUI().Notify(EUINotify::Success, "Saved the changes to your user settings.");
            }
        }
    }
    SUI::Tooltip(bHasUserFile ? "Moves the console's changes into your user settings file." : "This run keeps no user settings, so there is nowhere to save.");
}

void SDeveloperConsole::DrawValueEditor(const FSettingInfo& Setting)
{
    MSettings& Settings = Application.GetSettings();
    const SUIDisabledScope Disabled(Setting.bReadOnly);
    const auto Apply = [this, &Settings, &Setting](FStringView Value)
    {
        if (const TResult<void> Set = Settings.SetValue(Setting.Name, Value, ESettingLayer::Console); Set.IsError())
        {
            Application.GetUI().Notify(EUINotify::Error, Set.GetError().Message);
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

    // Numbers and text apply as soon as they are valid; while they are not, the field keeps what is typed.
    // A value that differs from the default has the changed mark on its row
    FString Text = Setting.Value;
    if (SUI::TextField(Setting.Name, Text, "", EUIFont::Mono, EUITone::Normal) && Settings.FindSetting(Setting.Name).IsSet())
    {
        (void)Settings.SetValue(Setting.Name, Text, ESettingLayer::Console);
    }
}

TOptional<FString> SDeveloperConsole::OnFieldKey(EUIFieldKey Key)
{
    if (Key == EUIFieldKey::Tab)
    {
        if (Suggestions.IsEmpty())
        {
            return {};
        }
        const FString Completion = Suggestions[SelectedSuggestion].Completion;
        SelectedSuggestion = 0;
        return Completion;
    }

    // With suggestions, Up and Down choose among them; without, they walk the history
    if (!Suggestions.IsEmpty())
    {
        SelectedSuggestion = FMath::Clamp(SelectedSuggestion + (Key == EUIFieldKey::Up ? -1 : 1), 0, Suggestions.Num() - 1);
        return {};
    }
    const TArray<FString>& History = Application.GetConsole().GetHistory();
    if (Key == EUIFieldKey::Up && HistoryIndex + 1 < History.Num())
    {
        ++HistoryIndex;
        return History[HistoryIndex];
    }
    if (Key == EUIFieldKey::Down && HistoryIndex >= 0)
    {
        --HistoryIndex;
        return HistoryIndex >= 0 ? History[HistoryIndex] : FString();
    }
    return {};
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
    case ESettingLayer::CommandLine: return EUITone::Prefab;
    case ESettingLayer::Console:     return EUITone::Warning;
    }
    return EUITone::Muted;
}

#endif
