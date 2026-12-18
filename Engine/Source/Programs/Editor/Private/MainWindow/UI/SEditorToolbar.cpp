#include "MainWindow/UI/SEditorToolbar.h"

#include "Application/MApplication.h"
#include "CommandPalette/UI/SCommandPalette.h"
#include "MEditor.h"
#include "MainWindow/Library/FMainWindow.h"
#include "Menus/UI/SMenuList.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

SEditorToolbar::SEditorToolbar(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SEditorToolbar::Draw()
{
    if (SUI::BeginMainMenuBar())
    {
        // The crescent and the project, then the menus
        SUI::Icon(EUIIcon::Moon, EUITone::Muted);
        SUI::SameLine(6.0f);
        SUI::TextInFont(Editor.GetProjectName(), EUIFont::Strong);
        SUI::SameLine(10.0f);
        DrawMenus();

        // The play controls sit in the middle of the room that the end of the bar leaves
        const FToolbarView Bar = FMainWindow::GetToolbar(Editor);
        const float PaletteWidth = SUI::Scaled(240.0f);
        const float EndWidth = PaletteWidth + SUI::GetButtonWidth(Bar.SaveLabel, EUIIcon::Save)
            + SUI::GetButtonWidth(Bar.BuildLabel, EUIIcon::Hammer) + SUI::GetButtonWidth(Bar.Configuration)
            + SUI::GetItemSpacing().X * 3.0f + SUI::Scaled(1.0f);
        DrawPlayControls(EndWidth);
        DrawBarEnd(Bar, EndWidth, PaletteWidth);
        SUI::EndMainMenuBar();
    }
    DrawDialogs();
}

void SEditorToolbar::DrawBarEnd(const FToolbarView& Bar, float EndWidth, float PaletteWidth)
{
    SUI::SameLine();
    SUI::AlignRight(EndWidth);
    SUI::AlignMiddle(SUI::GetFieldHeight() - SUI::Scaled(2.0f));
    DrawPaletteButton(PaletteWidth);
    SUI::SameLine();
    SUI::AlignMiddle(SUI::GetFieldHeight());
    {
        const SUIDisabledScope Disabled(!Bar.bCanSave);
        if (SUI::Button(Bar.SaveLabel, EUIButton::Outline, EUIIcon::Save))
        {
            FSceneDialogs::SaveAll(Editor);
        }
    }
    SUI::Tooltip(Bar.SaveTooltip);

    // Build & Run Game, and beside it the configuration that opens the build menu
    SUI::SameLine();
    SUI::AlignMiddle(SUI::GetFieldHeight());
    if (SUI::Button(Bar.BuildLabel, Bar.bBuilding ? EUIButton::Danger : EUIButton::Secondary, EUIIcon::Hammer))
    {
        FMainWindow::PressBuild(Editor);
    }
    SUI::Tooltip(Bar.BuildTooltip);
    SUI::SameLine(1.0f);
    SUI::AlignMiddle(SUI::GetFieldHeight());
    if (SUI::Button(Bar.Configuration, EUIButton::Secondary))
    {
        SUI::OpenPopupMenu("Toolbar.Build");
    }
    SUI::Tooltip("Build type for Build & Run Game. Click for Build, Share Game and the types.");
    if (SUI::BeginPopupMenu("Toolbar.Build"))
    {
        DrawMenu(FMainWindow::BuildMenu(Editor, EMainMenu::Build));
        SUI::EndPopupMenu();
    }
}

void SEditorToolbar::DrawMenus()
{
    DrawLibraryMenu("File", EMainMenu::File);
    DrawLibraryMenu("Edit", EMainMenu::Edit);
    DrawLibraryMenu("Entity", EMainMenu::Entity);

    // The panels, then the layouts, which are the UI's own items
    if (SUI::BeginMenu("Window"))
    {
        DrawMenu(FMainWindow::BuildMenu(Editor, EMainMenu::Window));
        if (SUI::BeginMenu("Layout"))
        {
            SUI::LayoutMenuItems();
            SUI::EndMenu();
        }
        SUI::EndMenu();
    }
    DrawLibraryMenu("Help", EMainMenu::Help);
}

void SEditorToolbar::DrawLibraryMenu(FStringView Label, EMainMenu Menu)
{
    if (SUI::BeginMenu(Label))
    {
        DrawMenu(FMainWindow::BuildMenu(Editor, Menu));
        SUI::EndMenu();
    }
}

void SEditorToolbar::DrawMenu(const TArray<FMenuItem>& Items)
{
    const auto Run = [this](const FMenuItem& Item, const FMenuChoice&)
    {
        return FMainWindow::RunMenuItem(Editor, Item);
    };
    SMenuList::DrawAndRun(Items, Run);
}

void SEditorToolbar::DrawPlayControls(float EndWidth)
{
    // The group sits in the middle of the bar; Free the View, Step and Stop show only while the game plays
    const FPlayControlsView Play = FMainWindow::GetPlayControls(Editor);
    const float PlayWidth = FMath::Max(SUI::GetButtonWidth(Play.PlayLabel, Play.PlayIcon), SUI::Scaled(66.0f));
    const float IconWidth = SUI::GetFieldHeight();
    const float Icons = Play.bPlaying ? 4.0f : 1.0f;
    const float GroupWidth = PlayWidth + (IconWidth + SUI::GetItemSpacing().X) * Icons + SUI::Scaled(8.0f);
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
    SUI::Tooltip("Play options");
    if (SUI::BeginPopupMenu("Toolbar.PlayOptions"))
    {
        DrawMenu(FMainWindow::BuildPlayOptions(Editor));
        SUI::EndPopupMenu();
    }
    if (Play.bPlaying)
    {
        SUI::SameLine(2.0f);
        SUI::AlignMiddle(SUI::GetFieldHeight());
        if (SUI::ToolButton("", Play.bEjected ? EUIIcon::Gamepad : EUIIcon::ExternalLink,
                Play.bEjected ? EUITone::Accent : EUITone::Normal))
        {
            Editor.RunCommand("play.eject");
        }
        SUI::Tooltip(Play.bEjected ? FStringView("Back to the game (F8)\nThe game gets its view and controls back.")
                                   : FStringView("Free the View (F8)\nLeaves the game camera to look around."));
        SUI::SameLine(2.0f);
        {
            const SUIDisabledScope Disabled(!Play.bCanStep);
            SUI::AlignMiddle(SUI::GetFieldHeight());
            if (SUI::ToolButton("", EUIIcon::SkipForward, EUITone::Normal))
            {
                Editor.RunCommand("play.step");
            }
        }
        SUI::Tooltip(Play.bCanStep ? FStringView("Step One Frame\nRuns the game for one frame.") : FStringView("Step One Frame\nPause first."));
        SUI::SameLine(2.0f);
        SUI::AlignMiddle(SUI::GetFieldHeight());
        if (SUI::ToolButton("", EUIIcon::Square, EUITone::Error))
        {
            Editor.RunCommand("play.stop");
        }
        SUI::Tooltip("Stop (Esc)");
    }
    SUI::EndFramedGroup(Colors.Field, Play.bPlaying ? FColor::FromHex(0x6B5326) : Colors.LineSoft);
}

void SEditorToolbar::DrawPaletteButton(float Width)
{
    // A field-like button that opens the command palette, with its shortcut at the end
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Canvas("Toolbar.Palette", FVector2(Width, SUI::GetFieldHeight() - SUI::Scaled(2.0f)));
    const FVector2 Size = Canvas.GetSize();
    Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Canvas.IsHovered() ? Colors.Hover : Colors.Field, SUI::Scaled(3.0f));
    Canvas.StrokeRect(FVector2(0.0f, 0.0f), Size, Colors.ControlLine, 1.0f, SUI::Scaled(3.0f));
    const float TextTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f;
    Canvas.Text(FVector2(SUI::Scaled(7.0f), TextTop),
        FString::Format("{}  Search or run\xE2\x80\xA6", SUI::IconText(EUIIcon::Search)), Colors.TextFaint);
    {
        const SUIFontScope Font(EUIFont::MonoSmall);
        const float KeysWidth = SUI::MeasureText("Ctrl K", EUIFont::MonoSmall);
        Canvas.Text(FVector2(Size.X - KeysWidth - SUI::Scaled(7.0f), (Size.Y - SUI::GetLineHeight(EUIFont::MonoSmall)) * 0.5f),
            "Ctrl K", Colors.TextFaint);
    }
    if (Canvas.WasClicked())
    {
        Editor.GetTool<SCommandPalette>().Open();
    }
    SUI::Tooltip("Search or Run (Ctrl K)\n> commands \xC2\xB7 / assets \xC2\xB7 @ entities");
}

void SEditorToolbar::DrawDialogs()
{
    if (const FStringView Dialog = FMainWindow::TakeDialogToOpen(Editor); !Dialog.IsEmpty())
    {
        SUI::OpenConfirm(Dialog);
    }
    DrawBuildFailedDialog();
    DrawAboutDialog();
}

void SEditorToolbar::DrawBuildFailedDialog()
{
    if (SUI::BeginDialog(FMainWindow::BuildFailedId, "Build Failed"))
    {
        {
            const SUICanvas Width("Toolbar.BuildFailed.Width", FVector2(FMath::Max(SUI::GetDialogWidth(), SUI::Scaled(SUI::DialogWidth * 1.4f)), 1.0f));
        }
        const FBuildFailedView Failed = FMainWindow::GetBuildFailed(Editor);
        SUI::Message(EUITone::Error, Failed.Title);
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
            Editor.GetApplication().GetUI().FocusPanel("Debug.Output");
            SUI::CloseDialog();
        }
        SUI::SameLine();
        if (SUI::Button("Close", EUIButton::Ghost) || SUI::IsShortcutPressed("Esc", true) || SUI::WasDialogClosed())
        {
            SUI::CloseDialog();
        }
        SUI::EndDialog();
    }
}

void SEditorToolbar::DrawAboutDialog()
{
    if (SUI::BeginDialog(FMainWindow::AboutId, "About Moon"))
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
        if (SUI::DialogButtons("Close", EUIButton::Primary) != EUIConfirm::Waiting)
        {
            SUI::CloseDialog();
        }
        SUI::EndDialog();
    }
}
