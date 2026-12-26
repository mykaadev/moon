#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/FUIWidgetRecord.h"

// Records each frame's widgets for the UI inspector; only while asked
class MUIWidgetRecorder final
{
public: // Functions
    /** Records this frame and the next; it stops after a frame no one called it */
    void Start();

    /** True while recording */
    [[nodiscard]] bool IsRecording() const { return bRecording; }

    /** Ends the frame recorded so far, which GetLastFrame then gives, and starts the next one */
    void BeginFrame();

    /** Adds the last drawn widget with the shown part of Id */
    void AddLastWidget(FStringView Type, FStringView Id, FStringView Tokens, FUISite Site);

    /** Names the last drawn widget by the shown part of Name when it has no id */
    void NameLastWidget(FStringView Name);

    /** Starts a container with screen box Min to Max for widgets until EndContainer */
    void BeginContainer(FStringView Type, FStringView Id, FStringView Tokens, FUISite Site, FVector2 Min, FVector2 Max, bool bOwnWindow = false);

    /** Adds Widget that no UI item drew, such as a game screen widget */
    int32 AddWidget(FUIWidgetRecord Widget, bool bBehindWindows = false);

    /** Ends BeginContainer */
    void EndContainer();

    /** The widgets of the last whole frame, each after the container that holds it */
    [[nodiscard]] TArrayView<const FUIWidgetRecord> GetLastFrame() const { return LastFrame; }

private:
    /** A container open now */
    struct FOpenContainer
    {
        /** Its index in Frame */
        int32 Index = 0;

        /** True when its box was given, so its widgets never grow it */
        bool bFixedBox = false;
    };

    /** The id a person reads, without the hidden "##" part */
    [[nodiscard]] static FStringView GetShownId(FStringView Text);

    /** How far in front the window being drawn is; a higher layer covers a lower one */
    [[nodiscard]] static int32 GetWindowLayer();

    /** Grows the boxes of the open containers to hold Min and Max */
    void GrowContainers(FVector2 Min, FVector2 Max);

private: // Variables
    /** True while recording */
    bool bRecording = false;

    /** True when Start was called in the frame being drawn */
    bool bAsked = false;

    /** The widgets of the frame being drawn */
    TArray<FUIWidgetRecord> Frame;

    /** The widgets of the last whole frame */
    TArray<FUIWidgetRecord> LastFrame;

    /** The containers open now, innermost last */
    TArray<FOpenContainer> OpenContainers;
};
