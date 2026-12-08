#pragma once

#include "CoreMinimal.h"

// Ends an automated run at its last frame: waits for the assets, saves the frame as a screenshot,
// compares it with a golden-image test's stored picture, and reads the test's probes. A run's frames
// count from the end of its wait for the first assets, and the saved frame waits for the assets
// with the game's clock held, so every run captures the same moment
//
//     MFrameCapture Capture(Application, Desc);
//     if (Capture.IsLastFrame(LoadWait)) { Application.RequestExit(); }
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

    /**
     * True when the frame being drawn is the run's last: its frames counted past LoadWait, the
     * application's wait for the first assets, its assets loaded or waited for long enough, its
     * picture saved and its probes read. Starts a new LoadWait for the saved frame's assets. A
     * failure, a golden-image test's wait that gave up included, asks the application to exit with 1
     */
    [[nodiscard]] bool IsLastFrame(TOptional<class MLoadWait>& LoadWait);

private:
    /** Saves the frame being drawn as the screenshot, and compares it with the golden-image test's picture; a mismatch makes the run fail */
    void Capture();

    /** Compares Frame with the golden-image test's stored picture, and saves it and the difference beside it; a mismatch makes the run fail */
    void CompareWithGolden(const struct FImage& Frame);

    /** Logs Message as an error and makes the run fail */
    void Fail(FStringView Message);

private: // Variables
    /** The application whose frames are captured; it owns the capture */
    class MApplication& Application;

    /** The settings the application started with; the application owns them */
    const struct FApplicationDesc& Desc;

    /** Reads the golden-image test's probes after its picture; null without probes */
    TUniquePtr<class MGoldenProbes> Probes;

    /** The run's last frame, known once its wait for the first assets is over */
    TOptional<uint64> LastFrame;

    /** True once the saved frame has started its own wait for the assets */
    bool bWaitedForSavedFrame = false;
};
