// The corners of meshes that follow a pose, moved by their bones before anything of the frame is drawn

import Common;

// Which bones move a corner and how much, two numbers of 16 bits in each: the strongest first
struct FCornerWeights
{
    uint Bones[4];
    uint Weights[4];
};

struct FPosingConstants
{
    FCornerWeights* Weights;

    // The corners at rest: three numbers for each position, and AttributeSize for the rest
    float* RestPositions;
    float* RestAttributes;

    // Three rows for each bone, from the space of the mesh at rest to that of the mesh in the pose
    float4* Bones;

    // The corners in the pose, and where they were in the frame before
    float* Positions;
    float* Attributes;
    float* LastPositions;

    uint CornerCount;

    // How many of them have a place in Before
    uint BeforeCount;

    // Where the corners are when no bones move them: a position, a normal and a tangent for each. Null for bones
    float* Given;

    // Where the first corners were placed in the frame before: in Positions, or in those of a copy with more or fewer corners
    float* Before;
};

[[vk::push_constant]]
ConstantBuffer<FPosingConstants> Constants;

// How many numbers a corner has besides its position: the normal, the tangent, its sign and the texture coordinate
static const uint AttributeSize = 9;

// What the weights of a corner that follows bones add up to
static const float WholeWeight = 65535.0;

float3 ReadThree(float* Numbers, uint First)
{
    return float3(Numbers[First], Numbers[First + 1], Numbers[First + 2]);
}

void WriteThree(float* Numbers, uint First, float3 Value)
{
    Numbers[First] = Value.x;
    Numbers[First + 1] = Value.y;
    Numbers[First + 2] = Value.z;
}

// Value at length 1, or as it is when it has none
float3 ToUnit(float3 Value)
{
    const float Squared = dot(Value, Value);
    return Squared > 1e-20 ? Value / sqrt(Squared) : Value;
}

// Puts a corner where it is now, and keeps where it was in the frame before
void PlaceCorner(uint Corner, float3 Position, float3 Normal, float3 Tangent)
{
    const uint Place = Corner * 3;
    WriteThree(Constants.LastPositions, Place, Corner < Constants.BeforeCount ? ReadThree(Constants.Before, Place) : Position);
    WriteThree(Constants.Positions, Place, Position);
    const uint First = Corner * AttributeSize;
    WriteThree(Constants.Attributes, First, Normal);
    WriteThree(Constants.Attributes, First + 3, Tangent);
    for (uint Same = 6; Same < AttributeSize; ++Same)
    {
        Constants.Attributes[First + Same] = Constants.RestAttributes[First + Same];
    }
}

[shader("compute")]
[numthreads(64, 1, 1)]
void PoseMain(uint3 Thread : SV_DispatchThreadID)
{
    const uint Corner = Thread.x;
    if (Corner >= Constants.CornerCount)
    {
        return;
    }

    if (Constants.Given != nullptr)
    {
        const uint From = Corner * 9;
        PlaceCorner(Corner, ReadThree(Constants.Given, From), ReadThree(Constants.Given, From + 3), ReadThree(Constants.Given, From + 6));
        return;
    }

    // The bones' matrices, each as much as it weighs. A corner without bones stays where it is
    float4 Rows[3] = { float4(1.0, 0.0, 0.0, 0.0), float4(0.0, 1.0, 0.0, 0.0), float4(0.0, 0.0, 1.0, 0.0) };
    const FCornerWeights Follows = Constants.Weights[Corner];
    if ((Follows.Weights[0] & 0xFFFF) != 0)
    {
        Rows[0] = float4(0.0);
        Rows[1] = float4(0.0);
        Rows[2] = float4(0.0);
        for (uint Index = 0; Index < 8; ++Index)
        {
            const uint Shift = (Index & 1) * 16;
            const uint Weight = (Follows.Weights[Index >> 1] >> Shift) & 0xFFFF;
            if (Weight == 0)
            {
                break;
            }
            const uint Bone = ((Follows.Bones[Index >> 1] >> Shift) & 0xFFFF) * 3;
            const float Share = float(Weight) / WholeWeight;
            Rows[0] += Constants.Bones[Bone] * Share;
            Rows[1] += Constants.Bones[Bone + 1] * Share;
            Rows[2] += Constants.Bones[Bone + 2] * Share;
        }
    }

    const uint Place = Corner * 3;
    const float4 Rest = float4(ReadThree(Constants.RestPositions, Place), 1.0);
    const float3 Position = float3(dot(Rows[0], Rest), dot(Rows[1], Rest), dot(Rows[2], Rest));

    // A normal stays square to its surface under an uneven scale too; a tangent lies along it
    const uint First = Corner * AttributeSize;
    const float3 Normal = ReadThree(Constants.RestAttributes, First);
    const float3 Tangent = ReadThree(Constants.RestAttributes, First + 3);
    const float3 Turned = float3(dot(cross(Rows[1].xyz, Rows[2].xyz), Normal), dot(cross(Rows[2].xyz, Rows[0].xyz), Normal),
                                 dot(cross(Rows[0].xyz, Rows[1].xyz), Normal));
    PlaceCorner(Corner, Position, ToUnit(Turned),
                ToUnit(float3(dot(Rows[0].xyz, Tangent), dot(Rows[1].xyz, Tangent), dot(Rows[2].xyz, Tangent))));
}
