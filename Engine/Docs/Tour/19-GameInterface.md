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

<!-- stop {"id": "hud-read", "file": "Engine/Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp", "from": "TResult<void> MWidgetScreen::Reload()", "to": "Fonts = NewFonts.StealValue();", "mark": ["ParseTree", "ReadStyles", "LoadFonts", "Tree = Parsed.StealValue()"], "checked": "b7fd6a02a1b8"} -->

When it starts, a game loads each of its screens with MWidgetScreen::Load, which runs this function. The file is text: one table for each widget, with its name, its type, the widget it sits in, and its place. Styles with fonts and colors are in a second asset. A wrong key or an unknown parent is an error with the name of the widget.

Everything is read into new objects first, and the screen takes them only at the end. If anything fails before that, the function returns, and the screen is still what it was.

[`Engine/Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp`](../../Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp)

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [RenderFrame](09-OneFrame.md#renderframe)

<!-- stop {"id": "render"} -->

## What the game tells it

<!-- stop {"id": "hud-values", "file": "Projects/Playground/Source/Playground/Private/Playground/Game/Objects/MPlaygroundGame.cpp", "from": "void MPlaygroundGame::OnDrawUI(", "to": null, "mark": ["Bindings.Texts.Add(\"Coins\"", "Bindings.Flags.Add(\"HasHint\"", "Hud->Draw"], "checked": "98ea4aac8e00"} -->

After the world is drawn, the game draws its interface over it. It makes a new list of names and values each frame, and the widgets use the names: the text COINS {Coins} shows the count, and the flag HasHint shows or hides a box. The code does not know where the widgets are, or if they exist, so you can change the HUD without the code. A name in a text that nobody gives a value shows as it is, with its braces.

[`Projects/Playground/Source/Playground/Private/Playground/Game/Objects/MPlaygroundGame.cpp`](../../../Projects/Playground/Source/Playground/Private/Playground/Game/Objects/MPlaygroundGame.cpp)

## One drawing of a screen

<!-- stop {"id": "hud-draw", "file": "Engine/Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp", "from": "void MWidgetScreen::Draw(", "to": null, "mark": ["LWidgetPathsLibrary::AddValues", "Arrange(", "FindButton", "DrawWidgets"], "checked": "1d5207c7ee3a"} -->

A screen does all its work each time it is drawn. It takes the values that widgets read directly from components, such as Health.Current, and the values of the game win over them. Texts are put into the language of the player before their size is measured, because another language needs another width. Then it computes where each widget is.

With the places known, it handles the mouse: moving onto a button focuses it, and a click chooses it. Because this happens before the drawing, the button has its focus colors in the same frame. For keys and gamepads the game calls MoveFocus from its own actions.

[`Engine/Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp`](../../Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp)

## Edited while the game runs

<!-- stop {"id": "hud-refresh", "file": "Engine/Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp", "from": "void MWidgetScreen::Refresh()", "to": null, "mark": ["GetChangedAssets(SeenChanges)", "Reload()", "keeps its last look"], "checked": "3f54b4aa1d0d"} -->

Before it draws, a screen asks the asset registry what changed since it last asked. It keeps one number for this, so the question costs almost nothing, and a menu that was closed for a while does not miss a change.

If its widgets or its styles are in the list, it reads the files again. So you move a widget in the editor, and see it in the game that runs. If the file has a mistake, the screen keeps its last look and the log names the problem.

[`Engine/Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp`](../../Source/Features/GameUI/Private/GameUI/Objects/MWidgetScreen.cpp)

## Layout in one pass

<!-- stop {"id": "hud-layout", "file": "Engine/Source/Features/GameUI/Private/GameUI/Libraries/LWidgetLayoutLibrary.cpp", "from": "TArray<FWidgetRect> LWidgetLayoutLibrary::Arrange(", "to": null, "mark": ["Rects[Node.ParentIndex]", "MeasureText(Rects", "Rect.Position *= Scale"], "checked": "f17b403c20eb"} -->

A widget sits at an anchor of its parent, such as the top right corner, with an offset inward. In the file a parent is always before its children, so one walk through the list is enough: the box of the parent is known when a child asks for it.

The layout uses the units of the screen, which is 720 units high if the file does not say otherwise. Only the last loop turns them into pixels. A widget thus takes the same part of the height of the screen at each resolution.

[`Engine/Source/Features/GameUI/Private/GameUI/Libraries/LWidgetLayoutLibrary.cpp`](../../Source/Features/GameUI/Private/GameUI/Libraries/LWidgetLayoutLibrary.cpp)

## Drawing a widget

<!-- stop {"id": "hud-widget", "file": "Engine/Source/Features/GameUI/Private/GameUI/Widgets/WWidgetScreenWidget.cpp", "from": "void WWidgetScreenWidget::DrawWidget(", "to": null, "mark": ["Canvas.FillRect", "Widget->OnDraw", "DrawText("], "checked": "47838b7efbda"} -->

The widgets that show are drawn in the order of the file, so a later one is on top. Each draws its background, and then what its type asks for. There are few types, and each is only some rectangles, an image or a text. For everything else there is Custom, which calls a class of the game.

[`Engine/Source/Features/GameUI/Private/GameUI/Widgets/WWidgetScreenWidget.cpp`](../../Source/Features/GameUI/Private/GameUI/Widgets/WWidgetScreenWidget.cpp)

## The canvas

<!-- stop {"id": "hud-canvas", "file": "Engine/Source/Engine/UI/Private/UI/Widgets/WUICanvasWidget.cpp", "from": "WUICanvasWidget::WUICanvasWidget(FVector2 InOrigin", "to": null, "mark": ["GetBackgroundDrawList", "WantCaptureMouse", "PushClipRect"], "checked": "c0f962a841c4"} -->

The canvas draws nothing itself. It adds shapes to a list of the Dear ImGui library, and cuts off what is outside its area. In a game this list is behind all panels. The renderer draws this list as triangles at the end of the frame, together with the tools.

The game and the tools share one mouse. Behind the panels, the canvas sees it only when no panel wants it.

[`Engine/Source/Engine/UI/Private/UI/Widgets/WUICanvasWidget.cpp`](../../Source/Engine/UI/Private/UI/Widgets/WUICanvasWidget.cpp)

## [Submitting the frame](09-OneFrame.md#submitting-the-frame)

<!-- stop {"id": "submit"} -->

## A widget of your own

<!-- stop {"id": "hud-own", "file": "Engine/Source/Features/GameUI/Public/GameUI/Widgets/WWidget.h", "from": "class WWidget", "to": null, "mark": ["virtual void OnDraw", "virtual void AddNames"], "checked": "cbe7f8232036"} -->

For a shape that the ready widgets cannot make, such as a dial, derive a class from WWidget in a header and draw in OnDraw. You get the canvas, the box where the layout put you, the values of the game, the localization, which gives words in the language of the player, and the scale: multiply sizes in units of the screen by it.

Variables with MPROPERTY become fields in the widget editor. A class without one needs `MSTRUCT()` before its name. If you read values by name, list the names in AddNames, so that components can fill them too.

[`Engine/Source/Features/GameUI/Public/GameUI/Widgets/WWidget.h`](../../Source/Features/GameUI/Public/GameUI/Widgets/WWidget.h)

## Its name in the file

<!-- stop {"id": "hud-own-type", "file": "Engine/Source/Features/GameUI/Tests/WidgetTests.cpp", "from": "static constexpr FStringView Hud", "to": 17, "mark": ["Class = ", "Types.Register<WTestDialWidget>()", "Range == 45.0f"], "checked": "f4c0096b673b"} -->

This test of the engine uses a widget class WTestDialWidget with one property. After Register, a file can name the class, without the M, and set its properties under Values.

In a game, add `"GameUI"` to the Dependencies of your module, and call `Registries.GetRegistry<MWidgetTypeRegistry>().Register<WSpeedDialWidget>()` with your class in its Register. The widget is then also in the **Add Widget** menu of the editor. [Game UI](../Technical/GameUI.md#make-a-widget-of-your-own) shows each step.

[`Engine/Source/Features/GameUI/Tests/WidgetTests.cpp`](../../Source/Features/GameUI/Tests/WidgetTests.cpp)
