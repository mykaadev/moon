// The waves and the foam of water, for all shaders that draw it
module Waves;

import Common;
import Noise;

// After so many seconds the time starts again, so every wave turns a whole number of times meanwhile
static const float TimeAround = 4096.0;

// How many sizes of waves there are, and how much shorter and lower each is than the one before
static const uint WaveCount = 14;
static const float WaveShorter = 0.79;
static const float WaveLower = 0.80;

// How high all waves are together, when the first is 1 high
static const float AllHeights = (1.0 - pow(WaveLower, float(WaveCount))) / (1.0 - WaveLower);

// How far apart the ways of two waves are, so that no two go alike, in radians
static const float WaveTurn = 2.399963;

// The pull of the Earth, in centimeters per second squared, which says how fast waves go
static const float Gravity = 981.0;

// What the waves and the foam of water are like, as FWaterLook says
public struct FWaterLook
{
    public float WaveHeight;
    public float WaveLength;
    public float Flow;
    public float Foam;
};

// The waves at a point
public struct FWaves
{
    // How fast they rise along X and Y
    public float2 Slope;

    // How high they are, from -1 to 1
    public float Height;

    // How much their slopes vary inside a pixel, which looks rough
    public float Spread;
};

// The Count longest waves of Look at Place, in centimeters; it flows along Y, and a pixel is Pixel centimeters wide
public FWaves GetWaves(FWaterLook Look, float2 Place, float Pixel, float Time, uint Count)
{
    FWaves Waves;
    Waves.Slope = 0.0;
    Waves.Height = 0.0;
    Waves.Spread = 0.0;
    float Length = Look.WaveLength;
    float High = 1.0;
    for (uint Index = 0; Index < Count; ++Index)
    {
        const float Turn = float(Index) * WaveTurn + 0.4;
        const float2 Way = float2(cos(Turn), sin(Turn));
        const float Often = 2.0 * Pi / Length;

        // It goes by itself, and with the flow. A whole number of turns brings it back when the time starts again
        const float Speed = sqrt(Gravity * Often) + Often * Way.y * Look.Flow;
        const float Turns = round(Speed * TimeAround / (2.0 * Pi)) * (2.0 * Pi / TimeAround);
        const float Phase = dot(Way, Place) * Often - Turns * Time + float(Index) * 1.7;

        // Narrow crests and wide hollows. What is finer than a pixel only makes the surface rough
        const float Crest = exp(sin(Phase) - 1.0);
        const float Shown = saturate(Length / max(Pixel, 1e-3) * 0.5 - 1.0);
        const float Steep = High * Often;
        Waves.Slope += Way * (Crest * cos(Phase) * Steep * Shown);
        Waves.Height += (Crest * 2.0 - 1.0) * High * Shown;
        Waves.Spread += (1.0 - Shown) * Steep * Steep * 0.1;
        Length *= WaveShorter;
        High *= WaveLower;
    }
    const float Scale = Look.WaveHeight / AllHeights;
    Waves.Slope *= Scale;
    Waves.Height /= AllHeights;
    Waves.Spread *= Scale * Scale;
    return Waves;
}

// All waves of Look at Place
public FWaves GetWaves(FWaterLook Look, float2 Place, float Pixel, float Time)
{
    return GetWaves(Look, Place, Pixel, Time, WaveCount);
}

// How much foam lies on water that is Deep centimeters deep at Place, in centimeters
public float GetFoam(FWaterLook Look, FWaves Waves, float2 Place, float Deep, float Level, float Time)
{
    if (Look.Foam <= 0.0)
    {
        return 0.0;
    }
    const float Falls = smoothstep(0.25, 0.75, 1.0 - Level);
    const float Shore = saturate(1.0 - Deep / Look.Foam);
    const float Most = max(Falls, Shore);
    if (Most <= 0.0)
    {
        return 0.0;
    }

    // Lumps drawn out along the flow, that go with it
    const float2 Moved = Place - float2(0.0, Look.Flow * Time);
    const float Lumps = Layers(float3(Moved * float2(0.03, 0.03 / (1.0 + 3.0 * Falls)), Time * 0.3), 4);
    return smoothstep(1.0 - Most, 1.25 - Most * 0.6, Lumps + Waves.Height * 0.15) * saturate(Most * 2.0);
}
