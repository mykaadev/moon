#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "GameUI/Types/GameUITypes.h"
#include "UI/Types/FUIFont.h"
#include "UI/Types/UITypes.h"

class SRenderAssetsSubsystem;
class MUIWidgetRecorder;
class MWidgetScreen;
class WUICanvasWidget;

// Draws a widget screen and, while the UI inspector looks, records it with file lines
class WWidgetScreenWidget final
{
public: // Functions
    WWidgetScreenWidget() = delete;

    /** Draws Screen's shown widgets with Canvas, at Scale pixels to each unit of its tree */
    static void DrawWidgets(const WUICanvasWidget& Canvas, const MWidgetScreen& Screen, const FWidgetBindings& Bindings, float Scale);

private: // Functions
    /** Draws the widget at Index in Screen's tree */
    static void DrawWidget(const WUICanvasWidget& Canvas, const MWidgetScreen& Screen, int32 Index, const FWidgetBindings& Bindings, float Scale);

    /** Records Screen as a widget over Canvas for the UI inspector */
    static int32 RecordScreen(const WUICanvasWidget& Canvas, const MWidgetScreen& Screen, MUIWidgetRecorder& Recorder);

    /** Records the widget at Index inside the record Parent; returns its index in the frame */
    static int32 RecordWidget(const WUICanvasWidget& Canvas, const MWidgetScreen& Screen, int32 Index, int32 Parent, MUIWidgetRecorder& Recorder);

    /** The name of Value in its enum, such as "TopLeft" */
    template <typename EnumType>
    [[nodiscard]] static FStringView GetEnumName(EnumType Value);

    /** Draws the texture Image over Rect tinted by Color */
    static void DrawImage(const WUICanvasWidget& Canvas, SRenderAssetsSubsystem& Assets, FAssetId Image, const FWidgetRect& Rect, FColor Color);

    /** Draws Text in Font, at FontSize pixels and in Color, aligned in Rect */
    static void DrawText(const WUICanvasWidget& Canvas, FUIFont Font, EWidgetAlign Align, const FWidgetRect& Rect, FStringView Text, float FontSize, FColor Color);
};
