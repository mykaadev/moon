#pragma once

#include "CoreMinimal.h"

// Ends an automated run at its last frame: waits for the assets, saves the frame as a screenshot,
// compares it with a golden-image test's stored picture, and reads the test's probes
//
//     MFrameCapture Capture(Application, Desc);
//     if (Capture.IsLastFrame()) { Application.RequestExit(); }
class MFrameCapture final
{
public: // Functions
    /** Constructor */
    MFrameCapture(class MApplication& InApplication, const struct FApplicationDesc& InDesc);

    /** Destructor */
    ~MFrameCapture();

    MFrameCapture(const MFrameCapture&) = delete;
    MFrameCapture& operator=(const MFrameCapture&) = delete;

    /** Takes the reading of the golden-image test's probe asked for earlier, after the view's own probe, so the test's is the one read */
    void ReadProbes();

    /** True when the frame being drawn is the run's last: its frame count reached, its assets loaded or waited for long enough, its picture saved and its probes read. A failure asks the application to exit with 1 */
    [[nodiscard]] bool IsLastFrame();

private:
    /** Saves the frame being drawn as the screenshot, and compares it with the golden-image test's picture; a mismatch makes the run fail */
    void Capture();

    /** Compares Frame with the golden-image test's stored picture, and saves it and the difference beside it; a mismatch makes the run fail */
    void CompareWithGolden(const struct FImage& Frame);

    /** Logs Message as an error and makes the run fail */
    void Fail(FStringView Message);

private: // Variables
    /** The longest a saved frame waits past its frame for the assets to load, in nanoseconds. A time, not a frame count: frames without a window can be far quicker than a load in a slow build */
    static constexpr uint64 MaxWaitNanoseconds = 60'000'000'000;

    /** The application whose frames are captured; it owns the capture */
    class MApplication& Application;

    /** The settings the application started with; the application owns them */
    const struct FApplicationDesc& Desc;

    /** Reads the golden-image test's probes after its picture; null without probes */
    TUniquePtr<class MGoldenProbes> Probes;

    /** When the frame to save first waited for loading assets, in nanoseconds of the system's steady clock; 0 before that */
    uint64 WaitStartNanoseconds = 0;
};
