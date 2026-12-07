#include "ViewportPanel/Library/FViewportCommands.h"

#include "Application/MApplication.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Components/Data/Components.h"
#include "MEditor.h"
#include "SceneEditing/MSceneDocument.h"
#include "ViewportPanel/Library/FViewBookmarks.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportEdits.h"
#include "ViewportPanel/Library/FViewportMenus.h"
#include "ViewportPanel/Library/FViewportNavigation.h"

// A tool, with its command and key
struct FViewportToolInfo
{
    EViewportTool Tool;
    FStringView Id;
    FStringView Title;
    FStringView Key;
    EUIIcon Icon;
};

// The tools, in the bar's order
static constexpr FViewportToolInfo ViewportTools[] = {
    {EViewportTool::Select, "tool.select", "Select", "Q", EUIIcon::Select},
    {EViewportTool::Move, "tool.move", "Move", "W", EUIIcon::Move},
    {EViewportTool::Rotate, "tool.rotate", "Rotate", "E", EUIIcon::Rotate},
    {EViewportTool::Scale, "tool.scale", "Scale", "R", EUIIcon::Scale},
};

// The commands with one fixed id each
static constexpr FStringView FixedCommands[] = {"view.mode", "view.focus", "view.plane", "view.snapToFloor", "view.cameraFromView",
    "view.space", "view.pilot", "view.stopPiloting", "view.layout"};

void FViewportCommands::Register(FViewportData& Data, MEditor& Editor)
{
    RegisterTools(Data, Editor);
    RegisterLooks(Data, Editor);
    RegisterEdits(Data, Editor);
    RegisterBookmarks(Data, Editor);
    RegisterPiloting(Data, Editor);
    RegisterViews(Data, Editor);
}

void FViewportCommands::Unregister(MEditor& Editor)
{
    MCommands& Commands = Editor.GetCommands();
    for (const FViewportToolInfo& Info : ViewportTools)
    {
        Commands.Unregister(Info.Id);
    }
    for (const FStringView Id : FixedCommands)
    {
        Commands.Unregister(Id);
    }
    for (int32 Slot = 1; Slot <= FViewBookmarks::SlotCount; ++Slot)
    {
        Commands.Unregister(FString::Format("view.bookmark{}", Slot));
        Commands.Unregister(FString::Format("view.goToBookmark{}", Slot));
    }
    for (const EEditorView View : MEditorViewCamera::Views)
    {
        Commands.Unregister(GetViewCommandId(View));
    }
}

TArray<FViewportToolView> FViewportCommands::GetTools(const FViewportData& Data)
{
    TArray<FViewportToolView> Tools;
    for (const FViewportToolInfo& Info : ViewportTools)
    {
        Tools.Add({.Tool = Info.Tool, .Icon = Info.Icon, .bChosen = Data.Tool == Info.Tool, .Tooltip = FString::Format("{} ({})", Info.Title, Info.Key)});
    }
    return Tools;
}

TResult<FCommandResult> FViewportCommands::SetBookmark(FViewportData& Data, MEditor& Editor, int32 Slot)
{
    const MSceneDocument& Document = Editor.GetActiveFile();
    if (Document.IsUntitled())
    {
        return MakeError("Save the scene first: bookmarks are kept by its name.");
    }
    Editor.GetApplication().SetUserSetting("editor.ViewBookmarks", FViewBookmarks::Set(Data.BookmarkSetting.Get(), Document.GetReference(), Slot, Data.View.GetFinalPose()));
    return FCommandResult{.Message = FString::Format("Bookmark {} keeps this view of {}.", Slot, Document.GetName())};
}

void FViewportCommands::RegisterTools(FViewportData& Data, MEditor& Editor)
{
    for (const FViewportToolInfo& Info : ViewportTools)
    {
        const EViewportTool ToolToSet = Info.Tool;
        Editor.GetCommands().Register({
            .Id = FString(Info.Id),
            .Title = FString::Format("{} Tool", Info.Title),
            .Category = "Viewport",
            .Description = FString::Format("Chooses the {} tool of the viewport.", Info.Title),
            .Shortcut = FString(Info.Key),
            .Run = [&Data, ToolToSet](const MCommandArguments&) -> TResult<FCommandResult>
        {
            FViewport::SetTool(Data, ToolToSet);
            return FCommandResult{};
        },
        });
    }
}

void FViewportCommands::RegisterLooks(FViewportData& Data, MEditor& Editor)
{
    Editor.GetCommands().Register({
        .Id = "view.mode",
        .Title = "View Mode",
        .Category = "Viewport",
        .Description = "Chooses how every view draws the scene: any view mode of the Show menu, such as lit, unlit or wireframe.",
        .Inputs = {{.Name = "mode", .Type = "lit | unlit | wireframe | ...", .bRequired = true}},
        .Run = [&Editor](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        if (!FViewportMenus::SetMode(Editor, *Arguments.Find("mode")))
        {
            return MakeError("There is no view mode '{}': the Show menu lists them.", *Arguments.Find("mode"));
        }
        return FCommandResult{};
    },
    });
    RegisterViewCommand(Data, Editor, {
                                          .Id = "view.focus",
                                          .Title = "Focus on Selection",
                                          .Category = "Viewport",
                                          .Description = "Moves the view smoothly until the selected entities fill it.",
                                          .Shortcut = "F",
                                          .CanRun = [&Editor]()
    { return Editor.GetSelection().IsValid() && Editor.GetSelection().Has<FTransformComponent>(); },
                                          .Run = [&Data, &Editor](const MCommandArguments&) -> TResult<FCommandResult>
    {
        FViewportNavigation::FocusSelection(Data, Editor);
        return FCommandResult{};
    },
                                      });
    RegisterViewCommand(Data, Editor, {
                                          .Id = "view.plane",
                                          .Title = "2D Plane View",
                                          .Category = "Viewport",
                                          .Description = "Looks at the scene's 2D plane without perspective: from the top for a top-down scene, from the front for a side view.",
                                          .Run = [&Data, &Editor](const MCommandArguments&) -> TResult<FCommandResult>
    {
        FViewportNavigation::SetPlaneView(Data, Editor);
        return FCommandResult{};
    },
                                      });
}

void FViewportCommands::RegisterViews(FViewportData& Data, MEditor& Editor)
{
    for (const EEditorView ViewToSet : MEditorViewCamera::Views)
    {
        const FString Name = FString(MEditorViewCamera::GetName(ViewToSet)).ToLower();
        RegisterViewCommand(Data, Editor, {
                                              .Id = GetViewCommandId(ViewToSet),
                                              .Title = FString::Format("{} View", MEditorViewCamera::GetName(ViewToSet)),
                                              .Category = "Viewport",
                                              .Description = ViewToSet == EEditorView::Perspective ? FString("Looks at the scene in perspective: the right button looks and flies, Alt and the left button orbit.") : FString::Format("Looks at the scene from the {}, without perspective.", Name),
                                              .Shortcut = FString(MEditorViewCamera::GetShortcut(ViewToSet)),
                                              .Run = [&Data, ViewToSet](const MCommandArguments&) -> TResult<FCommandResult>
        {
            Data.View.SwitchView(ViewToSet, Data.PictureSize);
            return FCommandResult{};
        },
                                          });
    }
}

void FViewportCommands::RegisterBookmarks(FViewportData& Data, MEditor& Editor)
{
    RegisterViewCommand(Data, Editor, {
                                          .Id = "view.layout",
                                          .Title = "Viewport Layout",
                                          .Category = "Viewport",
                                          .Description = "Shows one, two or four panes, each with a view of its own; the pane last clicked takes the keys and commands.",
                                          .Inputs = {{.Name = "panes", .Type = "1, 2 or 4", .bRequired = true}},
                                          .Run = [&Data, &Editor](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const FString& Panes = *Arguments.Find("panes");
        if (Panes != "1" && Panes != "2" && Panes != "4")
        {
            return MakeError("The viewport shows 1, 2 or 4 panes, not '{}'.", Panes);
        }
        FViewport::SetLayout(Data, Editor, FViewport::ReadLayout(Panes));
        return FCommandResult{};
    },
                                      });
    for (int32 Slot = 1; Slot <= FViewBookmarks::SlotCount; ++Slot)
    {
        RegisterViewCommand(Data, Editor, {
                                              .Id = FString::Format("view.bookmark{}", Slot),
                                              .Title = FString::Format("Set Bookmark {}", Slot),
                                              .Category = "Bookmarks",
                                              .Description = FString::Format("Keeps the view in bookmark {} of the open scene, for this user.", Slot),
                                              .Shortcut = FString::Format("Ctrl Shift {}", Slot),
                                              .Run = [&Data, &Editor, Slot](const MCommandArguments&)
        {
            return SetBookmark(Data, Editor, Slot);
        },
                                          });
        RegisterViewCommand(Data, Editor, {
                                              .Id = FString::Format("view.goToBookmark{}", Slot),
                                              .Title = FString::Format("Go to Bookmark {}", Slot),
                                              .Category = "Bookmarks",
                                              .Description = FString::Format("Moves the view to bookmark {} of the open scene.", Slot),
                                              .Shortcut = FString::Format("Shift {}", Slot),
                                              .Run = [&Data, &Editor, Slot](const MCommandArguments&)
        {
            TResult<FCommandResult> Result = FViewportNavigation::GoToBookmark(Data, Editor, Slot);
            if (!Result.IsError())
            {
                FViewportEdits::StopPiloting(Data);
            }
            return Result;
        },
                                          });
    }
}

void FViewportCommands::RegisterEdits(FViewportData& Data, MEditor& Editor)
{
    Editor.GetCommands().Register({
        .Id = "view.snapToFloor",
        .Title = "Snap to Floor",
        .Category = "Viewport",
        .Description = "Moves each selected entity up or down until it rests on the mesh under it, or on the ground.",
        .Shortcut = "End",
        .CanRun = [&Editor]()
    { return !Editor.IsPlaying() && Editor.GetSelection().IsValid() && Editor.GetSelection().Has<FTransformComponent>(); },
        .Run = [&Editor](const MCommandArguments&)
    {
        return FViewportEdits::SnapToFloor(Editor);
    },
    });
    RegisterViewCommand(Data, Editor, {
                                          .Id = "view.cameraFromView",
                                          .Title = "Camera from View",
                                          .Category = "Viewport",
                                          .Description = "Adds a camera entity that sees what the view sees, with the same lens, and selects it.",
                                          .CanRun = [&Editor]()
    { return !Editor.IsPlaying(); },
                                          .Run = [&Data, &Editor](const MCommandArguments&)
    {
        return FViewportEdits::CreateCameraFromView(Data, Editor);
    },
                                      });
    Editor.GetCommands().Register({
        .Id = "view.space",
        .Title = "Toggle Gizmo Space",
        .Category = "Viewport",
        .Description = "Switches the gizmo's handles between the world's axes and the selection's own.",
        .Run = [&Data](const MCommandArguments&) -> TResult<FCommandResult>
    {
        FViewport::ToggleSpace(Data);
        return FCommandResult{.Message = FViewport::IsLocalSpace(Data) ? FString("The gizmo follows the selection's own axes.") : FString("The gizmo follows the world's axes.")};
    },
    });
}

void FViewportCommands::RegisterPiloting(FViewportData& Data, MEditor& Editor)
{
    RegisterViewCommand(Data, Editor, {
                                          .Id = "view.pilot",
                                          .Title = "Pilot Camera",
                                          .Category = "Viewport",
                                          .Description = "Looks through a camera entity: the view takes its place and lens, and moving or zooming the view moves the camera, one undo step per move.",
                                          .Inputs = {{.Name = "entity", .Type = "entity", .Description = "The camera; left out, the selection"}},
                                          .CanRun = [&Editor]()
    { return !Editor.IsPlaying(); },
                                          .Run = [&Data, &Editor](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const FString* const Name = Arguments.Find("entity");
        const TResult<MEntity> Found = Name != nullptr ? FWorldCommands::FindEntity(Editor.GetShownWorld(), *Name) : TResult<MEntity>(Editor.GetSelection());
        if (Found.IsError())
        {
            return Found.GetError();
        }
        if (!Found->IsValid() || !Found->Has<FCameraComponent>() || !Found->Has<FTransformComponent>())
        {
            return MakeError("Piloting needs an entity with a Camera and a Transform.");
        }
        FViewportEdits::Pilot(Data, Editor, *Found);
        return FCommandResult{.Message = FString::Format("Piloting '{}': moving the view moves it.", Found->GetName())};
    },
                                      });
    Editor.GetCommands().Register({
        .Id = "view.stopPiloting",
        .Title = "Stop Piloting",
        .Category = "Viewport",
        .Description = "Stops looking through the piloted camera; it stays where the view left it.",
        .CanRun = [&Data]()
    { return Data.Piloted.IsValid(); },
        .Run = [&Data](const MCommandArguments&) -> TResult<FCommandResult>
    {
        FViewportEdits::StopPiloting(Data);
        return FCommandResult{};
    },
    });
}

void FViewportCommands::RegisterViewCommand(FViewportData& Data, MEditor& Editor, FCommandDesc Command)
{
    const TFunction<TResult<FCommandResult>(const MCommandArguments&)> Run = MoveTemp(Command.Run);
    Command.Run = [&Data, &Editor, Run](const MCommandArguments& Arguments)
    {
        FViewportNavigation::TakeView(Data, Editor);
        return Run(Arguments);
    };
    Editor.GetCommands().Register(MoveTemp(Command));
}

FString FViewportCommands::GetViewCommandId(EEditorView View)
{
    return FString::Format("view.{}", FString(MEditorViewCamera::GetName(View)).ToLower());
}
