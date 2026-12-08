#pragma once

#include "CoreMinimal.h"

// Ends an automated run at its last frame: waits for the assets, saves the frame as a screenshot,
// compares it with a golden-image test's stored picture, and reads the test's probes. A golden-image
// test also holds the game's clock while the assets its first frame asked for load, and counts its
// frames from when they have, so every run captures the same moment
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

    /** True while a golden-image test holds the game's clock for the assets its first frame asked for */
    [[nodiscard]] bool HoldsGameClock() const { return bHoldingGameClock; }

    /** True when the frame being drawn is the run's last: its frame count reached, its assets loaded or waited for long enough, its picture saved and its probes read. A failure asks the application to exit with 1 */
    [[nodiscard]] bool IsLastFrame();

private:
    /**
     * Ends a frame of a golden-image test's start: holds the game's clock while assets load, up to
     * MaxWaitNanoseconds, and on the first frame without loads notes StartFrame. True while it holds
     */
    bool UpdateStartWait();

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

    /** True while a golden-image test holds the game's clock for its first assets */
    bool bHoldingGameClock = false;

    /** For a golden-image test, the frame after which its game's clock ran on; its frames count from it */
    TOptional<uint64> StartFrame;

    /** When the game's clock was first held, in nanoseconds of the system's steady clock; 0 before that */
    uint64 HoldStartNanoseconds = 0;

    /** When the frame to save first waited for loading assets, in nanoseconds of the system's steady clock; 0 before that */
    uint64 WaitStartNanoseconds = 0;
};
