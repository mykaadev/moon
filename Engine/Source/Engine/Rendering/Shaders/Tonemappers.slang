// How exposed light becomes the colors of the display
module Tonemappers;

import Common;

// Display encoding of a linear color
public float3 ToDisplay(float3 Color)
{
    Color = saturate(Color);
    return lerp(1.055 * pow(Color, 1.0 / 2.4) - 0.055, Color * 12.92, step(Color, 0.0031308));
}

// AgX: desaturate, log encode, apply an S curve
float3 AgX(float3 Color)
{
    const float Inset = 0.2;
    Color = max(Color, 0.0);
    Color = lerp(Color, float3(Luminance(Color)), Inset);

    const float MinimumEv = -12.47;
    const float MaximumEv = 4.03;
    const float3 Encoded = saturate((log2(max(Color, 1e-10)) - MinimumEv) / (MaximumEv - MinimumEv));

    // A sigmoid through middle gray, with k set to hit its display value
    const float Contrast = 2.3;
    const float GrayIn = (log2(MiddleGray) - MinimumEv) / (MaximumEv - MinimumEv);
    const float GrayOut = 0.46;
    const float K = pow(GrayIn, Contrast) * (1.0 - GrayOut) / (GrayOut * pow(1.0 - GrayIn, Contrast));
    const float3 Rising = pow(Encoded, Contrast);
    float3 Display = Rising / (Rising + K * pow(1.0 - Encoded, Contrast));

    const float Outset = 0.12;
    const float Gray = Luminance(Display);
    Display = Gray + (Display - Gray) * (1.0 + Outset);
    return saturate(Display);
}

// Khronos PBR Neutral: colors pass through, then the brightest channel rolls off to white
float3 PbrNeutral(float3 Color)
{
    const float StartCompression = 0.8 - 0.04;
    const float Desaturation = 0.15;
    const float Lowest = min(Color.r, min(Color.g, Color.b));
    const float Offset = Lowest < 0.08 ? Lowest - 6.25 * Lowest * Lowest : 0.04;
    Color -= Offset;
    const float Peak = max(Color.r, max(Color.g, Color.b));
    if (Peak < StartCompression)
    {
        return ToDisplay(Color);
    }
    const float Range = 1.0 - StartCompression;
    const float NewPeak = 1.0 - Range * Range / (Peak + Range - StartCompression);
    Color *= NewPeak / Peak;
    const float Fade = 1.0 - 1.0 / (Desaturation * (Peak - NewPeak) + 1.0);
    return ToDisplay(lerp(Color, float3(NewPeak), Fade));
}

// Exposed light as the picture shows it. Tonemapper is 0 for AgX and 1 for PBR Neutral
public float3 ToPicture(float3 Exposed, uint Tonemapper)
{
    return Tonemapper == 0 ? AgX(Exposed) : PbrNeutral(Exposed);
}

// Display values of a surface as they look under Light, where 1 leaves them as they are. What is too bright to show turns pale
public float3 LightUp(float3 Color, float3 Light)
{
    return ShowLight(DisplayToLinear(Color) * Light);
}

// Display values of the light Lit, where 1 is white. What is too bright to show turns pale
public float3 ShowLight(float3 Lit)
{
    const float Brightest = max(Lit.r, max(Lit.g, Lit.b));
    if (Brightest > 1.0)
    {
        Lit = lerp(Lit / Brightest, float3(1.0), 0.6 * (1.0 - 1.0 / Brightest));
    }
    return ToDisplay(Lit);
}
