#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/UITypes.h"

#include <imgui_internal.h>

// The minimize, maximize and close buttons that every window over the main one has; maximized, it fills the documents' area
class WUIWindowBarWidget final
{
public: // Functions
    WUIWindowBarWidget() = delete;

    /** True when Window floats by itself, so its own title bar shows */
    [[nodiscard]] static bool IsFloating(const ImGuiWindow* Window);

    /** Sizes the window Id, which begins next, as its buttons left it; returns the flags it needs */
    [[nodiscard]] static ImGuiWindowFlags PlaceNext(class MUIContext& Context, ImGuiID Id);

    /** Draws the buttons of the current window in its title bar; true when Close was pressed */
    [[nodiscard]] static bool Draw(class MUIContext& Context, bool bCanClose);

    /** Draws the buttons of the floating dock Root beside its tabs; true when Close was pressed */
    [[nodiscard]] static bool DrawDock(class MUIContext& Context, ImGuiDockNode& Root);

    /** Unrolls the window or dock Id, as when something asks to see it */
    static void Unroll(class MUIContext& Context, ImGuiID Id);

private: // Types
    /** What was pressed */
    enum class EPress : uint8
    {
        None,
        Minimize,
        Maximize,
        Close,
    };

private: // Functions
    /** Draws the buttons at the right end of Bar over the current window, and reads a double click on it */
    [[nodiscard]] static EPress DrawButtons(const ImRect& Bar, EUIWindowSize Size, bool bCanClose);

    /** Draws one button in Box with the lines of Press; true when it was pressed */
    [[nodiscard]] static bool DrawButton(const ImRect& Box, EPress Press, EUIWindowSize Size, bool bEnabled);

    /** The size after Press */
    [[nodiscard]] static EUIWindowSize GetNext(EUIWindowSize Size, EPress Press);

    /** Where a maximized window goes: the documents' area of the main window */
    [[nodiscard]] static ImRect GetFullArea();

    /** The dock at the top right of the tree under Node, where the buttons go */
    [[nodiscard]] static ImGuiDockNode& FindCorner(ImGuiDockNode& Node);

    /** Runs Function for Node and every dock under it */
    static void EachDock(ImGuiDockNode& Node, const TFunction<void(ImGuiDockNode&)>& Function);

private: // Variables
    /** The width of one button, in design pixels */
    static constexpr float ButtonWidth = 26.0f;
};
