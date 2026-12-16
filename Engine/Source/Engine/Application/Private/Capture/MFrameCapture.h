#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FImage.h"

// Saves drawn frames as pictures, and ends an automated run at its last frame: waits for the assets,
// saves the frame as a screenshot, compares it with a golden-image test's stored picture, and reads
// the test's probes. A run's frames count from the end of its wait for the first assets, and the
// saved frame waits for the assets with the game's clock held, so every run captures the same moment
//
//     MFrameCapture Capture(Application, Desc);
//     Capture.AddPicture("Saved/Shots/Outliner.png", "Scene.Outliner", {}, {});
//     Capture.SavePictures();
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

    /** Asks for the next drawn frame to be saved to the PNG file Path: the whole window, or only the panel PanelId,
     *  which is brought to the front first and sent back behind the tab it hid once saved. OnSaved, when set, hears whether it was saved
     *  and, when Reference names a picture, whether it looks like that one */
    void AddPicture(FStringView Path, FStringView PanelId, FStringView Reference, TFunction<void(TResult<void>)> OnSaved);

    /** Drops the pictures asked for and not saved yet, without telling their OnSaved */
    void CancelPictures() { Pictures.SetNum(0); }

    /** Saves the pictures asked for from the frame just drawn, the UI included; a panel still on its way to the front
     *  waits for a later frame. Called once a frame, before IsLastFrame */
    void SavePictures();

    /** Takes the reading of the golden-image test's probe asked for earlier, after the view's own probe, so the test's is the one read */
    void ReadProbes();

    /**
     * True when the frame being drawn is the run's last: its frames counted past LoadWait, the
     * application's wait for the first assets, its assets loaded or waited for long enough, its
     * picture saved and its probes read. Starts a new LoadWait for the saved frame's assets. A
     * failure, a golden-image test's wait that gave up included, asks the application to exit with 1
     */
    [[nodiscard]] bool IsLastFrame(TOptional<class MLoadWait>& LoadWait);

private: // Types
    /** A picture asked for and not saved yet */
    struct FPicture final
    {
        /** The PNG file to write */
        FString Path;

        /** The panel to cut out, or empty for the whole window */
        FString PanelId;

        /** The stored picture it must look like, or empty to compare it with none */
        FString Reference;

        /** The panel that was in front of PanelId's dock, brought back once the picture is saved; empty for none */
        FString HiddenPanelId;

        /** Hears whether the picture was saved; may be null */
        TFunction<void(TResult<void>)> OnSaved;

        /** The frames it waited for its panel to come to the front */
        int32 FramesWaited = 0;
    };

private:
    /** The frame just drawn, its UI included, read from the GPU once in a frame */
    [[nodiscard]] TResult<struct FImage> ReadFrame();

    /** Saves Frame, or the part of it that Picture's panel covers; an error when the panel is not shown, or when it does not look like the picture's reference */
    [[nodiscard]] TResult<void> SavePicture(const FPicture& Picture, const struct FImage& Frame) const;

    /** Saves Image as Picture's file, then compares it with the picture's reference, if it has one; the difference goes beside the file */
    [[nodiscard]] static TResult<void> SaveAndCompare(const FPicture& Picture, const struct FImage& Image);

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

    /** The pictures asked for, oldest first */
    TArray<FPicture> Pictures;

    /** The frame read from the GPU, kept until the next frame is drawn */
    TOptional<FImage> FrameRead;
};
