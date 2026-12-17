#include "Rendering/MGoldenProbes.h"

#include "Rendering/Data/FGoldenImage.h"
#include "Rendering/MRenderer.h"

static constexpr FLogCategory LogGoldenProbes = FLogCategory("GoldenProbes");

// The most frames one probe may take to be read
static constexpr uint64 ProbeWaitFrames = 30;

MGoldenProbes::MGoldenProbes(const FGoldenImage& InGolden) : Golden(InGolden)
{
}

bool MGoldenProbes::HasStarted() const
{
    return Current >= 0;
}

void MGoldenProbes::Read(MRenderer& Renderer)
{
    if (Current < 0 || Current >= Golden.Probes.Num())
    {
        return;
    }

    // Requests are numbered in order, so a reading at or past the first request is this probe's, never an older one at
    // the same pixel
    const FGoldenProbe& Probe = Golden.Probes[Current];
    if (const TOptional<FLightProbe> Reading = Renderer.GetLightProbe();
        FirstRequest != 0 && Reading.IsSet() && Reading->Request >= FirstRequest)
    {
        // A small floor in nits lets a probe that must read black pass
        const float Allowed = Probe.Nits * Golden.ProbeTolerance / 100.0f + 1.0e-3f;
        if (FMath::Abs(Reading->Luminance - Probe.Nits) <= Allowed)
        {
            FLog::Info(LogGoldenProbes, "Golden image {}: probe {} at ({}, {}) reads {:.5g} nits, {:.5g} expected.",
                Golden.Name, Current + 1, Probe.Pixel.X, Probe.Pixel.Y, Reading->Luminance, Probe.Nits);
        }
        else
        {
            FLog::Error(LogGoldenProbes,
                "Golden image {}: probe {} at ({}, {}) reads {:.5g} nits, but {:.5g} is expected, within {}%.",
                Golden.Name, Current + 1, Probe.Pixel.X, Probe.Pixel.Y, Reading->Luminance, Probe.Nits,
                Golden.ProbeTolerance);
            bFailed = true;
        }
        ++Current;
        FirstRequest = 0;
    }

    // Asked again every frame, in case a frame's reading is lost
    if (Current < Golden.Probes.Num())
    {
        const uint32 Request = Renderer.RequestLightProbe(Golden.Probes[Current].Pixel);
        if (FirstRequest == 0)
        {
            FirstRequest = Request;
        }
    }
}

EGoldenProbes MGoldenProbes::Update(uint64 FrameCount)
{
    const int32 ProbeCount = Golden.Probes.Num();
    if (Current < 0)
    {
        Current = 0;
        StartFrame = FrameCount;
    }
    else if (Current < ProbeCount && FrameCount > StartFrame + ProbeWaitFrames * static_cast<uint64>(ProbeCount))
    {
        FLog::Error(LogGoldenProbes, "Golden image {}: probe {} was never read.", Golden.Name, Current + 1);
        Current = ProbeCount;
        bFailed = true;
    }
    if (Current < ProbeCount)
    {
        return EGoldenProbes::Reading;
    }
    return bFailed ? EGoldenProbes::Failed : EGoldenProbes::Passed;
}
