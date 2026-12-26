#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FCurve.h"
#include "UI/Libraries/LUICurveGraphLibrary.h"

class WUICanvasWidget;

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

// The curve field's preview box and editor
class WUICurveEditorWidget final
{
public: // Functions
    WUICurveEditorWidget() = delete;

    /** Draws the curve across a graph of Size at Origin, as a line of short pieces */
    static void DrawCurve(const WUICanvasWidget& Canvas, const FCurve& Curve, const FUICurveRange& Range, FVector2 Origin, FVector2 Size, FColor Color, float Thickness);

    /** Draws the field, a small box with the curve, and opens the editor EditorId when it is clicked */
    static void DrawPreview(FStringView Id, const FCurve& Value, float Width, FStringView EditorId);

    /** The editor's state from the UI's storage, with the range fitted to Value */
    [[nodiscard]] static FUICurveEditorState LoadState(const FCurve& Value);

    /** Keeps State in the UI's storage for the next frame */
    static void SaveState(const FUICurveEditorState& State);

    /** Draws the graph grid, edge numbers, curve and keys, with the Hovered key larger */
    static void DrawGraph(const WUICanvasWidget& Graph, const FCurve& Value, const FUICurveEditorState& State, int32 Hovered);

    /** Handles graph mouse input; true when Value changed */
    [[nodiscard]] static bool UseGraphMouse(const WUICanvasWidget& Graph, FCurve& Value, FUICurveEditorState& State, int32 Hovered);

    /** Draws the chosen key's menu while it is open; true when Value changed */
    [[nodiscard]] static bool DrawKeyMenu(FCurve& Value, FUICurveEditorState& State);

    /** Draws the chosen key's time and value, to type exact numbers. Returns true when Value changed */
    [[nodiscard]] static bool DrawKeyNumbers(FCurve& Value, FUICurveEditorState& State);

    /** Draws Label and a field that drags Number. Returns true when it changed */
    [[nodiscard]] static bool DrawNumber(FStringView Label, float& Number);

    /** Draws buttons that set Value to a common shape; true when Value changed */
    [[nodiscard]] static bool DrawShapes(FCurve& Value);
};
