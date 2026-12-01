#include "EditorToolbar.h"

#include "Application/Application.h"
#include "Commands.h"
#include "Editor.h"
#include "UI/UI.h"
#include "UI/UICanvas.h"
#include "UI/UIContext.h"

SEditorToolbar::SEditorToolbar(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SEditorToolbar::Draw()
{
    if (!SUI::BeginMainMenuBar())
    {
        return;
    }

    // Moon and the project
    SUI::Icon(EUIIcon::Moon, EUITone::Accent);
    SUI::SameLine(6.0f);
    SUI::TextInFont("Moon", EUIFont::Strong);
    SUI::SameLine(6.0f);
    SUI::Text(Editor.GetProjectName(), EUITone::Faint);
    SUI::SameLine(10.0f);

    if (SUI::BeginMenu("File"))
    {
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
        CommandMenuItem("entity.duplicate", "Duplicate");
        CommandMenuItem("entity.delete", "Delete");
        SUI::Separator();
        CommandMenuItem("palette.open", "Run a Command\xE2\x80\xA6");
        if (SUI::MenuItem("History"))
        {
            Editor.GetApplication().GetUI().FocusPanel("Level.History");
        }
        SUI::EndMenu();
    }
    if (SUI::BeginMenu("Entity"))
    {
        CommandMenuItem("entity.create");
        CommandMenuItem("entity.duplicate");
        CommandMenuItem("entity.delete");
        SUI::EndMenu();
    }
    if (SUI::BeginMenu("Window"))
    {
        SUI::PanelMenuItems();
        SUI::LayoutMenuItems();
        SUI::EndMenu();
    }

    DrawPlayControls();

    // At the end: the command palette, the profiler and the layout in use
    const float PaletteWidth = SUI::Scaled(200.0f);
    SUI::SameLine();
    SUI::AlignRight(PaletteWidth + SUI::GetButtonWidth("Insights", EUIIcon::History) + SUI::GetItemSpacing().X * 2.0f + SUI::Scaled(150.0f));
    DrawPaletteButton(PaletteWidth);
    SUI::SameLine();
    if (SUI::Button("Insights", EUIButton::Outline, EUIIcon::History))
    {
        Editor.GetApplication().GetUI().FocusPanel("Debug.Insights");
    }
    SUI::Tooltip("Open the profiler");
    SUI::SameLine();
    SUI::LayoutStatus();
    SUI::EndMainMenuBar();
}

void SEditorToolbar::DrawPlayControls()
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
    SUI::AlignCenter(GroupWidth);

    const FUIColors& Colors = SUI::GetStyle().Colors;
    SUI::BeginFramedGroup();
    if (SUI::ToolButton(PlayLabel, PlayIcon, bPlaying ? EUITone::Warning : EUITone::Ok, PlayWidth))
    {
        Editor.RunCommand(bPlaying ? "play.pause" : "play.start");
    }
    SUI::Tooltip(bPlaying ? (bPaused ? "Let the game run again" : "Pause the game") : "Play the game in the viewport, in a world of its own (Alt P)");
    SUI::SameLine(2.0f);
    {
        const SUIDisabledScope Disabled(!Editor.GetCommands().CanRun("play.step"));
        if (SUI::ToolButton("", EUIIcon::Step, EUITone::Normal))
        {
            Editor.RunCommand("play.step");
        }
    }
    SUI::Tooltip("Step one frame");
    SUI::SameLine(2.0f);
    {
        const SUIDisabledScope Disabled(!Editor.GetCommands().CanRun("play.stop"));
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
