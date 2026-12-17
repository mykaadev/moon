#pragma once

#include "CoreMinimal.h"
#include "UI/MUIContext.h"

// Draws what sits above every panel: the Save Layout as dialog and the notification cards
class SUIOverlays final
{
public: // Functions
    SUIOverlays() = delete;

    /** Draws the dialog of Save Layout as, while it is open */
    static void DrawSaveLayoutDialog(MUIContext& Context);

    /** Draws the notifications as cards in the bottom-right corner, newest at the bottom, and runs the button that was clicked */
    static void DrawNotifications(MUIContext& Context);

private: // Functions
    /** Draws the Save Layout as dialog's title, name field and buttons, and returns what the user chose */
    [[nodiscard]] static EUIConfirm DrawSaveLayoutForm(MUIContext& Context);

    /** Draws the card of Notification, whose text area is TextWidth wide; true when its button was clicked */
    [[nodiscard]] static bool DrawNotificationCard(const MUIContext& Context, MUIContext::FNotification& Notification, float TextWidth);

    /** The width that the button of Notification takes after its text, 0 without one */
    [[nodiscard]] static float GetActionWidth(const MUIContext& Context, const MUIContext::FNotification& Notification);
};
