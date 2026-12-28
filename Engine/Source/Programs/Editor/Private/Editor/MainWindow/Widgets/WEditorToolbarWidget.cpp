#include "Editor/MainWindow/Widgets/WEditorToolbarWidget.h"

#include "Application/Objects/MApplication.h"
#include "Editor/CommandBar/Tools/MCommandBarTool.h"
#include "Editor/MainWindow/Tools/MMainWindowTool.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/SceneDialogs/Tools/MSceneDialogsTool.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Widgets/WUICanvasWidget.h"

WEditorToolbarWidget::WEditorToolbarWidget(MEditor& InEditor)
    : Editor(InEditor), Row(InEditor)
{
}

void WEditorToolbarWidget::Draw()
{
    if (LUILibrary::BeginMainMenuBar())
    {
        // The crescent and the project, then the menus
        LUILibrary::Icon(EUIIcon::Moon, EUITone::Muted);
        LUILibrary::SameLine(6.0f);
        LUILibrary::TextInFont(Editor.GetProjectTitle(), EUIFont::Strong);
        LUILibrary::SameLine(10.0f);
        DrawMenus();

        // The play controls sit in the middle of the room that the end of the bar leaves
        const FToolbarView Bar = Editor.GetTool<MMainWindowTool>().GetToolbar();
        const float BarWidth = LUILibrary::Scaled(240.0f);
        const float EndWidth = BarWidth + LUILibrary::GetButtonWidth(Bar.SaveLabel, EUIIcon::Save)
            + LUILibrary::GetButtonWidth(Bar.BuildLabel, EUIIcon::Hammer) + LUILibrary::GetButtonWidth(Bar.Configuration)
            + LUILibrary::GetItemSpacing().X * 3.0f + LUILibrary::Scaled(1.0f);
        DrawPlayControls(EndWidth);
        DrawBarEnd(Bar, EndWidth, BarWidth);
        LUILibrary::EndMainMenuBar();
    }
    Row.Draw();
    DrawDialogs();
}

void WEditorToolbarWidget::DrawBarEnd(const FToolbarView& Bar, float EndWidth, float BarWidth)
{
    LUILibrary::SameLine();
    LUILibrary::AlignRight(EndWidth);
    LUILibrary::AlignMiddle(LUILibrary::GetFieldHeight() - LUILibrary::Scaled(2.0f));
    Editor.GetTool<MCommandBarTool>().DrawField(BarWidth);
    LUILibrary::SameLine();
    LUILibrary::AlignMiddle(LUILibrary::GetFieldHeight());
    {
        const MUIDisabledScope Disabled(!Bar.bCanSave);
        if (LUILibrary::Button(Bar.SaveLabel, EUIButton::Outline, EUIIcon::Save))
        {
            Editor.GetTool<MSceneDialogsTool>().SaveAll();
        }
    }
    LUILibrary::Tooltip(Bar.SaveTooltip);

    // Build & Run Game, and beside it the configuration that opens the build menu
    LUILibrary::SameLine();
    LUILibrary::AlignMiddle(LUILibrary::GetFieldHeight());
    if (LUILibrary::Button(Bar.BuildLabel, Bar.bBuilding ? EUIButton::Danger : EUIButton::Secondary, EUIIcon::Hammer))
    {
        Editor.GetTool<MMainWindowTool>().PressBuild();
    }
    LUILibrary::Tooltip(Bar.BuildTooltip);
    LUILibrary::SameLine(1.0f);
    LUILibrary::AlignMiddle(LUILibrary::GetFieldHeight());
    if (LUILibrary::Button(Bar.Configuration, EUIButton::Secondary))
    {
        LUILibrary::OpenPopupMenu("Toolbar.Build");
    }
    LUILibrary::Tooltip("Build type for Build & Run Game. Click for Build, Zip Project and the types.");
    if (LUILibrary::BeginPopupMenu("Toolbar.Build"))
    {
        DrawMenu(Editor.GetTool<MMainWindowTool>().BuildMenu(EMainMenu::Build));
        LUILibrary::EndPopupMenu();
    }
}

void WEditorToolbarWidget::DrawMenus()
{
    DrawLibraryMenu("File", EMainMenu::File);
    DrawLibraryMenu("Edit", EMainMenu::Edit);
    DrawLibraryMenu("Entity", EMainMenu::Entity);

    // The panels, then the layouts, which are the UI's own items
    if (LUILibrary::BeginMenu("Window"))
    {
        DrawMenu(Editor.GetTool<MMainWindowTool>().BuildMenu(EMainMenu::Window));
        if (LUILibrary::BeginMenu("Layout"))
        {
            LUILibrary::LayoutMenuItems();
            LUILibrary::EndMenu();
        }
        LUILibrary::EndMenu();
    }
    DrawLibraryMenu("Help", EMainMenu::Help);
}

void WEditorToolbarWidget::DrawLibraryMenu(FStringView Label, EMainMenu Menu)
{
    if (LUILibrary::BeginMenu(Label))
    {
        DrawMenu(Editor.GetTool<MMainWindowTool>().BuildMenu(Menu));
        LUILibrary::EndMenu();
    }
}

void WEditorToolbarWidget::DrawMenu(const TArray<FMenuItem>& Items)
{
    const auto Run = [this](const FMenuItem& Item, const FMenuChoice&)
    {
        return Editor.GetTool<MMainWindowTool>().RunMenuItem(Item);
    };
    WMenuListWidget::DrawAndRun(Items, Run);
}

void WEditorToolbarWidget::DrawPlayControls(float EndWidth)
{
    // The group sits in the middle of the bar; Free the View, Step and Stop show only while the game plays
    const FPlayControlsView Play = Editor.GetTool<MMainWindowTool>().GetPlayControls();
    const float PlayWidth = LMathLibrary::Max(LUILibrary::GetButtonWidth(Play.PlayLabel, Play.PlayIcon), LUILibrary::Scaled(66.0f));
    const float IconWidth = LUILibrary::GetFieldHeight();
    const float Icons = Play.bPlaying ? 4.0f : 1.0f;
    const float GroupWidth = PlayWidth + (IconWidth + LUILibrary::GetItemSpacing().X) * Icons + LUILibrary::Scaled(8.0f);
    LUILibrary::SameLine();
    LUILibrary::AlignCenter(GroupWidth + EndWidth);

    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    LUILibrary::AlignMiddle(LUILibrary::GetFieldHeight(EUIFont::Strong));
    LUILibrary::BeginFramedGroup();
    if (LUILibrary::ToolButton(Play.PlayLabel, Play.PlayIcon, Play.PlayTone, PlayWidth))
    {
        Editor.GetTool<MMainWindowTool>().PressPlay();
    }
    LUILibrary::Tooltip(Play.PlayTooltip);
    LUILibrary::SameLine(2.0f);
    LUILibrary::AlignMiddle(LUILibrary::GetFieldHeight());
    if (LUILibrary::ToolButton("", EUIIcon::ChevronDown, EUITone::Muted))
    {
        LUILibrary::OpenPopupMenu("Toolbar.PlayOptions");
    }
    LUILibrary::Tooltip("Play options");
    if (LUILibrary::BeginPopupMenu("Toolbar.PlayOptions"))
    {
        DrawMenu(Editor.GetTool<MMainWindowTool>().BuildPlayOptions());
        LUILibrary::EndPopupMenu();
    }
    if (Play.bPlaying)
    {
        LUILibrary::SameLine(2.0f);
        LUILibrary::AlignMiddle(LUILibrary::GetFieldHeight());
        if (LUILibrary::ToolButton("", Play.bEjected ? EUIIcon::Gamepad : EUIIcon::ExternalLink,
                Play.bEjected ? EUITone::Accent : EUITone::Normal))
        {
            Editor.RunCommand("play.eject");
        }
        LUILibrary::Tooltip(Play.bEjected ? FStringView("Back to the game (F8)\nThe game gets its view and controls back.")
                                   : FStringView("Free the View (F8)\nLeaves the game camera to look around."));
        LUILibrary::SameLine(2.0f);
        {
            const MUIDisabledScope Disabled(!Play.bCanStep);
            LUILibrary::AlignMiddle(LUILibrary::GetFieldHeight());
            if (LUILibrary::ToolButton("", EUIIcon::SkipForward, EUITone::Normal))
            {
                Editor.RunCommand("play.step");
            }
        }
        LUILibrary::Tooltip(Play.bCanStep ? FStringView("Step One Frame\nRuns the game for one frame.") : FStringView("Step One Frame\nPause first."));
        LUILibrary::SameLine(2.0f);
        LUILibrary::AlignMiddle(LUILibrary::GetFieldHeight());
        if (LUILibrary::ToolButton("", EUIIcon::Square, EUITone::Error))
        {
            Editor.RunCommand("play.stop");
        }
        LUILibrary::Tooltip("Stop (Esc)");
    }
    LUILibrary::EndFramedGroup(Colors.Field, Play.bPlaying ? FColor::FromHex(0x6B5326) : Colors.LineSoft);
}

void WEditorToolbarWidget::DrawDialogs()
{
    if (const FStringView Dialog = Editor.GetTool<MMainWindowTool>().TakeDialogToOpen(); !Dialog.IsEmpty())
    {
        LUILibrary::OpenConfirm(Dialog);
    }
    DrawBuildFailedDialog();
    DrawAboutDialog();
}

void WEditorToolbarWidget::DrawBuildFailedDialog()
{
    if (LUILibrary::BeginDialog(MMainWindowTool::BuildFailedId, "Build Failed"))
    {
        {
            const WUICanvasWidget Width("Toolbar.BuildFailed.Width", FVector2(LMathLibrary::Max(LUILibrary::GetDialogWidth(), LUILibrary::Scaled(LUILibrary::DialogWidth * 1.4f)), 1.0f));
        }
        const FBuildFailedView Failed = Editor.GetTool<MMainWindowTool>().GetBuildFailed();
        LUILibrary::Message(EUITone::Error, Failed.Title);
        LUILibrary::Space(4.0f);
        LUILibrary::TextWrapped(Failed.Summary, EUITone::Muted);
        LUILibrary::Space(4.0f);
        for (const FString& Error : Failed.Errors)
        {
            LUILibrary::TextInFont(Error, EUIFont::MonoSmall, EUITone::Muted);
        }
        LUILibrary::Space(12.0f);
        LUILibrary::AlignRight(LUILibrary::GetButtonWidth("Show Output") + LUILibrary::GetButtonWidth("Close") + LUILibrary::GetItemSpacing().X);
        const bool bShowOutput = LUILibrary::Button("Show Output", EUIButton::Primary);
        LUILibrary::Tooltip("Show Output\nOpens the Output Log with the full build messages.");
        if (bShowOutput)
        {
            Editor.GetApplication().GetUI().FocusPanel("Debug.Output");
            LUILibrary::CloseDialog();
        }
        LUILibrary::SameLine();
        const bool bClose = LUILibrary::Button("Close", EUIButton::Ghost);
        LUILibrary::Tooltip("Close (Esc)\nCloses this message.");
        if (bClose || LUILibrary::IsShortcutPressed("Esc", true) || LUILibrary::WasDialogClosed())
        {
            LUILibrary::CloseDialog();
        }
        LUILibrary::EndDialog();
    }
}

void WEditorToolbarWidget::DrawAboutDialog()
{
    if (LUILibrary::BeginDialog(MMainWindowTool::AboutId, "About Moon"))
    {
        const FAboutView About = Editor.GetTool<MMainWindowTool>().GetAbout();
        LUILibrary::Icon(EUIIcon::Moon, EUITone::Accent);
        LUILibrary::SameLine(6.0f);
        LUILibrary::Title("Moon Editor");
        LUILibrary::Text(About.Version, EUITone::Muted);
        LUILibrary::Space(6.0f);
        if (LUILibrary::BeginProperties("Toolbar.About.Properties"))
        {
            LUILibrary::Property("Project");
            LUILibrary::Text(About.Project);
            LUILibrary::Property("Engine folder");
            LUILibrary::TextMono(About.EngineFolder, EUITone::Muted);
            LUILibrary::EndProperties();
        }
        if (LUILibrary::DialogButtons("Close", EUIButton::Primary) != EUIConfirm::Waiting)
        {
            LUILibrary::CloseDialog();
        }
        LUILibrary::EndDialog();
    }
}
