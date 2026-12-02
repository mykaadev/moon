#include "MainWindow/UI/SEditorToolbar.h"

#include "Application/MApplication.h"
#include "Application/UI/SViewMenu.h"
#include "Common/UI/SMenuList.h"
#include "MEditor.h"
#include "MainWindow/Library/FMainWindow.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/MUIContext.h"

SEditorToolbar::SEditorToolbar(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SEditorToolbar::Draw()
{
    if (SUI::BeginMainMenuBar())
    {
        // Moon and the project, then the menus
        SUI::Icon(EUIIcon::Moon, EUITone::Accent);
        SUI::SameLine(6.0f);
        SUI::TextInFont("Moon", EUIFont::Strong);
        SUI::SameLine(6.0f);
        SUI::Text(Editor.GetProjectName(), EUITone::Faint);
        SUI::SameLine(10.0f);
        DrawMenus();

        // The play controls sit in the middle of the room that the end of the bar leaves
        const FToolbarView Bar = FMainWindow::GetToolbar(Editor);
        const float PaletteWidth = SUI::Scaled(200.0f);
        const float AgentWidth = SUI::MeasureText(Bar.AgentChip, EUIFont::Small) + SUI::Scaled(36.0f);
        const float EndWidth = PaletteWidth + AgentWidth + SUI::GetButtonWidth("Insights", EUIIcon::History) + SUI::GetButtonWidth(Bar.Configuration) + SUI::GetButtonWidth(Bar.SaveLabel, EUIIcon::Save)
            + SUI::GetButtonWidth(Bar.BuildLabel, EUIIcon::Package) + SUI::GetItemSpacing().X * 6.0f + SUI::GetLayoutStatusWidth();
        DrawPlayControls(EndWidth);

        // At the end: the command palette, the agent, the profiler, the build configuration, Save, Build & Run, the layout
        SUI::SameLine();
        SUI::AlignRight(EndWidth);
        SUI::AlignMiddle(SUI::GetFieldHeight() - SUI::Scaled(2.0f));
        DrawPaletteButton(PaletteWidth);
        SUI::SameLine();
        SUI::AlignMiddle(SUI::GetFieldHeight() - SUI::Scaled(4.0f));
        DrawAgentChip(Bar, AgentWidth);
        SUI::SameLine();
        SUI::AlignMiddle(SUI::GetFieldHeight());
        if (SUI::Button("Insights", EUIButton::Outline, EUIIcon::History))
        {
            FMainWindow::ShowInsights(Editor);
        }
        SUI::Tooltip("Open the profiler");
        SUI::SameLine();
        SUI::AlignMiddle(SUI::GetFieldHeight());
        if (SUI::Button(Bar.Configuration, EUIButton::Outline))
        {
            SUI::OpenPopupMenu("Toolbar.Configuration");
        }
        SUI::Tooltip("The configuration that Build and Build & Run use");
        if (SUI::BeginPopupMenu("Toolbar.Configuration"))
        {
            DrawMenu(FMainWindow::BuildConfigurationItems(Editor));
            SUI::EndPopupMenu();
        }
        SUI::SameLine();
        SUI::AlignMiddle(SUI::GetFieldHeight());
        {
            const SUIDisabledScope Disabled(!Bar.bCanSave);
            if (SUI::Button(Bar.SaveLabel, EUIButton::Outline, EUIIcon::Save))
            {
                FMainWindow::PressSave(Editor);
            }
        }
        SUI::Tooltip(Bar.SaveTooltip);
        SUI::SameLine();
        SUI::AlignMiddle(SUI::GetFieldHeight());
        if (SUI::Button(Bar.BuildLabel, Bar.bBuilding ? EUIButton::Danger : EUIButton::Primary, EUIIcon::Package))
        {
            FMainWindow::PressBuild(Editor);
        }
        SUI::Tooltip(Bar.BuildTooltip);
        SUI::SameLine();
        SUI::LayoutStatus();
        SUI::EndMainMenuBar();
    }
    DrawDialogs();
}

void SEditorToolbar::DrawMenus()
{
    static constexpr struct
    {
        FStringView Label;
        EMainMenu Menu;
    } Before[] = {{"File", EMainMenu::File}, {"Edit", EMainMenu::Edit}}, After[] = {{"Entity", EMainMenu::Entity}, {"Build", EMainMenu::Build}, {"Tools", EMainMenu::Tools}, {"Help", EMainMenu::Help}};
    for (const auto& Entry : Before)
    {
        if (SUI::BeginMenu(Entry.Label))
        {
            DrawMenu(FMainWindow::BuildMenu(Editor, Entry.Menu));
            SUI::EndMenu();
        }
    }

    // The panels and layouts, and the view's density and scale, are the UI's own items
    if (SUI::BeginMenu("Window"))
    {
        SUI::PanelMenuItems();
        SUI::LayoutMenuItems();
        SUI::EndMenu();
    }
    if (SUI::BeginMenu("View"))
    {
        SViewMenu::DrawItems(Editor.GetApplication());
        SUI::Separator();
        DrawMenu(FMainWindow::BuildViewItems(Editor));
        SUI::EndMenu();
    }
    for (const auto& Entry : After)
    {
        if (SUI::BeginMenu(Entry.Label))
        {
            DrawMenu(FMainWindow::BuildMenu(Editor, Entry.Menu));
            SUI::EndMenu();
        }
    }
}

void SEditorToolbar::DrawMenu(const TArray<FMenuItem>& Items)
{
    const FMenuChoice Choice = SMenuList::Draw(Items);
    if (!Choice.IsSet())
    {
        return;
    }
    const FMenus::FRunResult Result = FMainWindow::RunMenuItem(Editor, Items[Choice.Index]);
    if (!Result.Message.IsEmpty())
    {
        SUI::Notify(Result.Kind, Result.Message);
    }
}

void SEditorToolbar::DrawPlayControls(float EndWidth)
{
    // The group sits in the middle of the bar
    const FPlayControlsView Play = FMainWindow::GetPlayControls(Editor);
    const float PlayWidth = FMath::Max(SUI::GetButtonWidth(Play.PlayLabel, Play.PlayIcon), SUI::Scaled(66.0f));
    const float IconWidth = SUI::GetFieldHeight();
    const float GroupWidth = PlayWidth + IconWidth * 3.0f + SUI::GetItemSpacing().X * 3.0f + SUI::Scaled(8.0f);
    SUI::SameLine();
    SUI::AlignCenter(GroupWidth + EndWidth);

    const FUIColors& Colors = SUI::GetStyle().Colors;
    SUI::AlignMiddle(SUI::GetFieldHeight(EUIFont::Strong));
    SUI::BeginFramedGroup();
    if (SUI::ToolButton(Play.PlayLabel, Play.PlayIcon, Play.PlayTone, PlayWidth))
    {
        FMainWindow::PressPlay(Editor);
    }
    SUI::Tooltip(Play.PlayTooltip);
    SUI::SameLine(2.0f);
    SUI::AlignMiddle(SUI::GetFieldHeight());
    if (SUI::ToolButton("", EUIIcon::ChevronDown, EUITone::Muted))
    {
        SUI::OpenPopupMenu("Toolbar.PlayOptions");
    }
    SUI::Tooltip("Play options: simulate, play from here, eject, time scale");
    if (SUI::BeginPopupMenu("Toolbar.PlayOptions"))
    {
        DrawMenu(FMainWindow::BuildPlayOptions(Editor));
        SUI::EndPopupMenu();
    }
    SUI::SameLine(2.0f);
    {
        const SUIDisabledScope Disabled(!Play.bCanStep);
        SUI::AlignMiddle(SUI::GetFieldHeight());
        if (SUI::ToolButton("", EUIIcon::Step, EUITone::Normal))
        {
            FMainWindow::PressStep(Editor);
        }
    }
    SUI::Tooltip("Step one frame");
    SUI::SameLine(2.0f);
    {
        const SUIDisabledScope Disabled(!Play.bCanStop);
        SUI::AlignMiddle(SUI::GetFieldHeight());
        if (SUI::ToolButton("", EUIIcon::Stop, EUITone::Error))
        {
            FMainWindow::PressStop(Editor);
        }
    }
    SUI::Tooltip("Stop and discard the play world (Esc)");
    SUI::EndFramedGroup(Colors.Field, Play.bPlaying ? FColor::FromHex(0x6B5326) : Colors.LineSoft);
}

void SEditorToolbar::DrawAgentChip(const FToolbarView& Bar, float Width)
{
    // A chip in the agent's colors; it opens the Agent Session panel
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Chip("Toolbar.Agent", {Width, SUI::GetFieldHeight() - SUI::Scaled(4.0f)});
    const FVector2 Size = Chip.GetSize();
    Chip.FillRect({0.0f, 0.0f}, Size, Chip.IsHovered() ? Colors.ChipAgent.WithAlpha(255) : Colors.ChipAgent, Size.Y * 0.5f);
    const SUIFontScope Font(EUIFont::Small);
    const float TextTop = (Size.Y - SUI::GetLineHeight(EUIFont::Small)) * 0.5f;
    Chip.Text({SUI::Scaled(9.0f), TextTop}, SUI::IconText(EUIIcon::Agent), Colors.ChipAgentText);
    Chip.Text({SUI::Scaled(27.0f), TextTop}, Bar.AgentChip, Colors.ChipAgentText.WithAlpha(Bar.bAgentConnected ? 255 : 170));
    if (Chip.WasClicked())
    {
        FMainWindow::ShowAgent(Editor);
    }
    SUI::Tooltip(Bar.AgentTooltip);
}

void SEditorToolbar::DrawPaletteButton(float Width)
{
    // A field-like button that opens the command palette, with its shortcut at the end
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Canvas("Toolbar.Palette", {Width, SUI::GetFieldHeight() - SUI::Scaled(2.0f)});
    const FVector2 Size = Canvas.GetSize();
    Canvas.FillRect({0.0f, 0.0f}, Size, Canvas.IsHovered() ? Colors.Hover : Colors.Field, SUI::Scaled(3.0f));
    Canvas.StrokeRect({0.0f, 0.0f}, Size, Colors.ControlLine, 1.0f, SUI::Scaled(3.0f));
    const float TextTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f;
    Canvas.Text({SUI::Scaled(7.0f), TextTop}, FString::Format("{}  Run a command\xE2\x80\xA6", SUI::IconText(EUIIcon::Search)), Colors.TextFaint);
    {
        const SUIFontScope Font(EUIFont::MonoSmall);
        const float KeysWidth = SUI::MeasureText("Ctrl K", EUIFont::MonoSmall);
        Canvas.Text({Size.X - KeysWidth - SUI::Scaled(7.0f), (Size.Y - SUI::GetLineHeight(EUIFont::MonoSmall)) * 0.5f}, "Ctrl K", Colors.TextFaint);
    }
    if (Canvas.WasClicked())
    {
        FMainWindow::OpenPalette(Editor);
    }
    SUI::Tooltip("Find any command by name and run it (Ctrl K)");
}

void SEditorToolbar::DrawDialogs()
{
    if (const FStringView Dialog = FMainWindow::TakeDialogToOpen(Editor); !Dialog.IsEmpty())
    {
        SUI::OpenConfirm(Dialog);
    }

    // The failed build: its first errors, and the way to the whole output
    if (SUI::BeginDialog(FMainWindow::BuildFailedId))
    {
        {
            const SUICanvas Width("Toolbar.BuildFailed.Width", {SUI::Scaled(SUI::DialogWidth * 1.4f), 1.0f});
        }
        const FBuildFailedView Failed = FMainWindow::GetBuildFailed(Editor);
        SUI::Message(EUITone::Error, "The game does not compile");
        SUI::Space(4.0f);
        SUI::TextWrapped(Failed.Summary, EUITone::Muted);
        SUI::Space(4.0f);
        for (const FString& Error : Failed.Errors)
        {
            SUI::TextInFont(Error, EUIFont::MonoSmall, EUITone::Muted);
        }
        SUI::Space(12.0f);
        SUI::AlignRight(SUI::GetButtonWidth("Show Output") + SUI::GetButtonWidth("Close") + SUI::GetItemSpacing().X);
        if (SUI::Button("Show Output", EUIButton::Primary))
        {
            FMainWindow::ShowOutput(Editor);
            SUI::CloseDialog();
        }
        SUI::SameLine();
        if (SUI::Button("Close", EUIButton::Ghost) || SUI::IsShortcutPressed("Esc", true))
        {
            SUI::CloseDialog();
        }
        SUI::EndDialog();
    }

    // About: the program, its build and its folders
    if (SUI::BeginDialog(FMainWindow::AboutId))
    {
        const FAboutView About = FMainWindow::GetAbout(Editor);
        SUI::Icon(EUIIcon::Moon, EUITone::Accent);
        SUI::SameLine(6.0f);
        SUI::Title("Moon Editor");
        SUI::Text(About.Version, EUITone::Muted);
        SUI::Space(6.0f);
        if (SUI::BeginProperties("Toolbar.About.Properties"))
        {
            SUI::Property("Project");
            SUI::Text(About.Project);
            SUI::Property("Engine folder");
            SUI::TextMono(About.EngineFolder, EUITone::Muted);
            SUI::EndProperties();
        }
        (void)SUI::DialogButtons("Close", EUIButton::Primary);
        SUI::EndDialog();
    }
}
