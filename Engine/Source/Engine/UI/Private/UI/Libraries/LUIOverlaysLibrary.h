#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Objects/MUIContext.h"

// Draws what sits above every panel: the Save Layout as dialog and the notification cards
class LUIOverlaysLibrary final
{
public: // Functions
    LUIOverlaysLibrary() = delete;

    /** Draws the dialog of Save Layout as, while it is open */
    static void DrawSaveLayoutDialog(MUIContext& Context);

    /** Draws notifications as cards in the bottom-right corner, newest at the bottom */
    static void DrawNotifications(MUIContext& Context);

private: // Functions
    /** Draws the Save Layout as dialog's title, name field and buttons */
    [[nodiscard]] static EUIConfirm DrawSaveLayoutForm(MUIContext& Context);

    /** Draws the card of Notification, whose text area is TextWidth wide */
    [[nodiscard]] static bool DrawNotificationCard(const MUIContext& Context, MUIContext::FNotification& Notification, float TextWidth);

    /** The width that the button of Notification takes after its text, 0 without one */
    [[nodiscard]] static float GetActionWidth(const MUIContext& Context, const MUIContext::FNotification& Notification);
};
