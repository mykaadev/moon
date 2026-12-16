// The tables the sky is drawn from, each an image covered by one triangle: how much light gets through the
// air, the light scattered more than once, the light the ground gets from the sky, and the view of sky and
// ground around one eye. Their light is that of a white sun of TableSun lux

import Atmosphere;
import Common;

struct FSkyTableConstants
{
    // The direction of the sun, and how high the eye is above the ground, in kilometers
    float3 SunDirection;
    float Height;

    // How much of the light the ground sends back up, and the planet's radius in kilometers
    float3 GroundColor;
    float PlanetRadius;

    // How much air there is, and how much haze, as times the Earth's
    float AirDensity;
    float Haze;

    // The tables made before the one drawn; 0 for the ground's light where it is not made yet
    uint Transmittance;
    uint Scattering;
    uint GroundLight;
};

[[vk::push_constant]]
ConstantBuffer<FSkyTableConstants> Constants;

// What a line of sight collects on its way through the air
struct FCollected
{
    // The light that comes along it
    float3 Light;

    // The share of an even light from everywhere that it scatters toward the eye
    float3 Scattered;

    // The share of light from its far end that gets through
    float3 Through;
};

// The air the tables are made for
FAir GetAir()
{
    return { Constants.PlanetRadius, Constants.AirDensity, Constants.Haze };
}

// The light the ground sends up where the sun stands at Cosine
float3 GetGround(float Cosine)
{
    const float3 Sun = TableSun * SunFromSpace(Constants.Transmittance, Constants.PlanetRadius, 0.0, Cosine) * saturate(Cosine) / Pi;
    const float3 Sky = Constants.GroundLight != 0 ? ReadGroundLight(Constants.GroundLight, Cosine) : float3(0.0);
    return Constants.GroundColor * (Sun + Sky);
}

// Goes from Height along Direction through the air in Steps steps, to the ground when bGround. The steps are short where
// the air is thick: near an eye in it, and near the ground for an eye above. Without bPhases light scatters evenly,
// and only once
FCollected Collect(float Height, float3 Direction, float3 Sun, bool bGround, int Steps, bool bPhases)
{
    FCollected Result;
    Result.Light = float3(0.0);
    Result.Scattered = float3(0.0);
    Result.Through = float3(1.0);
    const FAir Air = GetAir();
    const float Radius = Air.PlanetRadius;
    float Start;
    float Length;
    if (!FindPath(Air, Height, Direction.z, bGround, Start, Length))
    {
        return Result;
    }
    const float Turn = dot(Direction, Sun);
    const float2 Phase = bPhases ? Phases(Turn) : float2(1.0 / (4.0 * Pi));
    const float Outside = saturate(Height / 20.0);
    float Before = 0.0;
    for (int Step = 0; Step < Steps; ++Step)
    {
        const float Share = (float(Step) + 1.0) / float(Steps);
        const float Far = bGround ? Share * (2.0 - Share) : Share;
        const float After = Length * lerp(Share * Share, Far, Outside);
        const float Size = After - Before;
        const float Distance = Start + Before + 0.5 * Size;
        Before = After;
        const float Above = max(HeightAlong(Radius, Height, Direction.z, Distance), 0.0);
        const float SunCosine = ((Radius + Height) * Sun.z + Distance * Turn) / (Radius + Above);
        const FMedium Medium = SampleAir(Air, Above);
        const float3 Scattering = Medium.Rayleigh + Medium.Mie;
        const float3 FromSun = TableSun * SunFromSpace(Constants.Transmittance, Radius, min(Above, AirHeight), SunCosine);
        float3 Source = FromSun * (Medium.Rayleigh * Phase.x + Medium.Mie * Phase.y);
        if (bPhases)
        {
            Source += Scattering * ReadScattering(Constants.Scattering, Above, SunCosine);
        }

        // The light along the step, less what the step itself takes away
        const float3 Kept = exp(-Medium.Extinction * Size);
        const float3 Share3 = Result.Through * (1.0 - Kept) / Medium.Extinction;
        Result.Light += Source * Share3;
        Result.Scattered += Scattering * Share3;
        Result.Through *= Kept;
    }
    if (bGround)
    {
        const float Distance = Start + Length;
        Result.Light += Result.Through * GetGround(((Radius + Height) * Sun.z + Distance * Turn) / Radius);
    }
    return Result;
}

// The direction of a sun that stands at Cosine, over X
float3 SunAt(float Cosine)
{
    return float3(sqrt(saturate(1.0 - Cosine * Cosine)), 0.0, Cosine);
}

// One triangle that covers the image drawn into
[shader("vertex")]
FScreenOutput VertexMain(uint Vertex : SV_VertexID)
{
    return ScreenTriangle(Vertex);
}

// The share of light that comes from space to a height from a direction
[shader("fragment")]
float4 TransmittanceMain(FScreenOutput Input) : SV_Target
{
    const FAir Air = GetAir();
    const float2 Value = float2(FromTexels(Input.Position.x, TransmittanceSize.x), FromTexels(Input.Position.y, TransmittanceSize.y));
    float Height;
    float Cosine;
    FromTransmittance(Air.PlanetRadius, Value, Height, Cosine);
    float Start;
    float Length;
    FindPath(Air, Height, Cosine, false, Start, Length);
    static const int Steps = 40;
    float3 Lost = float3(0.0);
    for (int Step = 0; Step < Steps; ++Step)
    {
        const float Distance = Length * (float(Step) + 0.5) / float(Steps);
        Lost += SampleAir(Air, HeightAlong(Air.PlanetRadius, Height, Cosine, Distance)).Extinction;
    }
    return float4(exp(-Lost * Length / float(Steps)), 1.0);
}

// The light scattered more than once at a height under a sun: what comes back once from all around, then the same
// share of that again, and so on without end
[shader("fragment")]
float4 ScatteringMain(FScreenOutput Input) : SV_Target
{
    const float3 Sun = SunAt(FromTexels(Input.Position.x, ScatteringSize.x) * 2.0 - 1.0);
    const float Height = clamp(FromTexels(Input.Position.y, ScatteringSize.y) * AirHeight, LeastHeight, AirHeight - LeastHeight);
    const float Horizon = HorizonCosine(Constants.PlanetRadius, Height);
    static const int Side = 8;
    float3 Light = float3(0.0);
    float3 Scattered = float3(0.0);
    for (int Index = 0; Index < Side * Side; ++Index)
    {
        const float Cosine = 1.0 - 2.0 * (float(Index / Side) + 0.5) / float(Side);
        const float Turn = 2.0 * Pi * (float(Index % Side) + 0.5) / float(Side);
        const float Out = sqrt(1.0 - Cosine * Cosine);
        const float3 Direction = float3(Out * cos(Turn), Out * sin(Turn), Cosine);
        const FCollected Collected = Collect(Height, Direction, Sun, Cosine < Horizon, 20, false);
        Light += Collected.Light;
        Scattered += Collected.Scattered;
    }
    const float Count = float(Side * Side);
    return float4(Light / Count / (1.0 - min(Scattered / Count, 0.99)), 1.0);
}

// The light the ground gets from the whole sky, over pi
[shader("fragment")]
float4 GroundLightMain(FScreenOutput Input) : SV_Target
{
    const float Value = FromTexels(Input.Position.x, GroundLightSize) * 2.0 - 1.0;
    const float3 Sun = SunAt(Value * abs(Value));
    static const int Side = 8;
    float3 Light = float3(0.0);
    for (int Index = 0; Index < Side * Side; ++Index)
    {
        // Directions spread as a flat ground weighs them
        const float Cosine = sqrt((float(Index / Side) + 0.5) / float(Side));
        const float Turn = 2.0 * Pi * (float(Index % Side) + 0.5) / float(Side);
        const float Out = sqrt(1.0 - Cosine * Cosine);
        Light += Collect(LeastHeight, float3(Out * cos(Turn), Out * sin(Turn), Cosine), Sun, false, 20, true).Light;
    }
    return float4(Light / float(Side * Side), 1.0);
}

// The sky and the ground around the eye
[shader("fragment")]
float4 SkyViewMain(FScreenOutput Input) : SV_Target
{
    bool bGround;
    const float3 Direction = FromSkyView(Constants.PlanetRadius, Constants.Height, Input.Position.xy, bGround);
    const FCollected Collected = Collect(Constants.Height, Direction, SunAt(Constants.SunDirection.z), bGround, 40, true);

    // Black space does not count for the exposure
    const float Air = 1.0 - dot(Collected.Through, float3(1.0 / 3.0));
    return float4(Collected.Light, bGround ? 1.0 : saturate(Air * 10.0));
}
