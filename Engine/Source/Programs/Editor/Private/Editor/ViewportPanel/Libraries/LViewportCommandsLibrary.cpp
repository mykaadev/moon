#include "Editor/ViewportPanel/Libraries/LViewportCommandsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ViewportPanel/Libraries/LViewBookmarksLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportEditsLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportMenusLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportNavigationLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportSnapsLibrary.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "World/Components/CCameraComponent.h"
#include "World/Components/CTransformComponent.h"

// A tool, with its command and key
struct FViewportToolInfo
{
    // The tool
    EViewportTool Tool;

    // Its command id, such as "tool.move"
    FStringView Id;

    // Its name, such as "Move"
    FStringView Title;

    // The key that picks it
    FStringView Key;

    // Its button's icon
    FUIIcon Icon;
};

// The tools, in the bar's order
static constexpr FViewportToolInfo ViewportTools[] = {
    {EViewportTool::Select, "tool.select", "Select", "Q", EUIIcon::MousePointer},
    {EViewportTool::Move, "tool.move", "Move", "W", EUIIcon::Move},
    {EViewportTool::Rotate, "tool.rotate", "Rotate", "E", EUIIcon::RotateCw},
    {EViewportTool::Scale, "tool.scale", "Scale", "R", EUIIcon::Scaling},
};

void LViewportCommandsLibrary::Register(MEditorTool& Tool, FViewportData& Data, MEditor& Editor)
{
    RegisterTools(Tool, Data);
    RegisterLooks(Tool, Data, Editor);
    RegisterEdits(Tool, Data, Editor);
    RegisterBookmarks(Tool, Data, Editor);
    RegisterPiloting(Tool, Data, Editor);
    RegisterViews(Tool, Data, Editor);
    LViewportSnapsLibrary::RegisterCommands(Tool, Data, Editor);
}

TArray<FViewportToolView> LViewportCommandsLibrary::GetTools(const FViewportData& Data)
{
    TArray<FViewportToolView> Tools;
    for (const FViewportToolInfo& Info : ViewportTools)
    {
        FViewportToolView Button;
        Button.Tool = Info.Tool;
        Button.Icon = Info.Icon;
        Button.bChosen = Data.Tool == Info.Tool;
        Button.Tooltip = FString::Format("{} ({})", Info.Title, Info.Key);
        Tools.Add(MoveTemp(Button));
    }
    return Tools;
}

FStringView LViewportCommandsLibrary::GetToolTitle(EViewportTool Tool)
{
    for (const FViewportToolInfo& Info : ViewportTools)
    {
        if (Info.Tool == Tool)
        {
            return Info.Title;
        }
    }
    return {};
}

TResult<FCommandResult> LViewportCommandsLibrary::SetBookmark(FViewportData& Data, MEditor& Editor, int32 Slot)
{
    const MSceneDocument& Document = Editor.GetActiveFile();
    if (Document.IsUntitled())
    {
        return MakeError("Save the scene first: bookmarks are kept by its name.");
    }
    FViewBookmarkList Bookmarks = Data.Bookmarks;
    LViewBookmarksLibrary::Set(Bookmarks, Document.GetReference(), Slot, Data.GetPane().View.GetFinalPose());
    if (Data.bKeepBookmarks)
    {
        ENGINE_RETURN_IF_ERROR(LViewBookmarksLibrary::Save(Bookmarks, Editor.GetProjectName()));
    }
    Data.Bookmarks = MoveTemp(Bookmarks);
    return FCommandResult(FString::Format("Bookmark {} keeps this view of {}.", Slot, Document.GetName()));
}

void LViewportCommandsLibrary::RegisterTools(MEditorTool& Tool, FViewportData& Data)
{
    for (const FViewportToolInfo& Info : ViewportTools)
    {
        const EViewportTool ToolToSet = Info.Tool;
        FCommandDesc ToolCommand(Info.Id, FString::Format("{} Tool", Info.Title));
        ToolCommand.Category = "Viewport";
        ToolCommand.Description = FString::Format("Chooses the {} tool of the viewport.", Info.Title);
        ToolCommand.Shortcut = FString(Info.Key);
        ToolCommand.Run = [&Data, ToolToSet](const FCommandArguments&)
        {
            LViewportLibrary::SetTool(Data, ToolToSet);
            return FCommandResult();
        };
        Tool.RegisterCommand(MoveTemp(ToolCommand));
    }
}

void LViewportCommandsLibrary::RegisterLooks(MEditorTool& Tool, FViewportData& Data, MEditor& Editor)
{
    FCommandDesc ModeCommand("view.mode", "View Mode");
    ModeCommand.Category = "Viewport";
    ModeCommand.Description =
        "Chooses how every view draws the scene: any view mode of the viewport, such as lit, unlit or wireframe.";
    ModeCommand.Inputs.Add(FCommandInput::MakeRequired("mode", "lit | unlit | wireframe | ...", ""));
    ModeCommand.Run = [&Editor](const FCommandArguments& Arguments)
    {
        return RunMode(Editor, Arguments);
    };
    Tool.RegisterCommand(MoveTemp(ModeCommand));

    FCommandDesc FocusCommand("view.focus", "Frame Selection");
    FocusCommand.Category = "Viewport";
    FocusCommand.Description = "Moves the view smoothly until the selected entities fill it.";
    FocusCommand.Shortcut = "F";
    FocusCommand.RunsWhen = "while an entity with a place is selected";
    FocusCommand.CanRun = [&Editor]()
    {
        return Editor.GetSelection().IsValid() && Editor.GetSelection().HasComponent<CTransformComponent>();
    };
    FocusCommand.Run = [&Data, &Editor](const FCommandArguments&)
    {
        LViewportNavigationLibrary::FocusSelection(Data, Editor);
        return FCommandResult();
    };
    RegisterViewCommand(Tool, Data, Editor, MoveTemp(FocusCommand));

    FCommandDesc PlaneCommand("view.plane", "Look at 2D Plane");
    PlaneCommand.Category = "Viewport";
    PlaneCommand.Description = "Looks at the scene's 2D plane without perspective: from the top for a top-down scene, from "
                               "the front for a side view.";
    PlaneCommand.Run = [&Data, &Editor](const FCommandArguments&)
    {
        LViewportNavigationLibrary::SetPlaneView(Data, Editor);
        return FCommandResult();
    };
    RegisterViewCommand(Tool, Data, Editor, MoveTemp(PlaneCommand));
}

TResult<FCommandResult> LViewportCommandsLibrary::RunMode(MEditor& Editor, const FCommandArguments& Arguments)
{
    const FString& Mode = Arguments.GetArgument("mode");
    if (!LViewportMenusLibrary::SetMode(Editor, Mode))
    {
        return MakeError("There is no view mode '{}': the menu of view modes on the viewport's bar lists them.", Mode);
    }
    return FCommandResult();
}

void LViewportCommandsLibrary::RegisterViews(MEditorTool& Tool, FViewportData& Data, MEditor& Editor)
{
    for (const EEditorView ViewToSet : MEditorViewCamera::Views)
    {
        const FStringView Title = MEditorViewCamera::GetName(ViewToSet);
        FCommandDesc ViewCommand(GetViewCommandId(ViewToSet), Title);
        ViewCommand.Category = "Viewport";
        ViewCommand.Description = ViewToSet == EEditorView::Perspective
            ? FString("Looks at the scene in perspective: the right button looks and flies, Alt and the left button orbit.")
            : FString::Format("Looks at the scene from the {}, without perspective.", FString(Title).ToLower());
        ViewCommand.Shortcut = FString(MEditorViewCamera::GetShortcut(ViewToSet));
        ViewCommand.Run = [&Data, ViewToSet](const FCommandArguments&)
        {
            Data.GetPane().View.SwitchView(ViewToSet, Data.GetPane().PictureSize);
            return FCommandResult();
        };
        RegisterViewCommand(Tool, Data, Editor, MoveTemp(ViewCommand));
    }
}

void LViewportCommandsLibrary::RegisterBookmarks(MEditorTool& Tool, FViewportData& Data, MEditor& Editor)
{
    FCommandDesc LayoutCommand("view.layout", "Viewport Layout");
    LayoutCommand.Category = "Viewport";
    LayoutCommand.Description =
        "Shows one, two or four panes, each with a view of its own; the pane last clicked takes the keys and commands.";
    LayoutCommand.Inputs.Add(FCommandInput::MakeRequired("panes", "1, 2 or 4", ""));
    LayoutCommand.Run = [&Data, &Editor](const FCommandArguments& Arguments)
    {
        return RunLayout(Data, Editor, Arguments);
    };
    RegisterViewCommand(Tool, Data, Editor, MoveTemp(LayoutCommand));

    FCommandDesc SpeedCommand("view.cameraSpeed", "Set Camera Speed");
    SpeedCommand.Category = "Viewport";
    SpeedCommand.Description = "Sets how fast the perspective view flies; the wheel changes it during a flight.";
    SpeedCommand.Inputs.Add(FCommandInput::MakeRequired("speed", "number", "Meters per second, such as 10"));
    SpeedCommand.Run = [&Data, &Editor](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const FString& Speed = Arguments.GetArgument("speed");
        const TOptional<double> Meters = Speed.View().ToDouble();
        if (!Meters.IsSet() || Meters.GetValue() <= 0.0)
        {
            return MakeError("The camera's speed is a number above 0, not '{}'.", Speed);
        }
        LViewportNavigationLibrary::SetFlySpeed(Data, Editor, static_cast<float>(Meters.GetValue() * 100.0));
        return FCommandResult(FString::Format("The camera flies at {}.", LViewportNavigationLibrary::GetFlySpeedLabel(Data)));
    };
    Tool.RegisterCommand(MoveTemp(SpeedCommand));

    for (int32 Slot = 1; Slot <= LViewBookmarksLibrary::SlotCount; ++Slot)
    {
        FCommandDesc SetCommand(
            FString::Format("view.bookmark{}", Slot), FString::Format("Set Bookmark {}", Slot));
        SetCommand.Category = "Bookmarks";
        SetCommand.Description = FString::Format("Keeps the view in bookmark {} of the open scene, for this user.", Slot);
        SetCommand.Shortcut = FString::Format("Ctrl Shift {}", Slot);
        SetCommand.Run = [&Data, &Editor, Slot](const FCommandArguments&)
        {
            return SetBookmark(Data, Editor, Slot);
        };
        RegisterViewCommand(Tool, Data, Editor, MoveTemp(SetCommand));

        FCommandDesc GoCommand(
            FString::Format("view.goToBookmark{}", Slot), FString::Format("Go to Bookmark {}", Slot));
        GoCommand.Category = "Bookmarks";
        GoCommand.Description = FString::Format("Moves the view to bookmark {} of the open scene.", Slot);
        GoCommand.Shortcut = FString::Format("Shift {}", Slot);
        GoCommand.Run = [&Data, &Editor, Slot](const FCommandArguments&)
        {
            return RunGoToBookmark(Data, Editor, Slot);
        };
        RegisterViewCommand(Tool, Data, Editor, MoveTemp(GoCommand));
    }
}

TResult<FCommandResult> LViewportCommandsLibrary::RunLayout(FViewportData& Data, MEditor& Editor, const FCommandArguments& Arguments)
{
    const FString& Panes = Arguments.GetArgument("panes");
    if (Panes != "1" && Panes != "2" && Panes != "4")
    {
        return MakeError("The viewport shows 1, 2 or 4 panes, not '{}'.", Panes);
    }
    LViewportLibrary::SetLayout(Data, Editor, LViewportLibrary::ReadLayout(Panes));
    return FCommandResult();
}

TResult<FCommandResult> LViewportCommandsLibrary::RunGoToBookmark(FViewportData& Data, MEditor& Editor, int32 Slot)
{
    TResult<FCommandResult> Result = LViewportNavigationLibrary::GoToBookmark(Data, Editor, Slot);
    if (!Result.IsError())
    {
        LViewportEditsLibrary::StopPiloting(Data);
    }
    return Result;
}

void LViewportCommandsLibrary::RegisterEdits(MEditorTool& Tool, FViewportData& Data, MEditor& Editor)
{
    FCommandDesc FloorCommand("view.snapToFloor", "Snap to Floor");
    FloorCommand.Category = "Viewport";
    FloorCommand.Description =
        "Moves each selected entity up or down until it rests on the mesh under it, or on the ground.";
    FloorCommand.Shortcut = "End";
    FloorCommand.RunsWhen = "while an entity with a place is selected and the game is stopped";
    FloorCommand.CanRun = [&Editor]()
    {
        return Editor.CanEdit() && Editor.GetSelection().IsValid() && Editor.GetSelection().HasComponent<CTransformComponent>();
    };
    FloorCommand.Run = [&Editor](const FCommandArguments&)
    {
        return LViewportEditsLibrary::SnapToFloor(Editor);
    };
    Tool.RegisterCommand(MoveTemp(FloorCommand));

    FCommandDesc CameraCommand("view.cameraFromView", "Add Camera Here");
    CameraCommand.Category = "Viewport";
    CameraCommand.Description = "Adds a camera that sees what the view sees, and selects it.";
    CameraCommand.RunsWhen = "while the game is stopped";
    CameraCommand.CanRun = [&Editor]()
    {
        return Editor.CanEdit();
    };
    CameraCommand.Run = [&Data, &Editor](const FCommandArguments&)
    {
        return LViewportEditsLibrary::CreateCameraFromView(Data, Editor);
    };
    RegisterViewCommand(Tool, Data, Editor, MoveTemp(CameraCommand));

    FCommandDesc SpaceCommand("view.space", "Switch Gizmo: World / Local");
    SpaceCommand.Category = "Viewport";
    SpaceCommand.Description = "Switches the gizmo's handles between the world's axes and the selection's own.";
    SpaceCommand.Run = [&Data](const FCommandArguments&)
    {
        LViewportLibrary::ToggleSpace(Data);
        return FCommandResult(LViewportLibrary::IsLocalSpace(Data) ? FString("The gizmo follows the selection's own axes.")
                                                            : FString("The gizmo follows the world's axes."));
    };
    Tool.RegisterCommand(MoveTemp(SpaceCommand));
}

void LViewportCommandsLibrary::RegisterPiloting(MEditorTool& Tool, FViewportData& Data, MEditor& Editor)
{
    FCommandDesc PilotCommand("view.pilot", "Look Through Camera");
    PilotCommand.Category = "Viewport";
    PilotCommand.Description = "Moving the view moves the camera; each move is an undo step.";
    PilotCommand.Inputs.Add(FCommandInput::MakeOptional("entity", "entity", "The camera; left out, the selection"));
    PilotCommand.RunsWhen = "while the game is stopped";
    PilotCommand.CanRun = [&Editor]()
    {
        return Editor.CanEdit();
    };
    PilotCommand.Run = [&Data, &Editor](const FCommandArguments& Arguments)
    {
        return RunPilot(Data, Editor, Arguments);
    };
    RegisterViewCommand(Tool, Data, Editor, MoveTemp(PilotCommand));

    FCommandDesc StopCommand("view.stopPiloting", "Stop Looking Through Camera");
    StopCommand.Category = "Viewport";
    StopCommand.Description = "Stops looking through the piloted camera; it stays where the view left it.";
    StopCommand.RunsWhen = "while the view looks through a camera";
    StopCommand.CanRun = [&Data]()
    {
        return Data.Piloted.IsValid();
    };
    StopCommand.Run = [&Data](const FCommandArguments&)
    {
        LViewportEditsLibrary::StopPiloting(Data);
        return FCommandResult();
    };
    Tool.RegisterCommand(MoveTemp(StopCommand));
}

TResult<FCommandResult> LViewportCommandsLibrary::RunPilot(FViewportData& Data, MEditor& Editor, const FCommandArguments& Arguments)
{
    const FString* const Name = Arguments.FindArgument("entity");
    const TResult<FEntity> Found = Name != nullptr ? LWorldCommandsLibrary::FindEntity(Editor.GetShownWorld(), *Name)
                                                   : TResult<FEntity>(Editor.GetSelection());
    ENGINE_RETURN_IF_ERROR(Found);
    if (!Found->IsValid() || !Found->HasComponent<CCameraComponent>() || !Found->HasComponent<CTransformComponent>())
    {
        return MakeError("Looking through a camera needs an entity with a Camera and a Transform.");
    }
    LViewportEditsLibrary::Pilot(Data, Editor, *Found);
    return FCommandResult(FString::Format("Looking through '{}': moving the view moves it.", Found->GetName()));
}

void LViewportCommandsLibrary::RegisterViewCommand(MEditorTool& Tool, FViewportData& Data, MEditor& Editor, FCommandDesc Command)
{
    const TFunction<TResult<FCommandResult>(const FCommandArguments&)> Run = MoveTemp(Command.Run);
    Command.Run = [&Data, &Editor, Run](const FCommandArguments& Arguments)
    {
        LViewportNavigationLibrary::TakeView(Data, Editor);
        return Run(Arguments);
    };
    Tool.RegisterCommand(MoveTemp(Command));
}

FString LViewportCommandsLibrary::GetViewCommandId(EEditorView View)
{
    return FString::Format("view.{}", FString(MEditorViewCamera::GetName(View)).ToLower());
}
