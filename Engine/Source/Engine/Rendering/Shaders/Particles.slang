// The particles of effects: squares that face the eye or a way of their own, or bands from one to the next, lit by the scene or by themselves, soft where they meet it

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

    // The way it is stretched or faces, folded onto a square, and how far it is stretched in 256ths of its size; then its emitter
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

    // The bits of LooksLit, LooksAdded, LooksBlended, LooksFacing and LooksRibbon
    uint Looks;

    // The width for each centimeter of height, the brightness of its own light, and how far it fades into surfaces
    float Aspect;
    float Brightness;
    float Softness;

    // How far into a surface they still show, 0 for those that lie on none, and how close to the eye they are left out
    float Lift;
    float Nearest;
};

static const uint LooksLit = 1;
static const uint LooksAdded = 2;
static const uint LooksBlended = 4;
static const uint LooksFacing = 8;

// A band goes from each particle to the one that its stretch says is so many places further; none goes from one with 0. Along is then the way
// of the band, or the way across it for one that faces a way, and TurnAndFrame the place on the texture in 65536ths
static const uint LooksRibbon = 16;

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

    // For one that lies on a surface: how far the eye is above it and how far into the surface it shows, in centimeters; 0 for others
    nointerpolation float2 Above : ABOVE;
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
    FParticle Particle = Constants.Particles[Index];
    const FParticleGroup Group = Constants.Groups[Particle.StretchAndGroup >> 16];
    const bool bRibbon = (Group.Looks & LooksRibbon) != 0;
    float3 Band = 0.0;
    if (bRibbon)
    {
        const uint Further = Particle.StretchAndGroup & 0xFFFF;
        if (Further == 0)
        {
            return FParticleOutput();
        }
        const FParticle Next = Constants.Particles[Index + Further];
        Band = Next.Position - Particle.Position;
        if (Corner.y > 0.0)
        {
            Particle = Next;
        }
    }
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

    // Close to the eye it fades, else the picture would jump as it passes. What does not show is not drawn at all
    if (Scene.Orthographic == 0)
    {
        Color.a *= saturate((dot(Middle, Scene.ViewForward) - Constants.NearClip - Group.Nearest) / max(Size, 1.0));
    }
    if (Color.a <= 0.0 && !bRibbon)
    {
        return FParticleOutput();
    }

    // Its own right and up: turned as it faces the eye or a way of its own, or up along the way it is stretched
    float3 Right = Constants.Right;
    float3 Up = Constants.Up;
    float Longer = 1.0;
    float3 Facing = cross(Constants.Up, Constants.Right);
    const float Stretch = float(Particle.StretchAndGroup & 0xFFFF) / 256.0;
    const bool bFaces = (Group.Looks & LooksFacing) != 0;
    if (bRibbon)
    {
        // Both pieces that meet at a particle have the same way across there, so no gap shows
        const float3 ToEye = Scene.Orthographic != 0 ? -Scene.ViewForward : normalize(-Middle);
        const float3 Across = bFaces ? Unfold(Particle.Along) : cross(Unfold(Particle.Along), ToEye);
        const float Width = length(Across);
        Right = Width > 1e-3 ? Across / Width : Constants.Right;
        Facing = bFaces ? normalize(cross(Right, Band) + float3(0.0, 0.0, 1e-6)) : Facing;
        Up = 0.0;
    }
    else if (Stretch > 0.0 && !bFaces)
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
        if (bFaces)
        {
            // The same start as FRenderParticle::FindTurn has
            Facing = Unfold(Particle.Along);
            const float3 Start = abs(Facing.x) < 0.9 ? float3(1.0, 0.0, 0.0) : float3(0.0, 0.0, 1.0);
            Up = normalize(Start - Facing * dot(Start, Facing));
            Right = cross(Facing, Up);
            Longer += Stretch;
        }
        const float Turn = float(Particle.TurnAndFrame & 0xFFFF) * (2.0 * Pi / 65536.0);
        const float Cosine = cos(Turn);
        const float Sine = sin(Turn);
        const float3 Turned = Right * Cosine + Up * Sine;
        Up = Up * Cosine - Right * Sine;
        Right = Turned;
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
    if (bRibbon)
    {
        // Without a texture it is soft across, as the dot is around
        const float Along = float(Particle.TurnAndFrame >> 16) + float(Particle.TurnAndFrame & 0xFFFF) / 65536.0;
        Output.Place = float2(Group.Texture != 0 ? Along : 0.5, OnPicture.x);
        Output.NextPlace = Output.Place;
    }
    Output.Blend = (Group.Looks & LooksBlended) != 0 ? float((Particle.TurnAndFrame >> 16) & 0xFF) / 256.0 : 0.0;
    Output.Softness = Group.Softness;

    // The scene's depth is of the middle of a pixel, so far away a surface seems uneven by the size of one
    const float Height = abs(dot(Scene.Orthographic != 0 ? Scene.ViewForward : Middle, Facing));
    Output.Above = Group.Lift > 0.0 ? float2(Height, Group.Lift + 2.0 * Least) : float2(0.0);
    Output.Texture = Group.Texture;
    Output.Looks = Group.Looks;

    // One that faces the eye is lit as a ball is: the corners face aside. One that faces a way of its own is lit as the flat thing it is
    float3 Light = Group.Brightness;
    if ((Group.Looks & LooksLit) != 0)
    {
        const bool bBehind = dot(Facing, Scene.Orthographic != 0 ? -Scene.ViewForward : -Middle) < 0.0;
        const float3 Normal = bFaces ? (bBehind ? -Facing : Facing) : normalize(Facing + (Right * Corner.x + Up * Corner.y) * 0.8);
        Light = GetLight(Position, Normal) * Constants.Exposure.Exposure;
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
    // Nothing of it shows behind a surface, and in front of one it fades in. One that lies on a surface shows until it is Lift below it,
    // measured straight down, as at a low angle a little height is a long way for the eye
    FSceneConstants* Scene = Constants.Scene;
    const int2 Pixel = int2(clamp(Input.Position.xy + Scene.Shift, float2(0.0), Scene.PictureSize - 1.0));
    const float Behind = GetAway(DepthMaps[NonUniformResourceIndex(Constants.DepthTexture)].Load(int3(Pixel, 0)));
    float Shown = saturate((Behind - Input.Away) / max(Input.Softness, 0.1));
    if (Input.Above.y > 0.0)
    {
        const float Under = (Input.Away - Behind) * Input.Above.x / (Scene.Orthographic == 0 ? max(Input.Away, 1e-3) : 1.0);
        Shown = saturate(2.0 - 2.0 * Under / Input.Above.y);
    }
    if (Shown <= 0.0)
    {
        discard;
    }
    float4 Color = Input.Color;
    if (Input.Texture != 0)
    {
        float4 Seen = (Input.Looks & LooksRibbon) != 0 ? WrappedTextures[NonUniformResourceIndex(Input.Texture)].Sample(Input.Place)
                                                       : Textures[NonUniformResourceIndex(Input.Texture)].Sample(Input.Place);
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
