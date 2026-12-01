#include "EditorDrawer.h"

#include "Application/Application.h"
#include "Assets/AssetManager.h"
#include "Commands.h"
#include "ContentBrowserPanel.h"
#include "Editor.h"
#include "Profiling/Trace.h"
#include "UI/UI.h"
#include "UI/UICanvas.h"
#include "UI/UIContext.h"

// The drawer's height while open, and while only its tabs show, in pixels before scaling
static constexpr float OpenHeight = 230.0f;
static constexpr float ClosedHeight = 28.0f;

SEditorDrawer::SEditorDrawer(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SEditorDrawer::ShowTab(ETab InTab)
{
    Tab = InTab;
    bOpen = true;
}

const TArray<FSceneProblem>& SEditorDrawer::GetProblems()
{
    // Found again after each change, and once a second for changes made outside commands
    MApplication& Application = Editor.GetApplication();
    const uint64 Frame = Application.GetFrameCount();
    if (ProblemsAt != Editor.GetTransactions().GetChangeCount() || Frame >= ProblemsFrame + 60)
    {
        Problems = FSceneProblems::Find(Editor.GetTransactions().GetWorld(), Application.GetComponentTypes(), Application.GetAssets().GetRegistry());
        ProblemsAt = Editor.GetTransactions().GetChangeCount();
        ProblemsFrame = Frame;
    }
    return Problems;
}

void SEditorDrawer::Draw()
{
    const bool bShown = SUI::BeginBottomBar("Drawer", bOpen ? OpenHeight : ClosedHeight, EUISurface::Panel);
    if (bShown)
    {
        DrawTabs();
        if (bOpen)
        {
            SUI::Space(2.0f);
            switch (Tab)
            {
            case ETab::Content:
                Editor.GetContentBrowser().Draw();
                break;
            case ETab::Output:
                if (!Editor.GetApplication().GetUI().DrawPanelContent("Debug.Output"))
                {
                    SUI::TextInFont("The log is in Debug and Development builds.", EUIFont::Small, EUITone::Faint);
                }
                break;
            case ETab::Commands:
                DrawCommands();
                break;
            case ETab::Problems:
                DrawProblems();
                break;
            }
        }
    }
    SUI::EndBottomBar();
}

void SEditorDrawer::DrawTabs()
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const int32 NewRuns = Editor.GetCommands().GetRecentRuns().Num() - SeenRuns;
    const int32 ProblemCount = GetProblems().Num();
    struct FTabInfo
    {
        ETab Tab;
        FStringView Label;
        int32 Count;
    };
    const FTabInfo Tabs[] = {
        {ETab::Content, "Content", 0},
        {ETab::Output, "Output", 0},
        {ETab::Commands, "Commands", FMath::Max(NewRuns, 0)},
        {ETab::Problems, "Problems", ProblemCount},
    };

    // Each tab: its label, a count in a chip, and a line under the chosen one
    const float Height = SUI::Scaled(ClosedHeight - 6.0f);
    for (const FTabInfo& Info : Tabs)
    {
        const SUIFontScope Font(EUIFont::Text);
        const FString Count = Info.Count > 0 ? FString::Format("{}", Info.Count) : FString();
        const float CountWidth = Count.IsEmpty() ? 0.0f : SUI::MeasureText(Count, EUIFont::Small) + SUI::Scaled(10.0f);
        const float Width = SUI::MeasureText(Info.Label) + SUI::Scaled(20.0f) + (CountWidth > 0.0f ? CountWidth + SUI::Scaled(6.0f) : 0.0f);
        const bool bChosen = bOpen && Tab == Info.Tab;
        const SUICanvas Canvas(FString::Format("Drawer.Tab.{}", Info.Label), {Width, Height});
        const FVector2 Size = Canvas.GetSize();
        if (bChosen || Canvas.IsHovered())
        {
            Canvas.FillRect({0.0f, 0.0f}, Size, bChosen ? Colors.Panel : Colors.Hover, SUI::Scaled(3.0f));
        }
        if (bChosen)
        {
            Canvas.FillRect({0.0f, Size.Y - SUI::Scaled(2.0f)}, Size, Colors.Accent);
        }
        const float TextTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f;
        Canvas.Text({SUI::Scaled(10.0f), TextTop}, Info.Label, bChosen ? Colors.Text : Colors.TextMuted);
        if (!Count.IsEmpty())
        {
            const SUIFontScope Small(EUIFont::Small);
            const float ChipLeft = SUI::Scaled(10.0f) + SUI::MeasureText(Info.Label, EUIFont::Text) + SUI::Scaled(6.0f);
            const float ChipHeight = SUI::GetLineHeight(EUIFont::Small) + SUI::Scaled(2.0f);
            const float ChipTop = (Size.Y - ChipHeight) * 0.5f;
            Canvas.FillRect({ChipLeft, ChipTop}, {ChipLeft + CountWidth, ChipTop + ChipHeight}, Info.Tab == ETab::Problems ? Colors.Warning : Colors.Accent, SUI::Scaled(8.0f));
            Canvas.Text({ChipLeft + SUI::Scaled(5.0f), ChipTop + SUI::Scaled(1.0f)}, Count, Colors.OnAccent);
        }
        if (Canvas.WasClicked())
        {
            ShowTab(Info.Tab);
        }
        SUI::SameLine(2.0f);
    }

    // At the end: hide or show
    const FString ToggleLabel = FString::Format("{}  {}", bOpen ? "Hide Drawer" : "Show Drawer", SUI::IconText(bOpen ? EUIIcon::ChevronDown : EUIIcon::ChevronRight));
    SUI::AlignRight(SUI::GetButtonWidth(ToggleLabel));
    if (SUI::Button(ToggleLabel, EUIButton::Ghost))
    {
        Toggle();
    }
    SUI::Tooltip("Ctrl Space");
    if (Tab == ETab::Commands && bOpen)
    {
        SeenRuns = Editor.GetCommands().GetRecentRuns().Num();
    }
}

void SEditorDrawer::DrawCommands()
{
    // The newest first: when, who, the command, what it did
    const TArray<FCommandRecord>& Runs = Editor.GetCommands().GetRecentRuns();
    const FUIColumn Columns[] = {
        {.Label = "When", .Width = 56.0f},
        {.Label = "Who", .Width = 70.0f},
        {.Label = "Command", .Width = 0.0f},
        {.Label = "Result", .Width = 0.0f},
    };
    if (SUI::BeginTable("Drawer.Commands", Columns, SUI::GetAvailableSize().Y - SUI::GetLineHeight(EUIFont::Small) - SUI::Scaled(8.0f), false))
    {
        for (int32 Index = Runs.Num() - 1; Index >= 0; --Index)
        {
            const FCommandRecord& Run = Runs[Index];
            SUI::TableRow();
            SUI::TableColumn();
            SUI::TextInFont(FormatAge(Run.Time), EUIFont::MonoSmall, EUITone::Faint);
            SUI::TableColumn();
            SUI::Tag(Run.Source == EChangeSource::Console ? FStringView("Console") : FStringView("You"), Run.Source == EChangeSource::Console ? EUITone::Prefab : EUITone::Accent);
            SUI::TableColumn();
            SUI::TextInFont(Run.Line, EUIFont::MonoSmall, EUITone::Normal);
            SUI::TableColumn();
            SUI::TextInFont(Run.Result, EUIFont::Small, Run.bSucceeded ? EUITone::Muted : EUITone::Error);
        }
        SUI::EndTable();
    }
    if (Runs.IsEmpty())
    {
        SUI::TextInFont("No command ran yet.", EUIFont::Small, EUITone::Faint);
    }
    SUI::TextInFont("Every change is a command, whoever made it.", EUIFont::Small, EUITone::Faint);
    SUI::SameLine();
    if (SUI::Button("Full History \xE2\x80\xBA", EUIButton::Ghost))
    {
        Editor.GetApplication().GetUI().FocusPanel("Scene.History");
    }
}

void SEditorDrawer::DrawProblems()
{
    const TArray<FSceneProblem> Found = GetProblems();
    if (Found.IsEmpty())
    {
        SUI::Message(EUITone::Ok, "No problems: every reference points at something that exists.");
        return;
    }
    for (int32 Index = 0; Index < Found.Num(); ++Index)
    {
        const FSceneProblem& Problem = Found[Index];
        if (!Problem.Entity.IsValid())
        {
            continue;
        }
        SUI::Icon(EUIIcon::Warning, EUITone::Warning);
        SUI::SameLine();
        SUI::TextInFont(Problem.Entity.GetName(), EUIFont::Strong);
        SUI::SameLine(4.0f);
        SUI::Text(FString::Format("\xC2\xB7 {} {}", Problem.Path, Problem.Message), EUITone::Muted);
        SUI::SameLine();
        if (SUI::Button(FString::Format("Select##Problem{}", Index), EUIButton::Ghost))
        {
            Editor.Select(Problem.Entity);
        }
        if (!Problem.FixLine.IsEmpty())
        {
            SUI::SameLine();
            if (SUI::Button(FString::Format("{}##Problem{}", Problem.FixLabel, Index), EUIButton::Outline))
            {
                if (const TResult<FCommandResult> Fixed = Editor.GetCommands().RunLine(Problem.FixLine, EChangeSource::Editor); Fixed.IsError())
                {
                    SUI::Notify(EUINotify::Warning, Fixed.GetError().Message);
                }
            }
            SUI::Tooltip(Problem.FixLine);
        }
    }
}

FString SEditorDrawer::FormatAge(double Time)
{
    const double Seconds = static_cast<double>(FTrace::Now()) * 1.0e-9 - Time;
    if (Seconds < 60.0)
    {
        return FString("now");
    }
    if (Seconds < 3600.0)
    {
        return FString::Format("{} min", static_cast<int32>(Seconds / 60.0));
    }
    return FString::Format("{} h", static_cast<int32>(Seconds / 3600.0));
}
