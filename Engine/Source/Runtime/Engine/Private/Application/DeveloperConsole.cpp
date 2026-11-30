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
    Application.GetConsole().Print("Console ready. Type help.", EConsoleTone::Muted);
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
    const FVector2 WorkPosition = FUI::GetWorkPosition();
    const FVector2 WorkSize = FUI::GetWorkSize();
    const float Height = FMath::Min(FMath::Max(WorkSize.Y * 0.4f, FUI::Scaled(220.0f)), WorkSize.Y * 0.8f);
    MConsole& Console = Application.GetConsole();

    ConsoleBottom = WorkPosition.Y + Height;
    FUI::BeginOverlay("Console", WorkPosition, {WorkSize.X, Height}, EUISurface::Chrome, true);
    const float InputHeight = FUI::GetLineHeight(EUIFont::Mono) + FUI::GetItemSpacing().Y * 3.0f;
    FUI::BeginLog("Output", {0.0f, FUI::GetAvailableSize().Y - InputHeight});
    for (const FConsoleLine& Line : Console.GetLines())
    {
        FUI::LogLine(Line.Text, GetLineTone(Line.Tone));
    }
    FUI::EndLog(true);

    // The suggestions follow what was typed by the last frame, so Tab completes what the user sees
    Suggestions = Console.GetSuggestions(Input, MaxSuggestions);
    SelectedSuggestion = FMath::Clamp(SelectedSuggestion, 0, FMath::Max(Suggestions.Num() - 1, 0));

    FUI::Text("\xE2\x80\xBA", EUITone::Accent);
    FUI::SameLine();
    const FString Before = Input;
    const EUIFieldEvent Event = FUI::CommandField("Input", Input, "Type a command or a setting. Tab completes, Up and Down walk the history.", bFocusInput,
        [this](EUIFieldKey Key)
        {
            return OnFieldKey(Key);
        });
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
    static constexpr FUIColumn Columns[] = {{"Name", 220.0f}, {"Type", 64.0f}, {"Value", 96.0f}, {"Description", 360.0f}};
    FUI::BeginOverlay("ConsoleSuggestions", {FUI::GetWorkPosition().X + FUI::Scaled(8.0f), Top}, {0.0f, 0.0f}, EUISurface::Raised, true);
    if (FUI::BeginTable("Suggestions", Columns, 0.0f, false))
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
            FUI::Text(Suggestion.Type, EUITone::Faint);
            FUI::TableColumn();
            FUI::TextMono(Suggestion.Value, EUITone::Accent);
            FUI::TableColumn();
            FUI::Text(Suggestion.Description, EUITone::Muted);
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
        Lines.Add(FString::Format("{:.0f} fps  {:.2f} ms", FrameRate, FrameRate > 0.0f ? 1000.0f / FrameRate : 0.0f));
    }
    if (bShowFrameTimes)
    {
        // The newest complete frame of the trace: the loop records its own zones
        FTrace::ReadFrames([&Lines](TArrayView<const FTraceFrame> Frames)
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
            Lines.Add(FString::Format("Steps  {}", Steps));
        });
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
    Width += FUI::Scaled(24.0f);
    // The top-right corner of the game, between the docked panels and below the console
    const float Top = FMath::Max(FUI::GetCentralPosition().Y, bOpen ? ConsoleBottom : 0.0f);
    const FVector2 Position{FUI::GetCentralPosition().X + FUI::GetCentralSize().X - Width - FUI::Scaled(8.0f), Top + FUI::Scaled(8.0f)};
    FUI::BeginOverlay("Stats", Position, {Width, 0.0f}, EUISurface::Raised, false);
    for (const FString& Line : Lines)
    {
        FUI::TextMono(Line, Line == "Insights paused" ? EUITone::Warning : EUITone::Normal);
    }
    FUI::EndOverlay();
}

void MDeveloperConsole::DrawVariablesPanel()
{
    MSettings& Settings = Application.GetSettings();
    static constexpr FStringView Kinds[] = {"All", "Cheats", "Read at start"};
    (void)FUI::Segmented("Kind", Kinds, VariableKindFilter);
    FUI::SameLine();
    (void)FUI::SearchBox("Filter", VariableFilter, "Filter");

    static constexpr FUIColumn Columns[] = {{"Name", 0.0f, 1.2f}, {"Value", 0.0f, 1.0f}, {"Default", 90.0f}, {"Set by", 104.0f}, {"Flags", 104.0f}};
    const float FooterHeight = FUI::GetLineHeight(EUIFont::Text) * 2.0f + FUI::GetItemSpacing().Y * 4.0f;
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
            FUI::TextMono(Setting.DefaultValue, EUITone::Muted);
            FUI::TableColumn();
            FUI::Badge(MSettings::GetLayerName(Setting.Source), GetLayerTone(Setting.Source));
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
                FUI::Badge("Cheat", EUITone::Error);
            }
            else if (Setting.bReadOnly)
            {
                FUI::Badge("Read at start", EUITone::Warning);
            }
            else
            {
                FUI::Text("\xE2\x80\x94", EUITone::Faint);
            }
        }
        FUI::EndTable();
    }

    FUI::Text("Changes made here and in the console last until the program quits. Save them to keep them in your user settings.", EUITone::Muted);
    const bool bCanSave = Settings.HasValues(ESettingLayer::Console) && !Settings.GetFile(ESettingLayer::User).IsEmpty();
    {
        const FUIDisabledScope Disabled(!bCanSave);
        if (FUI::Button("Save changes to User", EUIButton::Primary, EUIIcon::Save))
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
    if (Settings.GetFile(ESettingLayer::User).IsEmpty())
    {
        FUI::SameLine();
        FUI::Text("This run keeps no user settings.", EUITone::Faint);
    }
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

    // Numbers and text apply as soon as they are valid; while they are not, the field keeps what is typed
    FString Text = Setting.Value;
    if (FUI::TextField(Setting.Name, Text, "", EUIFont::Mono) && Settings.FindSetting(Setting.Name).IsSet())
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
    case EConsoleTone::Normal:  return EUITone::Normal;
    case EConsoleTone::Input:   return EUITone::Accent;
    case EConsoleTone::Muted:   return EUITone::Muted;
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
