#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIWidgetRecord.h"

// Records the widgets of each frame for the UI inspector: their type, box, state, style
// tokens and the line that drew them, nested in the windows and containers that hold them.
// It records only while something asks for it each frame, so widgets cost one check while no
// inspector looks. AssetTypes and tokens are text literals, kept by view
//
//     Recorder.Start(); // each frame the inspector is open
//     for (const FUIWidgetRecord& Widget : Recorder.GetLastFrame()) { ... }
class MUIWidgetRecorder final
{
public: // Functions
    /** Records this frame and the next; recording stops at the end of a frame in which no one called it */
    void Start();

    /** True while recording */
    [[nodiscard]] bool IsRecording() const { return bRecording; }

    /** Ends the frame recorded so far, which GetLastFrame then gives, and starts the next one */
    void BeginFrame();

    /** Adds the widget drawn last, with the shown part of Id. A widget built from another one, with the same box, takes its place */
    void AddLastWidget(FStringView Type, FStringView Id, FStringView Tokens, FUISite Site);

    /** Names the widget drawn last by the shown part of Name when it has no id, such as an icon button by its tooltip */
    void NameLastWidget(FStringView Name);

    /** Starts a container with the screen box Min to Max that holds the widgets drawn until EndContainer. A box with no size grows to hold its widgets. A window of its own, such as a menu, has no parent and its own layer */
    void BeginContainer(FStringView Type, FStringView Id, FStringView Tokens, FUISite Site, FVector2 Min, FVector2 Max, bool bOwnWindow = false);

    /** Adds Widget, which no UI item drew, such as a widget of a game screen, and returns its index in this frame. A Parent of -1 puts it in the open container, or behind every window with bBehindWindows */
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

    /** The id a person reads: up to the first line break, without a hidden "##" part; only the hidden part when nothing comes before it */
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
