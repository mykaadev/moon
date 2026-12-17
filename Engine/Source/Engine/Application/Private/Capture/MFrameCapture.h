#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FImage.h"

// Saves drawn frames as pictures and ends an automated run at its last frame
class MFrameCapture final
{
public: // Functions
    /** Constructor */
    MFrameCapture(class MApplication& InApplication, const struct FApplicationDesc& InDesc);

    /** Destructor */
    ~MFrameCapture();

    MFrameCapture(const MFrameCapture&) = delete;
    MFrameCapture& operator=(const MFrameCapture&) = delete;

    /** Asks for the next drawn frame to be saved as the PNG Path */
    void AddPicture(FStringView Path, FStringView PanelId, FStringView Reference, TFunction<void(TResult<void>)> OnSaved);

    /** Drops the pictures asked for and not saved yet, without telling their OnSaved */
    void CancelPictures() { Pictures.SetNum(0); }

    /** Saves the requested pictures from the frame just drawn; call once a frame */
    void SavePictures();

    /** Reads the golden test's probe after the view's own, so the test's reading is the one kept */
    void ReadProbes();

    /** True when the frame being drawn is the run's last */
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

        /** The panel that was in front of PanelId's dock, brought back after saving */
        FString HiddenPanelId;

        /** Hears whether the picture was saved; may be null */
        TFunction<void(TResult<void>)> OnSaved;

        /** The frames it waited for its panel to come to the front */
        int32 FramesWaited = 0;
    };

private:
    /** The frame just drawn, its UI included, read from the GPU once in a frame */
    [[nodiscard]] TResult<struct FImage> ReadFrame();

    /** Saves Frame or its panel part; fails when the panel is hidden or misses its reference */
    [[nodiscard]] TResult<void> SavePicture(const FPicture& Picture, const struct FImage& Frame) const;

    /** Saves Image as Picture's file, then compares it with the reference if there is one */
    [[nodiscard]] static TResult<void> SaveAndCompare(const FPicture& Picture, const struct FImage& Image);

    /** Saves the frame as the screenshot and compares it with the golden picture */
    void Capture();

    /** Compares Frame with the golden picture and saves the result; a mismatch fails the run */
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
