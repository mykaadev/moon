# The game's interface

<!-- route {"id": "hud", "family": "game"} -->

*From a file of widgets to the pixels of a HUD.*

A screen of the game, such as a HUD or a menu, is an asset. The game gives it named values each frame, and the screen lays itself out and draws.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [StartRun](02-Startup.md#startrun)

<!-- stop {"id": "start-run"} -->

## Reading the file

<!-- stop {"id": "hud-read", "file": "Engine/Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp", "from": "TResult<void> MWidgetScreen::Reload()", "to": "Fonts = NewFonts.StealValue();", "mark": ["ParseTree", "ReadStyles", "LoadFonts", "Tree = Parsed.StealValue()"], "checked": "f35f216e2765"} -->

When it starts, a game loads each of its screens with MWidgetScreen::Load, which runs this function. The file is text: one table for each widget, with its name, what it shows, the widget it sits in, and its place. Styles with fonts and colors are in a second asset. A wrong key or an unknown parent is an error with the name of the widget.

Everything is read into new objects first, and the screen takes them only at the end. If anything fails before that, the function returns, and the screen is still what it was.

[`Engine/Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp`](../../Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp)

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [RenderFrame](09-OneFrame.md#renderframe)

<!-- stop {"id": "render"} -->

## What the game tells it

<!-- stop {"id": "hud-values", "file": "Projects/Playground/Source/Playground/Private/Playground/Game/Objects/MPlaygroundGame.cpp", "from": "void MPlaygroundGame::OnDrawUI(", "to": null, "mark": ["Bindings.Texts.Add(\"Coins\"", "Bindings.Flags.Add(\"HasHint\"", "Hud->Draw"], "checked": "c6a5e81351c9"} -->

After the world is drawn, the game draws its interface over it. It makes a new list of names and values each frame, and the widgets use the names: the text COINS {Coins} shows the count, and the flag HasHint shows or hides a box. The code does not know where the widgets are, or if they exist, so you can change the HUD without the code. A name in a text that nobody gives a value shows as it is, with its braces.

[`Projects/Playground/Source/Playground/Private/Playground/Game/Objects/MPlaygroundGame.cpp`](../../../Projects/Playground/Source/Playground/Private/Playground/Game/Objects/MPlaygroundGame.cpp)

## One drawing of a screen

<!-- stop {"id": "hud-draw", "file": "Engine/Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp", "from": "void MWidgetScreen::Draw(", "to": null, "mark": ["LWidgetPathsLibrary::AddValues", "Arrange(", "FindButtonAt", "DrawWidgets"], "checked": "e2e9a3b74d57"} -->

A screen does all its work each time it is drawn. It takes the values that widgets read directly from components, such as Health.Current; where the game gives the same name, that value counts. Texts are put into the language of the player before their size is measured, because another language needs another width. Then it computes where each widget is.

With the places known, it offers itself to the input for the next presses. A mouse button or a finger that goes down on a button is then for the screen and not for the game, and it is a click when it goes up on the same button. Moving the mouse onto a button focuses it. Because this happens before the drawing, the button has its focus colors in the same frame. For keys and gamepads the game calls MoveFocus from its own actions.

[`Engine/Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp`](../../Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp)

## Edited while the game runs

<!-- stop {"id": "hud-refresh", "file": "Engine/Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp", "from": "void MWidgetScreen::Refresh()", "to": null, "mark": ["GetChangedAssets(SeenChanges)", "Reload()", "keeps its last look"], "checked": "89cd25c7d669"} -->

Before it draws, a screen asks the asset registry what changed since it last asked. It keeps one number for this, so the question costs almost nothing, and a menu that was closed for a while does not miss a change.

If its widgets or its styles are in the list, it reads the files again. So you move a widget in the editor, and see it in the game that runs. If the file has a mistake, the screen keeps its last look and the log names the problem.

[`Engine/Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp`](../../Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp)

## Layout in one pass

<!-- stop {"id": "hud-layout", "file": "Engine/Source/Features/GameUI/Private/GameUI/Objects/MWidgetLayout.cpp", "from": "int32 MWidgetLayout::PlaceNode(", "to": null, "mark": ["Read.FindPoint", "Input.Words.Fill", "What->Measure", "LWidgetLayoutLibrary::Place("], "checked": "2fc01b31c274"} -->

A widget sits at an anchor of its parent, such as the top right corner, with an offset inward. In the tree a parent is always right before its children, so one walk is enough: the box around a widget is known when the walk gets to it.

Words are filled with their values here, because a text without a size takes the size of its words. The layout uses the units of the screen, which is 720 units high if the file does not say otherwise, and turns them into pixels at the end. A widget thus takes the same part of the height of the screen at each resolution. If the file gives a width too, a narrow picture, such as an upright phone, makes everything smaller. The box of the screen itself is the part that no notch covers.

[`Engine/Source/Features/GameUI/Private/GameUI/Objects/MWidgetLayout.cpp`](../../Source/Features/GameUI/Private/GameUI/Objects/MWidgetLayout.cpp)

## A list

<!-- stop {"id": "hud-list", "file": "Engine/Source/Features/GameUI/Private/GameUI/Types/GameWidgets.cpp", "from": "void FListContent::PlaceInside(", "to": null, "mark": ["Values.FindList(Items)", "Slot.Box.Position +=", "Slot.Values = "], "checked": "f8728d74f9e6"} -->

Each type of widget decides where the widgets inside it go. A panel gives them its own box, one time. A list gives one box for each item, and the layout places the same widgets again in each of them.

A box can also bring values. The widgets in it read those of the item first, and then the ones around the list. So {Name} is another word in each item, and the widgets do not know that they are in a list.

[`Engine/Source/Features/GameUI/Private/GameUI/Types/GameWidgets.cpp`](../../Source/Features/GameUI/Private/GameUI/Types/GameWidgets.cpp)

## Drawing a widget

<!-- stop {"id": "hud-widget", "file": "Engine/Source/Features/GameUI/Private/GameUI/Widgets/WWidgetScreenWidget.cpp", "from": "void WWidgetScreenWidget::DrawWidget(", "to": null, "mark": ["Canvas.FillRect", "Node.What.Get()->Draw"], "checked": "11b706fc1ca2"} -->

The widgets that show are drawn in the order of the tree, so a later one is on top. The screen draws the background of the style, and then the widget draws itself. It gets all that it needs in one struct: the canvas, its box, its words, its style and its values. The screen does not know the types, so a type of your game works in the same way as those of the engine.

[`Engine/Source/Features/GameUI/Private/GameUI/Widgets/WWidgetScreenWidget.cpp`](../../Source/Features/GameUI/Private/GameUI/Widgets/WWidgetScreenWidget.cpp)

## The canvas

<!-- stop {"id": "hud-canvas", "file": "Engine/Source/Engine/UI/Private/UI/Widgets/WUICanvasWidget.cpp", "from": "WUICanvasWidget::WUICanvasWidget(FVector2 InOrigin", "to": null, "mark": ["GetBackgroundDrawList", "WantCaptureMouse", "PushClipRect"], "checked": "29b4c347b9fc"} -->

The canvas draws nothing itself. It adds shapes to a list of the Dear ImGui library, and cuts off what is outside its area. In a game this list is behind all panels. The renderer draws this list as triangles at the end of the frame, together with the tools.

The game and the tools share one mouse. Behind the panels, the canvas sees it only when no panel wants it.

[`Engine/Source/Engine/UI/Private/UI/Widgets/WUICanvasWidget.cpp`](../../Source/Engine/UI/Private/UI/Widgets/WUICanvasWidget.cpp)

## [Submitting the frame](09-OneFrame.md#submitting-the-frame)

<!-- stop {"id": "submit"} -->

## A widget of your own

<!-- stop {"id": "hud-own", "file": "Engine/Source/Features/GameUI/Public/GameUI/Types/FWidgetContent.h", "from": "struct MSTRUCT(Kind, DisplayName(\"Widget\")) FWidgetContent", "to": null, "mark": ["virtual void Draw", "virtual void AddNames", "virtual void PlaceInside"], "checked": "3ef668cec35d"} -->

For a shape that the ready widgets cannot make, such as a dial, derive a struct from FWidgetContent in a header and draw in Draw. FWidgetContent is a kind: the build finds each struct that derives from it, so nothing has to be registered. Each function has a simple answer already, so you override only the ones that you need.

Variables with MPROPERTY become fields in the widget editor. If you read values by name, list the names in AddNames, so that components can fill them too.

[`Engine/Source/Features/GameUI/Public/GameUI/Types/FWidgetContent.h`](../../Source/Features/GameUI/Public/GameUI/Types/FWidgetContent.h)

## Its name in the file

<!-- stop {"id": "hud-own-type", "file": "Engine/Source/Features/GameUI/Tests/WidgetTests.cpp", "from": "static constexpr FStringView Hud", "to": 17, "mark": ["TestDialContent", "Range == 45.0f"], "checked": "3988e9f404ae"} -->

This test of the engine uses a widget FTestDialContent with one property. A file names the type without the F, and sets its properties beside the name. A test has to add its types itself; in a game the build does it.

Add `"GameUI"` to the Dependencies of your module to use FWidgetContent. Your widget is then also in the **Add Widget** menu of the editor. [Game UI](../Technical/GameUI.md#make-a-widget-of-your-own) shows each step.

[`Engine/Source/Features/GameUI/Tests/WidgetTests.cpp`](../../Source/Features/GameUI/Tests/WidgetTests.cpp)
