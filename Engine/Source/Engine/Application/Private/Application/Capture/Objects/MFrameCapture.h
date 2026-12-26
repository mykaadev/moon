#pragma once

#include "Application/Types/FPictureRequest.h"
#include "Assets/Images/Types/FImage.h"
#include "Core/CoreMinimal.h"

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

    /** Asks for the part of the next drawn frame that Request names, which OnTaken gets */
    void AddPicture(const FPictureRequest& Request, TFunction<void(TResult<FImage>)> OnTaken);

    /** Drops the pictures asked for and not taken yet, without telling their OnTaken */
    void CancelPictures() { Pictures.SetNum(0); }

    /** Takes the pictures asked for from the frame just drawn; call once a frame */
    void TakePictures();

    /** Saves Image as the file of Request, then compares it with the reference if there is one */
    [[nodiscard]] static TResult<void> SavePicture(const FPictureRequest& Request, const FImage& Image);

    /** Reads the golden test's probe after the view's own, so the test's reading is the one kept */
    void ReadProbes();

    /** True when the frame being drawn is the run's last */
    [[nodiscard]] bool IsLastFrame(TOptional<class MLoadWait>& LoadWait);

private: // Types
    /** A picture asked for and not taken yet */
    struct FPicture final
    {
        /** Which part to take */
        FPictureRequest Request;

        /** The panel that was in front of the asked one's dock, brought back afterwards */
        FString HiddenPanelId;

        /** Gets the picture, or why there is none */
        TFunction<void(TResult<FImage>)> OnTaken;

        /** The frames it waited for its panel to come to the front */
        int32 FramesWaited = 0;
    };

private:
    /** The frame just drawn, its UI included, read from the GPU once in a frame */
    [[nodiscard]] TResult<struct FImage> ReadFrame();

    /** The part of Frame that Request names; fails when the panel is hidden */
    [[nodiscard]] TResult<FImage> CutPicture(const FPictureRequest& Request, const struct FImage& Frame) const;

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
