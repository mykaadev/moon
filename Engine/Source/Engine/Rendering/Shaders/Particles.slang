// The particles of effects: squares that face the eye, lit by the scene or by themselves, soft where they meet it

import Atmosphere;
import Clouds;
import Common;
import LightGrid;
import Lighting;

// One particle
struct FParticle
{
    // Its middle in the world, and how tall it is in centimeters
    float3 Position;
    float Size;

    // Its color, eight bits per channel, red lowest
    uint Color;

    // Its turn in the low half, 65536 for a whole one, and the picture of its sheet in the high half, in 256ths
    uint TurnAndFrame;

    // The way it is stretched, folded onto a square, and how far in 256ths of its size; then its emitter
    uint Along;
    uint StretchAndGroup;
};

// How the particles of one emitter look
struct FParticleGroup
{
    // The texture, 0 for a soft round dot, and how many pictures it has across and down
    uint Texture;
    uint Columns;
    uint Rows;

    // The bits of LooksLit, LooksAdded and LooksBlended
    uint Looks;

    // The width for each centimeter of height, the brightness of its own light, and how far it fades into surfaces
    float Aspect;
    float Brightness;
    float Softness;
    float Unused;
};

static const uint LooksLit = 1;
static const uint LooksAdded = 2;
static const uint LooksBlended = 4;

struct FParticleConstants
{
    // The scene's constants, the view's exposure, the particles from back to front, and their emitters
    FSceneConstants* Scene;
    FExposure* Exposure;
    FParticle* Particles;
    FParticleGroup* Groups;

    // Which way is right and up for the eye, where it is in the world, and the scene's depth image
    float3 Right;
    uint DepthTexture;
    float3 Up;
    float NearClip;
    float3 Eye;
    uint Unused;
};

[[vk::push_constant]]
ConstantBuffer<FParticleConstants> Constants;

struct FParticleOutput
{
    float4 Position : SV_Position;

    // The place on the picture it shows, and on the next one of its sheet
    float2 Place : TEXCOORD0;
    float2 NextPlace : TEXCOORD1;

    // The light it sends for a white texture and the opacity, then what the fog in front of it adds
    float4 Color : COLOR0;
    float3 Fog : COLOR1;

    // How far in front of the eye it is, in centimeters
    float Away : AWAY;

    // How much of the next picture shows, how far it fades into surfaces, its texture and its looks
    nointerpolation float Blend : BLEND;
    nointerpolation float Softness : SOFTNESS;
    nointerpolation uint Texture : TEXTURE;
    nointerpolation uint Looks : LOOKS;
};

// The direction that was folded onto a square
float3 Unfold(uint Along)
{
    const float2 Square = float2(int2(int(Along << 16) >> 16, int(Along) >> 16)) / 32767.0;
    float3 Way = float3(Square, 1.0 - abs(Square.x) - abs(Square.y));
    const float Under = saturate(-Way.z);
    Way.x += Way.x >= 0.0 ? -Under : Under;
    Way.y += Way.y >= 0.0 ? -Under : Under;
    return normalize(Way);
}

// How far in front of the eye the depth Depth is, in centimeters
float GetAway(float Depth)
{
    FSceneConstants* Scene = Constants.Scene;
    if (Scene.Orthographic == 0)
    {
        return Depth > 0.0 ? Constants.NearClip / Depth : 1e9;
    }
    const float3 Row = float3(Scene.ViewProjection[0].z, Scene.ViewProjection[1].z, Scene.ViewProjection[2].z);
    return (Depth - Scene.ViewProjection[3].z) / dot(Row, Scene.ViewForward);
}

// The light that smoke at Position sends to the eye for each part it is white, with Normal the way that side of it faces
float3 GetLight(float3 Position, float3 Normal)
{
    FSceneConstants* Scene = Constants.Scene;
    float3 Light = AmbientFrom(Scene, Normal, 1.0);

    // Light goes some way through smoke, so also its far side gets a part
    const float Sun = dot(Normal, -normalize(Scene.SunDirection)) * 0.5 + 0.5;
    const float Lit = (1.0 - GetAirShade(Scene, Position)) * GetCloudShadow(Scene.Clouds, Position - Scene.Eye);
    Light += Scene.SunLight * (Sun * Sun * Lit / Pi);
    const uint2 Found = FindLights(Scene.LightGrid, Position);
    for (uint Index = 0; Index < Found.y; ++Index)
    {
        const FLight Lamp = GetLight(Scene.LightGrid, Found, Index);
        const float3 Offset = Position - Lamp.Position;
        if (dot(Offset, Offset) < Lamp.Range * Lamp.Range)
        {
            const float Faces = dot(Normal, -normalize(Offset)) * 0.5 + 0.5;
            Light += LightIlluminance(Lamp, Offset) * (Faces * Faces / Pi);
        }
    }
    return Light;
}

// The place of Corner, from 0 to 1, on the picture Frame of a sheet
float2 GetPlace(FParticleGroup Group, uint Frame, float2 Corner)
{
    const uint Picture = Frame % (Group.Columns * Group.Rows);
    return (float2(Picture % Group.Columns, Picture / Group.Columns) + Corner) / float2(Group.Columns, Group.Rows);
}

[shader("vertex")]
FParticleOutput VertexMain(uint Vertex : SV_VertexID, uint Index : SV_InstanceID)
{
    const float2 Corner = float2(float(Vertex & 1), float(Vertex >> 1)) * 2.0 - 1.0;
    const FParticle Particle = Constants.Particles[Index];
    const FParticleGroup Group = Constants.Groups[Particle.StretchAndGroup >> 16];
    FSceneConstants* Scene = Constants.Scene;
    const float3 Middle = Particle.Position - Constants.Eye;
    float4 Color = UnpackColor(Particle.Color);
    Color.rgb = DisplayToLinear(Color.rgb);

    // One that is smaller than a pixel is as large as one, and fainter instead, so it does not flicker
    float Size = Particle.Size;
    const float Pixels = length(float3(Scene.ViewProjection[0].y, Scene.ViewProjection[1].y, Scene.ViewProjection[2].y))
                         * Scene.PictureSize.y * 0.5;
    const float Least = max(Transform(Scene.ViewProjection, float4(Middle, 1.0)).w, 1e-3) / Pixels;
    if (Size < Least)
    {
        const float Share = Size / Least;
        Color.a *= Share * min(Share * Group.Aspect, 1.0);
        Size = Least;
    }

    // Its own right and up: turned as it faces the eye, or up along the way it is stretched
    float3 Right = Constants.Right;
    float3 Up = Constants.Up;
    float Longer = 1.0;
    const float Stretch = float(Particle.StretchAndGroup & 0xFFFF) / 256.0;
    if (Stretch > 0.0)
    {
        Up = Unfold(Particle.Along);
        const float3 ToEye = Scene.Orthographic != 0 ? -Scene.ViewForward : normalize(-Middle);
        const float3 Across = cross(Up, ToEye);
        const float Width = length(Across);
        Right = Width > 1e-3 ? Across / Width : Constants.Right;
        Longer += Stretch;
    }
    else
    {
        const float Turn = float(Particle.TurnAndFrame & 0xFFFF) * (2.0 * Pi / 65536.0);
        const float Cosine = cos(Turn);
        const float Sine = sin(Turn);
        Right = Constants.Right * Cosine + Constants.Up * Sine;
        Up = Constants.Up * Cosine - Constants.Right * Sine;
    }
    const float3 Aside = Right * (Corner.x * Size * Group.Aspect * 0.5) + Up * (Corner.y * Size * Longer * 0.5);
    const float3 Position = Middle + Aside;

    FParticleOutput Output;
    Output.Position = Transform(Scene.ViewProjection, float4(Position, 1.0));
    Output.Away = Scene.Orthographic == 0 ? Output.Position.w : dot(Position, Scene.ViewForward);

    // The smoothed picture is not drawn aside
    Output.Position.xy -= Scene.Shift / Scene.PictureSize * (2.0 * Output.Position.w);

    // The picture of the sheet, and the one it blends into
    const float2 OnPicture = Corner * float2(0.5, -0.5) + 0.5;
    const uint Frame = Particle.TurnAndFrame >> 24;
    Output.Place = GetPlace(Group, Frame, OnPicture);
    Output.NextPlace = GetPlace(Group, Frame + 1, OnPicture);
    Output.Blend = (Group.Looks & LooksBlended) != 0 ? float((Particle.TurnAndFrame >> 16) & 0xFF) / 256.0 : 0.0;
    Output.Softness = Group.Softness;
    Output.Texture = Group.Texture;
    Output.Looks = Group.Looks;

    // It is lit as a ball is: the corners face aside, and the middle faces the eye
    float3 Light = Group.Brightness;
    if ((Group.Looks & LooksLit) != 0)
    {
        const float3 Normal = normalize(cross(Constants.Up, Constants.Right) + (Right * Corner.x + Up * Corner.y) * 0.8);
        Light = GetLight(Position, Normal) * Constants.Exposure.Exposure;
    }

    // Close to the eye it fades, else the picture would jump as it passes
    if (Scene.Orthographic == 0)
    {
        Color.a *= saturate((dot(Middle, Scene.ViewForward) - Constants.NearClip) / max(Size, 1.0));
    }
    Output.Color = float4(Color.rgb * Light, Color.a);
    Output.Fog = 0.0;
    if (Scene.FogLoss > 0.0 && Scene.Orthographic == 0)
    {
        const float Away = max(length(Position), 1e-3);
        const float Clear = exp(-Scene.FogLoss * CrossLayer(Scene.FogAbove, Position.z / Away, Away, Scene.FogHeight));
        const float3 Around = 0.5 * (Scene.AmbientSky + Scene.AmbientGround) + Scene.SunLight / (4.0 * Pi);
        Output.Color.rgb *= Clear;
        Output.Fog = Scene.FogColor * Around * ((1.0 - Clear) * Constants.Exposure.Exposure);
    }
    return Output;
}

[shader("fragment")]
float4 FragmentMain(FParticleOutput Input) : SV_Target
{
    // Nothing of it shows behind a surface, and in front of one it fades in
    FSceneConstants* Scene = Constants.Scene;
    const int2 Pixel = int2(clamp(Input.Position.xy + Scene.Shift, float2(0.0), Scene.PictureSize - 1.0));
    const float Behind = GetAway(DepthMaps[NonUniformResourceIndex(Constants.DepthTexture)].Load(int3(Pixel, 0)));
    const float Shown = saturate((Behind - Input.Away) / max(Input.Softness, 0.1));
    if (Shown <= 0.0)
    {
        discard;
    }
    float4 Color = Input.Color;
    if (Input.Texture != 0)
    {
        float4 Seen = Textures[NonUniformResourceIndex(Input.Texture)].Sample(Input.Place);
        if (Input.Blend > 0.0)
        {
            Seen = lerp(Seen, Textures[NonUniformResourceIndex(Input.Texture)].Sample(Input.NextPlace), Input.Blend);
        }
        Color *= Seen;
    }
    else
    {
        // A soft round dot
        const float2 Aside = Input.Place * 2.0 - 1.0;
        const float Inside = saturate(1.0 - dot(Aside, Aside));
        Color.a *= Inside * Inside;
    }
    Color.a *= Shown;
    const bool bAdds = (Input.Looks & LooksAdded) != 0;
    return float4((Color.rgb + (bAdds ? float3(0.0) : Input.Fog)) * Color.a, bAdds ? 0.0 : Color.a);
}
