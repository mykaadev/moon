#pragma once

#include "CoreMinimal.h"

// Where a golden-image test's probes stand
enum class EGoldenProbes : uint8
{
    Reading, // Some probes are still to be read
    Passed,  // Every probe read the light it expects
    Failed,  // A probe read the wrong light, or its reading never came
};

// Reads a golden-image test's probes one after another, after its picture is captured
class MGoldenProbes final
{
public: // Functions
    /** Probes for InGolden, which must outlive this */
    explicit MGoldenProbes(const struct FGoldenImage& InGolden);

    /** True once Update has started the reading */
    [[nodiscard]] bool HasStarted() const;

    /**
     * Checks the current probe's reading once it arrives, and asks Renderer for the probe being read; call while a
     * scene is the pass being drawn
     */
    void Read(class MRenderer& Renderer);

    /**
     * Call after each frame from the one the picture is captured on: starts the reading the first time, and fails a
     * probe whose reading does not come in time
     */
    [[nodiscard]] EGoldenProbes Update(uint64 FrameCount);

private: // Variables
    /** The test whose probes are read */
    const FGoldenImage& Golden;

    /** The probe being read; -1 before the reading starts */
    int32 Current = -1;

    /** The number of the first request for the current probe; 0 before it is asked for */
    uint32 FirstRequest = 0;

    /** The frame the reading started on */
    uint64 StartFrame = 0;

    /** True once a probe read the wrong light */
    bool bFailed = false;
};
