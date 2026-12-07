#pragma once

#include "CoreMinimal.h"
#include "Math/FCurve.h"
#include "UI/Library/FUICurveGraph.h"

class SUICanvas;

// What the curve editor remembers between frames
struct FUICurveEditorState final
{
    /** The key being dragged, or -1 */
    int32 Dragged = -1;

    /** The key whose numbers and menu are shown, or -1 */
    int32 Chosen = -1;

    /** The range shown, held still while a key is dragged */
    FUICurveRange Range;

    /** The offset from the mouse to the dragged key, so the key moves as much as the mouse does */
    FVector2 Grab = FVector2::Zero();
};

// The curve field's parts: the preview box and the editor that opens from it. The editor keeps
// its range in the UI's state while a key is dragged, so the key stays under the mouse
class SUICurveEditor final
{
public: // Functions
    SUICurveEditor() = delete;

    /** Draws the curve across a graph of Size whose corner is at Origin of the canvas, as a line of short pieces */
    static void DrawCurve(const SUICanvas& Canvas, const FCurve& Curve, const FUICurveRange& Range, FVector2 Origin, FVector2 Size, FColor Color, float Thickness);

    /** Draws the field, a small box with the curve, and opens the editor EditorId when it is clicked */
    static void DrawPreview(FStringView Id, const FCurve& Value, float Width, FStringView EditorId);

    /** The editor's state from the UI's storage, with the range fitted to Value unless a key is being dragged */
    [[nodiscard]] static FUICurveEditorState LoadState(const FCurve& Value);

    /** Keeps State in the UI's storage for the next frame */
    static void SaveState(const FUICurveEditorState& State);

    /** Draws the graph's grid, the numbers at its edges, the curve and its keys, with the key under the mouse (Hovered) larger */
    static void DrawGraph(const SUICanvas& Graph, const FCurve& Value, const FUICurveEditorState& State, int32 Hovered);

    /** Does what the mouse does in the graph: a press picks a key and starts its drag, a drag moves it, a double-click on empty space adds a key, and a right-click opens a key's menu. Returns true when Value changed */
    [[nodiscard]] static bool UseGraphMouse(const SUICanvas& Graph, FCurve& Value, FUICurveEditorState& State, int32 Hovered);

    /** Draws the chosen key's menu while it is open: its mode, Smooth and Delete. Returns true when Value changed */
    [[nodiscard]] static bool DrawKeyMenu(FCurve& Value, FUICurveEditorState& State);

    /** Draws the chosen key's time and value, to type exact numbers. Returns true when Value changed */
    [[nodiscard]] static bool DrawKeyNumbers(FCurve& Value, FUICurveEditorState& State);

    /** Draws Label and a field that drags Number. Returns true when it changed */
    [[nodiscard]] static bool DrawNumber(FStringView Label, float& Number);

    /** Draws the buttons that turn Value into a common shape over its times and values. Returns true when Value changed */
    [[nodiscard]] static bool DrawShapes(FCurve& Value);
};
