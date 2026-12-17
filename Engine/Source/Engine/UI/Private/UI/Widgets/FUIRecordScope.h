#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUISite.h"
#include "UI/MUIWidgetRecorder.h"
#include "UI/Widgets/SUI.h"

// Records the last drawn widget for the UI inspector when the scope ends
class FUIRecordScope final
{
public: // Functions
    /** Starts the scope of widget Type named Id, reading style tokens Tokens */
    FUIRecordScope(FStringView InType, FStringView InId, FStringView InTokens, FUISite InSite)
        : Type(InType), Id(InId), Tokens(InTokens), Site(InSite)
    {
    }

    /** Records the widget drawn last; nothing in Shipping, where no recorder runs */
    ~FUIRecordScope()
    {
        if (MUIWidgetRecorder* const Recorder = SUI::FindRecording())
        {
            Recorder->AddLastWidget(Type, Id, Tokens, Site);
        }
    }

    FUIRecordScope(const FUIRecordScope&) = delete;
    FUIRecordScope& operator=(const FUIRecordScope&) = delete;

private: // Variables
    /** The type of widget */
    FStringView Type;

    /** The identity of the widget in its panel */
    FStringView Id;

    /** The style tokens the widget reads */
    FStringView Tokens;

    /** The line of code that drew the widget */
    FUISite Site;
};
