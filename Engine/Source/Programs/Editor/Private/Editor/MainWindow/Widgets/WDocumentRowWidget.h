#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/MainWindow/Types/MainWindowTypes.h"

// The row under the main bar: a tab for each document of the main window, and + to open another scene
class WDocumentRowWidget final
{
public: // Functions
    /** The documents' row of InEditor */
    explicit WDocumentRowWidget(class MEditor& InEditor);

    /** Draws the row and its tab menu, each frame */
    void Draw();

private: // Functions
    /** Draws the tabs, the + after them, and acts on the mouse */
    void DrawTabs(const FDocumentRowView& Row);

    /** The width of Tab: its icon, its name and the room of its close mark */
    [[nodiscard]] static float GetTabWidth(const FDocumentRowTab& Tab);

    /** Draws tab Index from Left, Width wide, and acts on its clicks while the mouse is on it */
    void DrawTab(const class WUICanvasWidget& Canvas, const FDocumentRowView& Row, int32 Index, float Left, float Width, bool bHovered);

    /** Undocks the pressed tab once the mouse drags it down out of the row */
    void FollowDrag(const class WUICanvasWidget& Canvas, const FDocumentRowView& Row);

    /** Draws the menu of the tab that was right-clicked */
    void DrawTabMenu(const FDocumentRowView& Row);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The tab whose menu is open */
    int32 MenuTab = IndexNone;

    /** The row's height, in design pixels */
    static constexpr float RowHeight = 28.0f;

    /** The width of a closable tab's mark, in design pixels */
    static constexpr float ClosePixels = 18.0f;

    /** The width of the + after the tabs, in design pixels */
    static constexpr float PlusPixels = 28.0f;

    /** How far below the row a pressed tab must be dragged to come out, in design pixels */
    static constexpr float PullPixels = 24.0f;
};
