#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIWidgetRecorder.h"
#include "UI/Types/FUISite.h"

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
        if (MUIWidgetRecorder* const Recorder = LUILibrary::FindRecording())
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
