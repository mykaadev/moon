#include "EditorToolbar.h"

#include "AgentPanel/Library/AgentSession.h"
#include "Application/Application.h"
#include "Application/ViewMenu.h"
#include "Commands.h"
#include "Editor.h"
#include "EditorStatusBar.h"
#include "FileSystem/Path.h"
#include "SceneDialogs/Library/SceneDialogs.h"
#include "SceneDocument.h"
#include "Platform/PlatformShell.h"
#include "ProjectBuildTask.h"
#include "ProjectSettingsPanel/UI/ProjectSettingsPanel.h"
#include "UI/UI.h"
#include "UI/UICanvas.h"
#include "UI/UIContext.h"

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
        const int32 Unsaved = Editor.GetScene().GetUnsavedCount();
        const FString SaveLabel = Unsaved > 0 ? FString::Format("Save {}", Unsaved) : FString("Save");
        const FString Configuration = FString::Format("{}  {}", Editor.GetBuildConfiguration(), SUI::IconText(EUIIcon::ChevronDown));
        const bool bBuilding = Editor.GetBuild() != nullptr && Editor.GetBuild()->IsBuilding();
        const FStringView BuildLabel = bBuilding ? FStringView("Cancel Build") : FStringView("Build & Run");
        const float PaletteWidth = SUI::Scaled(200.0f);
        const float AgentWidth = SUI::MeasureText(FAgentSession::GetChipText(), EUIFont::Small) + SUI::Scaled(36.0f);
        const float EndWidth = PaletteWidth + AgentWidth + SUI::GetButtonWidth("Insights", EUIIcon::History) + SUI::GetButtonWidth(Configuration) + SUI::GetButtonWidth(SaveLabel, EUIIcon::Save)
            + SUI::GetButtonWidth(BuildLabel, EUIIcon::Package) + SUI::GetItemSpacing().X * 6.0f + SUI::GetLayoutStatusWidth();
        DrawPlayControls(EndWidth);

        // At the end: the command palette, the agent, the profiler, the build configuration, Save, Build & Run, the layout
        SUI::SameLine();
        SUI::AlignRight(EndWidth);
        SUI::AlignMiddle(SUI::GetFieldHeight() - SUI::Scaled(2.0f));
        DrawPaletteButton(PaletteWidth);
        SUI::SameLine();
        SUI::AlignMiddle(SUI::GetFieldHeight() - SUI::Scaled(4.0f));
        DrawAgentChip(AgentWidth);
        SUI::SameLine();
        SUI::AlignMiddle(SUI::GetFieldHeight());
        if (SUI::Button("Insights", EUIButton::Outline, EUIIcon::History))
        {
            Editor.GetApplication().GetUI().FocusPanel("Debug.Insights");
        }
        SUI::Tooltip("Open the profiler");
        SUI::SameLine();
        SUI::AlignMiddle(SUI::GetFieldHeight());
        if (SUI::Button(Configuration, EUIButton::Outline))
        {
            SUI::OpenPopupMenu("Toolbar.Configuration");
        }
        SUI::Tooltip("The configuration that Build and Build & Run use");
        if (SUI::BeginPopupMenu("Toolbar.Configuration"))
        {
            DrawConfigurationItems();
            SUI::EndPopupMenu();
        }
        SUI::SameLine();
        SUI::AlignMiddle(SUI::GetFieldHeight());
        {
            const SUIDisabledScope Disabled(Unsaved == 0);
            if (SUI::Button(SaveLabel, EUIButton::Outline, EUIIcon::Save))
            {
                FSceneDialogs::SaveAll(Editor);
            }
        }
        SUI::Tooltip(Unsaved > 0 ? FString::Format("Save {}: {} {} changed (Ctrl S)", Editor.GetScene().GetName(), Unsaved, Unsaved == 1 ? "object" : "objects") : FString::Format("{} is saved", Editor.GetScene().GetName()));
        SUI::SameLine();
        SUI::AlignMiddle(SUI::GetFieldHeight());
        if (SUI::Button(BuildLabel, bBuilding ? EUIButton::Danger : EUIButton::Primary, EUIIcon::Package))
        {
            Editor.RunCommand(bBuilding ? "build.cancel" : "build.run");
        }
        SUI::Tooltip(bBuilding ? FString("Stop the running build") : FString::Format("Build the game ({}) and start it in its own window (Ctrl B)", Editor.GetBuildConfiguration()));
        SUI::SameLine();
        SUI::LayoutStatus();
        SUI::EndMainMenuBar();
    }
    DrawDialogs();
}

void SEditorToolbar::DrawMenus()
{
    if (SUI::BeginMenu("File"))
    {
        // The scene: a new one, one of the project's, saving it
        MSceneDocument& Scene = Editor.GetScene();
        const bool bCanEdit = !Editor.IsPlaying();
        if (SUI::MenuItem("New Scene", "", false, bCanEdit))
        {
            FSceneDialogs::New(Editor);
        }
        if (SUI::BeginMenu("Open Scene", bCanEdit))
        {
            const TArray<FString> Scenes = Scene.ListScenes();
            for (const FString& Reference : Scenes)
            {
                if (SUI::MenuItem(Reference, "", Reference == Scene.GetReference()))
                {
                    FSceneDialogs::Open(Editor, Reference);
                }
            }
            if (Scenes.IsEmpty())
            {
                (void)SUI::MenuItem("No scenes yet", "", false, false);
            }
            SUI::Separator();
            if (SUI::MenuItem("Open Scene\xE2\x80\xA6", "Ctrl O"))
            {
                FSceneDialogs::ShowOpen(Editor);
            }
            SUI::EndMenu();
        }
        if (SUI::MenuItem("Save All", "Ctrl S"))
        {
            FSceneDialogs::SaveAll(Editor);
        }
        if (SUI::MenuItem("Save Scene as\xE2\x80\xA6", "", false, bCanEdit))
        {
            FSceneDialogs::ShowSaveAs(Editor);
        }
        CommandMenuItem("scene.setStartup");
        SUI::Separator();
        CommandMenuItem("file.quit");
        SUI::EndMenu();
    }
    if (SUI::BeginMenu("Edit"))
    {
        // Undo and Redo name what they take back or make again
        const MTransactions& Transactions = Editor.GetTransactions();
        CommandMenuItem("edit.undo", Transactions.CanUndo() ? FString::Format("Undo {}", Transactions.GetInfo(Transactions.GetDoneCount() - 1).Title) : FString("Undo"));
        CommandMenuItem("edit.redo", Transactions.CanRedo() ? FString::Format("Redo {}", Transactions.GetInfo(Transactions.GetDoneCount()).Title) : FString("Redo"));
        SUI::Separator();
        CommandMenuItem("edit.copy", "Copy");
        CommandMenuItem("edit.paste", "Paste");
        CommandMenuItem("entity.duplicate", "Duplicate");
        CommandMenuItem("entity.delete", "Delete");
        SUI::Separator();
        CommandMenuItem("palette.open", "Run a Command\xE2\x80\xA6");
        SUI::Separator();
        if (SUI::MenuItem("Project Settings\xE2\x80\xA6"))
        {
            Editor.GetProjectSettings().Show("General");
        }
        if (SUI::MenuItem("Editor Preferences\xE2\x80\xA6"))
        {
            Editor.GetProjectSettings().Show("Appearance");
        }
        if (SUI::MenuItem("History"))
        {
            Editor.GetApplication().GetUI().FocusPanel("Scene.History");
        }
        SUI::EndMenu();
    }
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
        if (SUI::MenuItem("Content Browser", "Ctrl Space", Editor.GetApplication().GetUI().GetPanels().IsOpen("Assets.ContentBrowser")))
        {
            Editor.RunCommand("content.toggle");
        }
        SUI::EndMenu();
    }
    if (SUI::BeginMenu("Entity"))
    {
        CommandMenuItem("entity.create");
        CommandMenuItem("entity.duplicate");
        CommandMenuItem("entity.delete");
        SUI::Separator();
        CommandMenuItem("component.add");
        CommandMenuItem("component.remove");
        SUI::EndMenu();
    }
    if (SUI::BeginMenu("Build"))
    {
        CommandMenuItem("build.run");
        CommandMenuItem("build.build");
        CommandMenuItem("build.cancel");
        SUI::Separator();
        SUI::SectionLabel("Configuration");
        DrawConfigurationItems();
        SUI::EndMenu();
    }
    if (SUI::BeginMenu("Tools"))
    {
        CommandMenuItem("palette.open", "Run a Command\xE2\x80\xA6");
        for (const FStringView Panel : {"Scene.History", "Tools.Agent", "Debug.Insights", "Debug.ConsoleVariables", "Debug.Input"})
        {
            if (const FUIPanelDesc* const Desc = Editor.GetApplication().GetUI().GetPanels().FindDesc(Panel); Desc != nullptr && SUI::MenuItem(Desc->Title))
            {
                Editor.GetApplication().GetUI().FocusPanel(Panel);
            }
        }
        SUI::EndMenu();
    }
    if (SUI::BeginMenu("Help"))
    {
        if (SUI::MenuItem("Documentation"))
        {
            OpenDocument("Docs/README.md");
        }
        if (SUI::MenuItem("Engine Guide"))
        {
            OpenDocument("Docs/Design/EngineGuide.md");
        }
        if (SUI::MenuItem("Keyboard Shortcuts", "Ctrl K"))
        {
            Editor.OpenCommandPalette();
        }
        SUI::Separator();
        if (SUI::MenuItem("About Moon"))
        {
            SUI::OpenConfirm("Toolbar.About");
        }
        SUI::EndMenu();
    }
}

void SEditorToolbar::DrawConfigurationItems()
{
    for (const FStringView Configuration : {"Debug", "Development", "Shipping"})
    {
        if (SUI::MenuItem(Configuration, "", Editor.GetBuildConfiguration() == Configuration))
        {
            Editor.SetBuildConfiguration(Configuration);
        }
    }
}

void SEditorToolbar::DrawAgentChip(float Width)
{
    // A chip in the agent's colors; it opens the Agent Session panel
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Chip("Toolbar.Agent", {Width, SUI::GetFieldHeight() - SUI::Scaled(4.0f)});
    const FVector2 Size = Chip.GetSize();
    Chip.FillRect({0.0f, 0.0f}, Size, Chip.IsHovered() ? Colors.ChipAgent.WithAlpha(255) : Colors.ChipAgent, Size.Y * 0.5f);
    const SUIFontScope Font(EUIFont::Small);
    const float TextTop = (Size.Y - SUI::GetLineHeight(EUIFont::Small)) * 0.5f;
    Chip.Text({SUI::Scaled(9.0f), TextTop}, SUI::IconText(EUIIcon::Agent), Colors.ChipAgentText);
    Chip.Text({SUI::Scaled(27.0f), TextTop}, FAgentSession::GetChipText(), Colors.ChipAgentText.WithAlpha(FAgentSession::IsConnected() ? 255 : 170));
    if (Chip.WasClicked())
    {
        Editor.GetApplication().GetUI().FocusPanel("Tools.Agent");
    }
    SUI::Tooltip(FAgentSession::IsConnected() ? "An agent is connected; open the Agent Session" : "No agent is connected; open the Agent Session");
}

void SEditorToolbar::ShowBuildFailed()
{
    bOpenBuildFailed = true;
}

void SEditorToolbar::DrawDialogs()
{
    if (bOpenBuildFailed)
    {
        bOpenBuildFailed = false;
        SUI::OpenConfirm("Toolbar.BuildFailed");
    }

    // The failed build: its first errors, and the way to the whole output
    if (SUI::BeginDialog("Toolbar.BuildFailed"))
    {
        {
            const SUICanvas Width("Toolbar.BuildFailed.Width", {SUI::Scaled(SUI::DialogWidth * 1.4f), 1.0f});
        }
        const TArray<FString>& Errors = Editor.GetBuildErrors();
        SUI::Message(EUITone::Error, "The game does not compile");
        SUI::Space(4.0f);
        SUI::TextWrapped(FString::Format("Build & Run stopped: {} {} in {} ({}). Play in the editor still runs the game this editor was built with.", Errors.Num(), Errors.Num() == 1 ? "error" : "errors",
                             Editor.GetProjectName(), Editor.GetBuildConfiguration()),
            EUITone::Muted);
        SUI::Space(4.0f);
        for (int32 Index = 0; Index < Errors.Num() && Index < 6; ++Index)
        {
            SUI::TextInFont(Errors[Index], EUIFont::MonoSmall, EUITone::Muted);
        }
        SUI::Space(12.0f);
        SUI::AlignRight(SUI::GetButtonWidth("Show Output") + SUI::GetButtonWidth("Close") + SUI::GetItemSpacing().X);
        if (SUI::Button("Show Output", EUIButton::Primary))
        {
            Editor.GetApplication().GetUI().FocusPanel("Debug.Output");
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
    if (SUI::BeginDialog("Toolbar.About"))
    {
        SUI::Icon(EUIIcon::Moon, EUITone::Accent);
        SUI::SameLine(6.0f);
        SUI::Title("Moon Editor");
        SUI::Text(FString::Format("Version 0.1 \xC2\xB7 {}", SEditorStatusBar::GetBuildText()), EUITone::Muted);
        SUI::Space(6.0f);
        if (SUI::BeginProperties("Toolbar.About.Properties"))
        {
            SUI::Property("Project");
            SUI::Text(Editor.GetProjectName());
            SUI::Property("Engine folder");
            SUI::TextMono(ENGINE_DIRECTORY, EUITone::Muted);
            SUI::EndProperties();
        }
        if (SUI::DialogButtons("Close", EUIButton::Primary) != EUIConfirm::Waiting)
        {
        }
        SUI::EndDialog();
    }
}

void SEditorToolbar::OpenDocument(FStringView RelativePath)
{
    if (const TResult<void> Opened = FPlatformShell::OpenFile(FPath::Combine(ENGINE_DIRECTORY, RelativePath)); Opened.IsError())
    {
        SUI::Notify(EUINotify::Warning, Opened.GetError().Message);
    }
}

void SEditorToolbar::DrawPlayControls(float EndWidth)
{
    const bool bPlaying = Editor.IsPlaying();
    const bool bPaused = Editor.IsPaused();
    const FStringView PlayLabel = bPlaying && !bPaused ? FStringView("Pause") : (bPaused ? FStringView("Resume") : FStringView("Play"));
    const EUIIcon PlayIcon = bPlaying && !bPaused ? EUIIcon::Pause : EUIIcon::Play;

    // The group sits in the middle of the bar
    const float PlayWidth = FMath::Max(SUI::GetButtonWidth(PlayLabel, PlayIcon), SUI::Scaled(66.0f));
    const float IconWidth = SUI::GetFieldHeight();
    const float GroupWidth = PlayWidth + IconWidth * 2.0f + SUI::GetItemSpacing().X * 2.0f + SUI::Scaled(8.0f);
    SUI::SameLine();
    SUI::AlignCenter(GroupWidth + EndWidth);

    const FUIColors& Colors = SUI::GetStyle().Colors;
    SUI::AlignMiddle(SUI::GetFieldHeight(EUIFont::Strong));
    SUI::BeginFramedGroup();
    if (SUI::ToolButton(PlayLabel, PlayIcon, bPlaying ? EUITone::Warning : EUITone::Ok, PlayWidth))
    {
        Editor.RunCommand(bPlaying ? "play.pause" : "play.start");
    }
    SUI::Tooltip(bPlaying ? (bPaused ? "Let the game run again" : "Pause the game") : "Play the game in the viewport, in a world of its own (Alt P)");
    SUI::SameLine(2.0f);
    {
        const SUIDisabledScope Disabled(!Editor.GetCommands().CanRun("play.step"));
        SUI::AlignMiddle(SUI::GetFieldHeight());
        if (SUI::ToolButton("", EUIIcon::Step, EUITone::Normal))
        {
            Editor.RunCommand("play.step");
        }
    }
    SUI::Tooltip("Step one frame");
    SUI::SameLine(2.0f);
    {
        const SUIDisabledScope Disabled(!Editor.GetCommands().CanRun("play.stop"));
        SUI::AlignMiddle(SUI::GetFieldHeight());
        if (SUI::ToolButton("", EUIIcon::Stop, EUITone::Error))
        {
            Editor.RunCommand("play.stop");
        }
    }
    SUI::Tooltip("Stop and discard the play world (Esc)");
    SUI::EndFramedGroup(Colors.Field, bPlaying ? FColor::FromHex(0x6B5326) : Colors.LineSoft);
}

void SEditorToolbar::CommandMenuItem(FStringView Id, FStringView Label)
{
    const FCommandDesc* const Command = Editor.GetCommands().Find(Id);
    if (Command == nullptr)
    {
        return;
    }
    if (SUI::MenuItem(Label.IsEmpty() ? FStringView(Command->Title) : Label, Command->Shortcut, false, Editor.GetCommands().CanRun(Id)))
    {
        Editor.RunCommand(Id);
    }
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
        Editor.OpenCommandPalette();
    }
    SUI::Tooltip("Find any command by name and run it (Ctrl K)");
}
