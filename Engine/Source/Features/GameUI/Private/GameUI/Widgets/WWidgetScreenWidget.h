#pragma once

#include "Core/CoreMinimal.h"
#include "GameUI/Types/GameUITypes.h"

class MUIWidgetRecorder;
class MWidgetScreen;
class WUICanvasWidget;

// Draws a widget screen and, while the UI inspector looks, records it with file lines
class WWidgetScreenWidget final
{
public: // Functions
    WWidgetScreenWidget() = delete;

    /** Draws Screen's shown widgets with Canvas, at Scale points to each unit of its tree */
    static void DrawWidgets(const WUICanvasWidget& Canvas, const MWidgetScreen& Screen, float Scale);

private: // Functions
    /** Draws the widget at Place in Screen's layout */
    static void DrawWidget(const WUICanvasWidget& Canvas, const MWidgetScreen& Screen, int32 Place, float Scale);

    /** Draws how far each list that is higher than its box is scrolled */
    static void DrawScrolls(const WUICanvasWidget& Canvas, const MWidgetScreen& Screen, float Scale);

    /** Records Screen as a widget over Canvas for the UI inspector */
    static int32 RecordScreen(const WUICanvasWidget& Canvas, const MWidgetScreen& Screen, MUIWidgetRecorder& Recorder);

    /** Records the widget at Place inside the record Parent; returns its index in the frame */
    static int32 RecordWidget(const WUICanvasWidget& Canvas, const MWidgetScreen& Screen, int32 Place, int32 Parent, MUIWidgetRecorder& Recorder);
};
