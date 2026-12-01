#include "Application/DeveloperConsole.h"

#if !ENGINE_BUILD_SHIPPING

    #include "Application/Application.h"
    #include "UI/UI.h"
    #include "UI/UIContext.h"

// The id of the Console Variables panel
static constexpr FStringView VariablesPanelId = "Debug.ConsoleVariables";

MDeveloperConsole::MDeveloperConsole(MApplication& InApplication, TOptional<EKey> InToggleKey)
    : Application(InApplication)
    , ToggleKey(InToggleKey)
{
}

MDeveloperConsole::~MDeveloperConsole()
{
    ENGINE_CHECKF(!bStarted, "MDeveloperConsole::Stop was not called before it was destroyed.");
}

void MDeveloperConsole::Start()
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

void MDeveloperConsole::Stop()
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

void MDeveloperConsole::Update()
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

void MDeveloperConsole::DrawConsole()
{
    // A see-through strip over the top half of the game, with an accent edge below
    const FVector2 WorkPosition = FUI::GetWorkPosition();
    const FVector2 WorkSize = FUI::GetWorkSize();
    const float Height = FMath::Max(WorkSize.Y * 0.52f, FUI::Scaled(220.0f));
    MConsole& Console = Application.GetConsole();

    ConsoleBottom = WorkPosition.Y + Height;
    FUI::BeginOverlay("Console", WorkPosition, {WorkSize.X, Height}, EUIOverlay::Strip, true);
    // The input line: a rule, a little space, the field, and the accent edge under it
    const float InputHeight = FUI::GetItemSpacing().Y * 3.0f + FUI::Scaled(2.0f) + FUI::GetFieldHeight(EUIFont::Mono) + FUI::Scaled(2.0f);
    FUI::BeginLog("Output", {0.0f, FUI::GetAvailableSize().Y - InputHeight}, EUILog::Plain);
    for (const FConsoleLine& Line : Console.GetLines())
    {
        FUI::LogLine(Line.Text, GetLineTone(Line.Tone));
    }
    FUI::EndLog(true);

    // The suggestions follow what was typed by the last frame, so Tab completes what the user sees
    Suggestions = Console.GetSuggestions(Input, MaxSuggestions);
    SelectedSuggestion = FMath::Clamp(SelectedSuggestion, 0, FMath::Max(Suggestions.Num() - 1, 0));

    // The input line: a rule above it, the prompt and the field
    FUI::Separator();
    FUI::Space(2.0f);
    FUI::Indent(10.0f);
    {
        const FUIFontScope Mono(EUIFont::Mono);
        FUI::AlignToFields();
        FUI::Text("\xE2\x80\xBA", EUITone::Accent);
    }
    FUI::SameLine(8.0f);
    const FString Before = Input;
    const EUIFieldEvent Event = FUI::CommandField("Input", Input, "Type a command or variable. Tab completes, \xE2\x86\x91 \xE2\x86\x93 history", bFocusInput,
        [this](EUIFieldKey Key)
        {
            return OnFieldKey(Key);
        });
    FUI::Unindent(10.0f);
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
    FUI::EndOverlay();

    if (bOpen && !Suggestions.IsEmpty())
    {
        DrawSuggestions(WorkPosition.Y + Height);
    }
}

void MDeveloperConsole::DrawSuggestions(float Top)
{
    // Under the typed text, in the columns name, type, value and description
    static constexpr FUIColumn Columns[] = {{"Name", 170.0f}, {"Type", 70.0f}, {"Value", 70.0f}, {"Description", 0.0f, 1.0f}};
    const float Width = FMath::Min(FUI::Scaled(520.0f), FUI::GetWorkSize().X - FUI::Scaled(34.0f));
    FUI::BeginOverlay("ConsoleSuggestions", {FUI::GetWorkPosition().X + FUI::Scaled(24.0f), Top - FUI::Scaled(2.0f)}, {Width, 0.0f}, EUIOverlay::Popup, true);
    if (FUI::BeginTable("Suggestions", Columns, FUI::GetTableHeight(Suggestions.Num(), false), false))
    {
        for (int32 Index = 0; Index < Suggestions.Num(); ++Index)
        {
            const FConsoleSuggestion& Suggestion = Suggestions[Index];
            FUI::TableRow();
            FUI::TableColumn();
            if (FUI::SelectableRow(Suggestion.Label, Index == SelectedSuggestion))
            {
                Input = Suggestion.Completion;
                SelectedSuggestion = 0;
                bFocusInput = true;
            }
            FUI::TextMono(Suggestion.Label);
            FUI::TableColumn();
            FUI::TextInFont(Suggestion.Type, EUIFont::MonoSmall, EUITone::Prefab);
            FUI::TableColumn();
            FUI::TextMono(Suggestion.Value, EUITone::Warning);
            FUI::TableColumn();
            FUI::TextInFont(Suggestion.Description, EUIFont::Small, EUITone::Faint);
        }
        FUI::EndTable();
    }
    FUI::EndOverlay();
}

void MDeveloperConsole::DrawStats()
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
        Width = FMath::Max(Width, FUI::MeasureText(Line, EUIFont::Mono));
    }
    Width += FUI::Scaled(18.0f);
    // The top-right corner of the game, between the docked panels and below the console
    const float Top = FMath::Max(FUI::GetCentralPosition().Y, bOpen ? ConsoleBottom : 0.0f);
    const FVector2 Position{FUI::GetCentralPosition().X + FUI::GetCentralSize().X - Width - FUI::Scaled(10.0f), Top + FUI::Scaled(10.0f)};
    FUI::BeginOverlay("Stats", Position, {Width, 0.0f}, EUIOverlay::Corner, false);
    for (const FString& Line : Lines)
    {
        FUI::TextMono(Line, Line == "Insights paused" ? EUITone::Warning : EUITone::Ok);
    }
    FUI::EndOverlay();
}

void MDeveloperConsole::DrawVariablesPanel()
{
    MSettings& Settings = Application.GetSettings();

    // The filter first, then which kinds of settings show
    static constexpr FStringView Kinds[] = {"All", "Cheat", "Read at start"};
    FUI::SetNextWidth(FUI::GetAvailableSize().X - FUI::GetSegmentedWidth(Kinds) - FUI::GetItemSpacing().X);
    (void)FUI::SearchBox("Filter", VariableFilter, "Filter, e.g. r. or game.");
    FUI::SameLine();
    (void)FUI::Segmented("Kind", Kinds, VariableKindFilter);

    static constexpr FUIColumn Columns[] = {{"Name", 0.0f, 1.3f}, {"Value", 0.0f, 1.0f}, {"Default", 80.0f}, {"Set by", 104.0f}, {"Flags", 90.0f}};
    const float FooterHeight = FUI::GetLineHeight(EUIFont::Text) + FUI::GetItemSpacing().Y * 4.0f + FUI::Scaled(8.0f);
    if (FUI::BeginTable("Variables", Columns, FUI::GetAvailableSize().Y - FooterHeight))
    {
        for (const FSettingInfo& Setting : Settings.GetSettings())
        {
            const bool bKindShown = VariableKindFilter == 0 || (VariableKindFilter == 1 && Setting.bCheat) || (VariableKindFilter == 2 && Setting.bReadOnly);
            if (!bKindShown || (!VariableFilter.IsEmpty() && !Setting.Name.Contains(VariableFilter, ECaseSensitivity::Insensitive)))
            {
                continue;
            }
            FUI::TableRow();
            FUI::TableColumn();
            FUI::TextMono(Setting.Name);
            FUI::Tooltip(Setting.Description);
            FUI::TableColumn();
            DrawValueEditor(Setting);
            FUI::TableColumn();
            FUI::TextMono(Setting.DefaultValue, EUITone::Quiet);
            FUI::TableColumn();
            FUI::Tag(MSettings::GetLayerName(Setting.Source), GetLayerTone(Setting.Source));
            if (Setting.Source == ESettingLayer::Console)
            {
                FUI::SameLine();
                if (FUI::IconButton(EUIIcon::Reset, FString::Format("Undo the console's change to {}", Setting.Name)))
                {
                    Settings.ResetValue(Setting.Name, ESettingLayer::Console);
                }
            }
            FUI::TableColumn();
            if (Setting.bCheat)
            {
                FUI::TextInFont("Cheat", EUIFont::Small, EUITone::Error);
            }
            else if (Setting.bReadOnly)
            {
                FUI::TextInFont("Read at start", EUIFont::Small, EUITone::Warning);
            }
            else
            {
                FUI::TextInFont("\xE2\x80\x94", EUIFont::Small, EUITone::Dim);
            }
        }
        FUI::EndTable();
    }
    DrawVariablesFooter();
}

void MDeveloperConsole::DrawVariablesFooter()
{
    MSettings& Settings = Application.GetSettings();
    static constexpr FStringView SaveLabel = "Save changes to User";
    const bool bHasUserFile = !Settings.GetFile(ESettingLayer::User).IsEmpty();
    const float ButtonWidth = FUI::GetButtonWidth(SaveLabel);

    FUI::Separator();
    FUI::Space(2.0f);
    {
        const FUIFontScope Small(EUIFont::Small);
        FUI::AlignToFields();
        FUI::TextClipped("Console changes last until the game quits. Keep one by saving it to your User settings layer.", FUI::GetAvailableSize().X - ButtonWidth - FUI::GetItemSpacing().X, EUITone::Faint);
    }
    FUI::SameLine();
    FUI::AlignRight(ButtonWidth);
    const bool bCanSave = Settings.HasValues(ESettingLayer::Console) && bHasUserFile;
    {
        const FUIDisabledScope Disabled(!bCanSave);
        if (FUI::Button(SaveLabel, EUIButton::Outline))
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
    FUI::Tooltip(bHasUserFile ? "Moves the console's changes into your user settings file." : "This run keeps no user settings, so there is nowhere to save.");
}

void MDeveloperConsole::DrawValueEditor(const FSettingInfo& Setting)
{
    MSettings& Settings = Application.GetSettings();
    const FUIDisabledScope Disabled(Setting.bReadOnly);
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
        if (FUI::Checkbox(FString::Format("##{}", Setting.Name), bValue))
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
        if (FUI::Segmented(Setting.Name, Options, Selected))
        {
            Apply(Setting.Options[Selected]);
        }
        return;
    }

    // Numbers and text apply as soon as they are valid; while they are not, the field keeps what is typed.
    // A value that differs from the default shows in amber
    FString Text = Setting.Value;
    const EUITone Tone = Setting.Value != Setting.DefaultValue ? EUITone::Warning : EUITone::Normal;
    if (FUI::TextField(Setting.Name, Text, "", EUIFont::Mono, Tone) && Settings.FindSetting(Setting.Name).IsSet())
    {
        (void)Settings.SetValue(Setting.Name, Text, ESettingLayer::Console);
    }
}

TOptional<FString> MDeveloperConsole::OnFieldKey(EUIFieldKey Key)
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

EUITone MDeveloperConsole::GetLineTone(EConsoleTone Tone)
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

EUITone MDeveloperConsole::GetLayerTone(ESettingLayer Layer)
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
