#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "GameUI/GameUITypes.h"
#include "UI/Data/FUIFont.h"
#include "UI/UITypes.h"

class MRenderAssets;
class MUIWidgetRecorder;
class MWidgetScreen;
class SUICanvas;

// Draws a widget screen and, while the UI inspector looks, records it with file lines
class SWidgetScreen final
{
public: // Functions
    SWidgetScreen() = delete;

    /** Draws Screen's shown widgets with Canvas, at Scale pixels to each unit of its tree */
    static void DrawWidgets(const SUICanvas& Canvas, const MWidgetScreen& Screen, const FWidgetBindings& Bindings, float Scale);

private: // Functions
    /** Draws the widget at Index in Screen's tree */
    static void DrawWidget(const SUICanvas& Canvas, const MWidgetScreen& Screen, int32 Index, const FWidgetBindings& Bindings, float Scale);

    /** Records Screen as a widget over Canvas for the UI inspector */
    static int32 RecordScreen(const SUICanvas& Canvas, const MWidgetScreen& Screen, MUIWidgetRecorder& Recorder);

    /** Records the widget at Index inside the record Parent; returns its index in the frame */
    static int32 RecordWidget(const SUICanvas& Canvas, const MWidgetScreen& Screen, int32 Index, int32 Parent, MUIWidgetRecorder& Recorder);

    /** The name of Value in its enum, such as "TopLeft" */
    template <typename EnumType>
    [[nodiscard]] static FStringView GetEnumName(EnumType Value);

    /** Draws the texture Image over Rect tinted by Color */
    static void DrawImage(const SUICanvas& Canvas, MRenderAssets& Assets, FAssetId Image, const FWidgetRect& Rect, FColor Color);

    /** Draws Text in Font, at FontSize pixels and in Color, aligned in Rect */
    static void DrawText(const SUICanvas& Canvas, FUIFont Font, EWidgetAlign Align, const FWidgetRect& Rect, FStringView Text, float FontSize, FColor Color);
};
