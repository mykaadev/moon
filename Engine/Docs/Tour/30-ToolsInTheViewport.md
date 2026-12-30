# Tools in the viewport

<!-- route {"id": "viewtool", "family": "editor"} -->

*From the mouse to a moved entity.*

The viewport has one mouse, and many things want it: the camera, the gizmo, the selection, brushes. Each frame one of them gets it. A drag of the gizmo is computed from its start and not from the last frame, so it stays exact, can be taken back at any time, and is one step to undo.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## [RunEditorShell](03-Modules.md#runeditorshell)

<!-- stop {"id": "run-ed"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [UpdateFrame](07-TheEditor.md#updateframe)

<!-- stop {"id": "update"} -->

## [MEditor::OnUpdate](07-TheEditor.md#meditoronupdate)

<!-- stop {"id": "ed-update"} -->

## [Drawing the panels](07-TheEditor.md#drawing-the-panels)

<!-- stop {"id": "draw-panels"} -->

## One mouse for everyone

<!-- stop {"id": "viewtool-share", "file": "Engine/Source/Programs/Editor/Private/Editor/ViewportPanel/Widgets/WViewportPanelWidget.cpp", "from": "bool WViewportPanelWidget::ShareMouseWithTools(", "to": null, "mark": ["const bool bFree", "View.FindHit = [", "Tool->HandleViewInput(View)", "View.bOver = false;"], "checked": "c03cb8c4bc7d"} -->

Each frame, every tool of the editor gets the mouse as a line into the scene. A tool that uses it returns true. The tools after it then see a mouse that is elsewhere, and the gizmo and the selection do not see the left button.

So no tool needs a list of the others: to it, a mouse that is taken is a mouse that is not there. The same holds while a handle is held or the view moves. Then bFree is false, and no tool sees the mouse over the picture. A drag that a tool began gets the mouse first, and the tools are not asked until it ends.

FindHit is a function and not a value. To search the whole scene for what is under the mouse takes time, so only a tool that needs the answer pays for it.

[`Engine/Source/Programs/Editor/Private/Editor/ViewportPanel/Widgets/WViewportPanelWidget.cpp`](../../Source/Programs/Editor/Private/Editor/ViewportPanel/Widgets/WViewportPanelWidget.cpp)

## Which handle is under the mouse

<!-- stop {"id": "viewtool-hover", "file": "Engine/Source/Programs/Editor/Private/Editor/ViewportPanel/Libraries/LViewportEditsLibrary.cpp", "from": "void LViewportEditsLibrary::HoverGizmo(", "to": null, "mark": ["LViewportGizmoLibrary::BuildShapes(", "LViewportGizmoLibrary::HitTest(", "Drag.Entities = {", "GetSelectionRoots(Editor)"], "checked": "c77eb6295ced"} -->

The gizmo is a list of flat shapes on the picture. The same function makes the shapes that are drawn and the shapes that are tested here, so what lights up is what you see.

A click on a handle starts a drag. The drag keeps where the mouse was, the axes of the gizmo, and the transform of each entity as it was. A selected entity whose parent is selected too is left out. It moves with its parent, and would move twice.

[`Engine/Source/Programs/Editor/Private/Editor/ViewportPanel/Libraries/LViewportEditsLibrary.cpp`](../../Source/Programs/Editor/Private/Editor/ViewportPanel/Libraries/LViewportEditsLibrary.cpp)

## From pixels to an axis

<!-- stop {"id": "viewtool-axis", "file": "Engine/Source/Programs/Editor/Private/Editor/ViewportPanel/Libraries/LViewportGizmoLibrary.cpp", "from": "float LViewportGizmoLibrary::GetAxisDistance(", "to": null, "mark": ["GetRay(Camera, PictureSize, Pixel)", "Denominator < 1.0e-6f", "return E + B * S;"], "checked": "a68d1f547258"} -->

The mouse moves on a flat picture, but the arrow points into a 3D scene. The pixel is a line into the scene, and the axis is a line too. The point of the axis nearest to the line of the mouse is the place that you point at. A move is the difference between this place now and at the start of the drag, so the entity does not jump to the mouse.

If you look along the axis, the two lines are almost parallel, and there is no useful nearest point. The function then answers without the division, which would give a huge number.

[`Engine/Source/Programs/Editor/Private/Editor/ViewportPanel/Libraries/LViewportGizmoLibrary.cpp`](../../Source/Programs/Editor/Private/Editor/ViewportPanel/Libraries/LViewportGizmoLibrary.cpp)

## A drag

<!-- stop {"id": "viewtool-drag", "file": "Engine/Source/Programs/Editor/Private/Editor/ViewportPanel/Libraries/LViewportEditsLibrary.cpp", "from": "    // The first move opens the undo step, while the transform is still as it was", "to": null, "mark": ["BeginEdit(Editor,", "GetDragScale(Data, Mouse)", "GetDragMove(Data, Mouse)", "MoveOthers(Drag, World"], "checked": "a3ea2ac5665f"} -->

Until the mouse moves by a pixel, this is only a click. The first move opens the undo step, before the entity changes. During play there is no undo step, because the world of the game goes away when play stops.

Each frame computes the new place from the place at the start and the whole way of the mouse. It never adds a small step to the last result, so rounding errors cannot add up.

[`Engine/Source/Programs/Editor/Private/Editor/ViewportPanel/Libraries/LViewportEditsLibrary.cpp`](../../Source/Programs/Editor/Private/Editor/ViewportPanel/Libraries/LViewportEditsLibrary.cpp)

## Esc takes it back

<!-- stop {"id": "viewtool-cancel", "file": "Engine/Source/Programs/Editor/Private/Editor/ViewportPanel/Libraries/LViewportEditsLibrary.cpp", "from": "void LViewportEditsLibrary::CancelDrag(", "to": null, "mark": ["Transform.Local = Dragged.StartLocal;", "EndDrag(Data, Editor);"], "checked": "5d907bf8f37b"} -->

The drag kept the transforms from its start, so it only has to write them back. The undo step then closes with nothing changed, and the history drops it.

[`Engine/Source/Programs/Editor/Private/Editor/ViewportPanel/Libraries/LViewportEditsLibrary.cpp`](../../Source/Programs/Editor/Private/Editor/ViewportPanel/Libraries/LViewportEditsLibrary.cpp)

## [Ending an undo step](13-Undo.md#ending-an-undo-step)

<!-- stop {"id": "end-edit"} -->

## Changing the mode

<!-- stop {"id": "viewtool-mode", "file": "Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorModes.cpp", "from": "void MEditor::SetMode(", "to": null, "mark": ["SetOpen(Before->Panel, false)", "ViewTool = FName();", "UI.FocusPanel(Next->Panel);"], "checked": "a0da373ef11c"} -->

The gizmo needs no panel. A brush does, for its size and its strength, and it should not stay on when you go on to something else. So the brushes of a terrain and the tools of Blockout are modes. SetMode ends the old mode and closes its panel, begins the new one and opens its panel, and takes the viewport from the tool that had it.

The editor has no list of its own modes. All of them come from the registry, also those that a module of a game adds.

[`Engine/Source/Programs/Editor/Private/Editor/Objects/MEditorModes.cpp`](../../Source/Programs/Editor/Private/Editor/Objects/MEditorModes.cpp)

## Taking the viewport

<!-- stop {"id": "viewtool-take", "file": "Engine/Source/Editor/BlockoutEditor/Private/BlockoutEditor/BlockoutPanel/Modes/MBlockoutMode.cpp", "from": "void MBlockoutMode::Update()", "to": null, "mark": ["Editor.GetViewTool().IsEmpty()", "Editor.SetViewTool(MBlockoutTool::ToolId);", "Editor.SetViewTool(FName());"], "checked": "9c2fb057c01f"} -->

The mouse is shared anew in each frame. That is not enough for a tool that stays in use: where it finds nothing under the mouse, the gizmo would come back. So one tool at a time can take the whole viewport, and until it gives it back, the gizmo is off.

Blockout takes it when it is free and you make a shape or work on faces. For whole objects it gives it back, because to move them is what the gizmo is for.

[`Engine/Source/Editor/BlockoutEditor/Private/BlockoutEditor/BlockoutPanel/Modes/MBlockoutMode.cpp`](../../Source/Editor/BlockoutEditor/Private/BlockoutEditor/BlockoutPanel/Modes/MBlockoutMode.cpp)

## A tool of your own

<!-- stop {"id": "viewtool-own", "file": "Engine/Source/Editor/BlockoutEditor/Private/BlockoutEditor/BlockoutPanel/Modes/MBlockoutMode.cpp", "from": "bool MBlockoutMode::HandleViewInput(", "to": null, "mark": ["Editor.GetViewTool() != MBlockoutTool::ToolId", "LUILibrary::HoldShortcut(\"Del\");", "LBlockoutEditsLibrary::HandleInput("], "checked": "f4847fef79a7"} -->

This is where Blockout gets the mouse. It is a mode, so it derives from MEditorMode, and its tool gives it in GetMode. A tool that works without a mode derives from MEditorTool, which has the same functions. Take the viewport with SetViewTool as on the stop before, and override HandleViewInput. Return false as soon as your tool is not the one in use, and true only while it works with the mouse. To move something, give BeginDrag of the editor a class of your own that derives from MViewDrag: the editor then makes the undo step, and `Esc` takes the drag back.

bPressed is true in the frame in which the button goes down, and bHeld for as long as it is held. Override AddViewShapes to draw into the scene, such as the ring of a brush. If your tool uses a key that is also a shortcut, hold it, as this one does with `Del`. [Editor](../Technical/Editor.md#add-a-panel) shows how to register the tool, and lists what it can override.

[`Engine/Source/Editor/BlockoutEditor/Private/BlockoutEditor/BlockoutPanel/Modes/MBlockoutMode.cpp`](../../Source/Editor/BlockoutEditor/Private/BlockoutEditor/BlockoutPanel/Modes/MBlockoutMode.cpp)

## [Undo for your own edit](13-Undo.md#undo-for-your-own-edit)

<!-- stop {"id": "undo-own"} -->

## [Your own mode](07-TheEditor.md#your-own-mode)

<!-- stop {"id": "editor-own"} -->
