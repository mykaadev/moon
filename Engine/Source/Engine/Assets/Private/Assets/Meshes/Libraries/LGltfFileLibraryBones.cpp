#include "Assets/Meshes/Libraries/LGltfFileLibrary.h"

#include "Assets/Meshes/Types/FGltfImport.h"

#include <cgltf.h>

// How far a key may lie from the line between its neighbors and still be left out: 1/1000 of a centimeter, and of a turn or a scale
static constexpr float LocationSlack = 1.0e-3f;
static constexpr float TurnSlack = 1.0e-5f;

// How many keys stand for one second of a curve
static constexpr float CurveKeysPerSecond = 120.0f;

TResult<void> LGltfReaderLibrary::AddSkins(FGltfImport& Import)
{
    Import.bBones = Import.Data->skins_count > 0 || Import.Data->animations_count > 0;
    const int32 NodeCount = static_cast<int32>(Import.Data->nodes_count);
    Import.NodePlaces.SetNum(NodeCount, -1);
    Import.Joints.SetNum(NodeCount, 0);
    Import.Animated.SetNum(NodeCount, 0);
    for (cgltf_size Index = 0; Index < Import.Data->animations_count; ++Index)
    {
        const cgltf_animation& Animation = Import.Data->animations[Index];
        for (cgltf_size Channel = 0; Channel < Animation.channels_count; ++Channel)
        {
            if (const cgltf_node* const Moved = Animation.channels[Channel].target_node; Moved != nullptr)
            {
                Import.Animated[static_cast<int32>(cgltf_node_index(Import.Data, Moved))] = 1;
            }
        }
    }
    for (cgltf_size Index = 0; Index < Import.Data->skins_count; ++Index)
    {
        const cgltf_skin& Source = Import.Data->skins[Index];
        FGltfSkin Skin;
        Skin.FirstBone = Import.Mesh.Bones.Num();
        Skin.BoneCount = static_cast<int32>(Source.joints_count);
        TArray<FMatrix44> Binds;
        for (cgltf_size Joint = 0; Joint < Source.joints_count; ++Joint)
        {
            FMatrix44 Bind = FMatrix44::Identity();
            if (Source.inverse_bind_matrices != nullptr)
            {
                cgltf_accessor_read_float(Source.inverse_bind_matrices, Joint, &Bind.M[0][0], 16);
            }
            Binds.Add(Bind);
            Import.Joints[static_cast<int32>(cgltf_node_index(Import.Data, Source.joints[Joint]))] = 1;
        }

        // The corners go where the first bone takes them at rest. At rest most files place them all by the same matrix
        if (!Binds.IsEmpty())
        {
            FMatrix44 Root;
            cgltf_node_transform_world(Source.joints[0], &Root.M[0][0]);
            Skin.Shape = Root * Binds[0];
        }
        const FMatrix44 FromShape = Skin.Shape.GetAffineInverse();
        for (cgltf_size Joint = 0; Joint < Source.joints_count; ++Joint)
        {
            FMeshBone Bone;
            Bone.Node = static_cast<int32>(cgltf_node_index(Import.Data, Source.joints[Joint]));
            Bone.InverseBind = ToEngineMatrix(Import, Binds[static_cast<int32>(Joint)] * FromShape);
            Import.Mesh.Bones.Add(Bone);
        }
        Import.Skins.Add(Skin);
    }
    Import.SkinBones = Import.Mesh.Bones.Num();

    // Each triangle list of a node can add one more
    cgltf_size Count = static_cast<cgltf_size>(Import.SkinBones);
    for (cgltf_size Index = 0; Import.bBones && Index < Import.Data->nodes_count; ++Index)
    {
        Count += Import.Data->nodes[Index].mesh != nullptr ? Import.Data->nodes[Index].mesh->primitives_count : 0;
    }
    return Count <= FMeshWeights::Whole ? TResult<void>() : MakeError("it has {} bones and moving pieces, and {} are the most.", Count, FMeshWeights::Whole);
}

void LGltfReaderLibrary::AddWeights(FGltfImport& Import, const cgltf_primitive& Primitive, const FGltfSkin& Skin, int32 VertexCount, FStringView Name)
{
    const cgltf_accessor* Joints[2] = {};
    const cgltf_accessor* Shares[2] = {};
    for (cgltf_size Index = 0; Index < Primitive.attributes_count; ++Index)
    {
        const cgltf_attribute& Attribute = Primitive.attributes[Index];
        const bool bJoints = Attribute.type == cgltf_attribute_type_joints;
        if (!bJoints && Attribute.type != cgltf_attribute_type_weights)
        {
            continue;
        }
        if (Attribute.index > 1)
        {
            Import.Mesh.Warnings.AddUnique(FString::Format("Corners of the node '{}' follow more than {} bones; the others are left out.", Name, FMeshWeights::MaxBones));
            continue;
        }
        (bJoints ? Joints : Shares)[Attribute.index] = Attribute.data;
    }
    for (int32 Vertex = 0; Vertex < VertexCount; ++Vertex)
    {
        // The strongest first, so that a corner's last places are free
        TStaticArray<float, FMeshWeights::MaxBones> Found = {};
        TStaticArray<uint16, FMeshWeights::MaxBones> Bones = {};
        int32 Count = 0;
        float Sum = 0.0f;
        for (int32 Set = 0; Set < 2; ++Set)
        {
            cgltf_uint Joint[4] = {};
            float Share[4] = {};
            if (Joints[Set] == nullptr || Shares[Set] == nullptr || !cgltf_accessor_read_uint(Joints[Set], static_cast<cgltf_size>(Vertex), Joint, 4)
                || !cgltf_accessor_read_float(Shares[Set], static_cast<cgltf_size>(Vertex), Share, 4))
            {
                continue;
            }
            for (int32 Index = 0; Index < 4; ++Index)
            {
                if (!(Share[Index] > 0.0f) || Joint[Index] >= static_cast<cgltf_uint>(Skin.BoneCount))
                {
                    continue;
                }
                int32 At = Count++;
                for (; At > 0 && Found[At - 1] < Share[Index]; --At)
                {
                    Found[At] = Found[At - 1];
                    Bones[At] = Bones[At - 1];
                }
                Found[At] = Share[Index];
                Bones[At] = static_cast<uint16>(Skin.FirstBone + static_cast<int32>(Joint[Index]));
                Sum += Share[Index];
            }
        }

        // A corner that names no bone follows the first one, as the rest of its mesh hangs from it
        FMeshWeights Weights;
        Weights.Bones[0] = Count > 0 ? Bones[0] : static_cast<uint16>(Skin.FirstBone);
        uint32 Left = FMeshWeights::Whole;
        for (int32 Index = 1; Index < Count; ++Index)
        {
            const uint32 Share = LMathLibrary::Min(static_cast<uint32>(Found[Index] / Sum * static_cast<float>(FMeshWeights::Whole) + 0.5f), Left);
            Weights.Bones[Index] = Share != 0 ? Bones[Index] : static_cast<uint16>(0);
            Weights.Weights[Index] = static_cast<uint16>(Share);
            Left -= Share;
        }
        Weights.Weights[0] = static_cast<uint16>(Left);
        Import.Mesh.Weights.Add(Weights);
    }
}

void LGltfReaderLibrary::AddRigidWeights(FGltfImport& Import, int32 NodeIndex, const FMatrix44& World, int32 VertexCount)
{
    // All corners follow the node, wherever something moves it
    FMeshBone Bone;
    Bone.Node = NodeIndex;
    Bone.InverseBind = ToEngineMatrix(Import, World.GetAffineInverse());
    FMeshWeights Weights;
    Weights.Bones[0] = static_cast<uint16>(Import.Mesh.Bones.Num());
    Weights.Weights[0] = static_cast<uint16>(FMeshWeights::Whole);
    Import.Mesh.Bones.Add(Bone);
    for (int32 Vertex = 0; Vertex < VertexCount; ++Vertex)
    {
        Import.Mesh.Weights.Add(Weights);
    }
}

void LGltfReaderLibrary::FinishBones(FGltfImport& Import)
{
    FMeshData& Mesh = Import.Mesh;
    for (int32 Index = 0; Index < Import.SkinBones; ++Index)
    {
        FMeshBone& Bone = Mesh.Bones[Index];
        Bone.Node = Import.NodePlaces[Bone.Node];
        if (Bone.Node < 0)
        {
            Bone.InverseBind = FMatrix44::Identity();
            Mesh.Warnings.AddUnique("A bone is not in the scene of the file, so what follows it does not move.");
        }
    }
    TArray<uint8> Used;
    Used.SetNum(Mesh.Bones.Num(), 0);
    for (const FMeshWeights& Weights : Mesh.Weights)
    {
        for (int32 Index = 0; Index < FMeshWeights::MaxBones; ++Index)
        {
            if (Weights.Weights[Index] != 0)
            {
                Used[Weights.Bones[Index]] = 1;
            }
        }
    }

    // Several skins can hold the same bone, which then counts once
    TArray<FMeshBone> Bones;
    TArray<uint16> Places;
    for (int32 Index = 0; Index < Mesh.Bones.Num(); ++Index)
    {
        const FMeshBone& Bone = Mesh.Bones[Index];
        int32 Place = Used[Index] == 0 ? 0 : Bones.IndexOfByPredicate([&Bone](const FMeshBone& Other)
        {
            return Other.Node == Bone.Node && AreClose(Other.InverseBind, Bone.InverseBind);
        });
        if (Place == IndexNone)
        {
            Place = Bones.Num();
            Bones.Add(Bone);
        }
        Places.Add(static_cast<uint16>(Place));
    }
    Mesh.Bones = MoveTemp(Bones);
    TArray<uint8> Boxed;
    Boxed.SetNum(Mesh.Bones.Num(), 0);
    for (int32 Vertex = 0; Vertex < Mesh.Weights.Num(); ++Vertex)
    {
        FMeshWeights& Weights = Mesh.Weights[Vertex];
        for (int32 Index = 0; Index < FMeshWeights::MaxBones; ++Index)
        {
            if (Weights.Weights[Index] == 0)
            {
                continue;
            }
            Weights.Bones[Index] = Places[Weights.Bones[Index]];
            FMeshBone& Bone = Mesh.Bones[Weights.Bones[Index]];
            const FVector Point = Bone.InverseBind.TransformPoint(Mesh.Vertices[Vertex].Position);
            uint8& bBoxed = Boxed[Weights.Bones[Index]];
            Bone.BoundsMin = bBoxed != 0 ? FVector::Min(Bone.BoundsMin, Point) : Point;
            Bone.BoundsMax = bBoxed != 0 ? FVector::Max(Bone.BoundsMax, Point) : Point;
            bBoxed = 1;
        }
    }
}

bool LGltfReaderLibrary::AreClose(const FMatrix44& A, const FMatrix44& B)
{
    for (int32 Column = 0; Column < 4; ++Column)
    {
        for (int32 Row = 0; Row < 4; ++Row)
        {
            const float Slack = Column < 3 ? TurnSlack : LocationSlack;
            if (LMathLibrary::Abs(A.M[Column][Row] - B.M[Column][Row]) > Slack * LMathLibrary::Max(1.0f, LMathLibrary::Abs(A.M[Column][Row])))
            {
                return false;
            }
        }
    }
    return true;
}

void LGltfReaderLibrary::AddClips(FGltfImport& Import)
{
    for (cgltf_size Index = 0; Index < Import.Data->animations_count; ++Index)
    {
        const cgltf_animation& Source = Import.Data->animations[Index];
        FMeshClip Clip;
        Clip.Name = Source.name != nullptr && Source.name[0] != '\0' ? FString(Source.name) : FString::Format("Clip {}", Index + 1);

        // It starts with its first key, also when the file counts from another time
        float Start = LMathLibrary::MaxFloat;
        float End = 0.0f;
        for (cgltf_size Channel = 0; Channel < Source.channels_count; ++Channel)
        {
            const cgltf_accessor* const Times = Source.channels[Channel].sampler->input;
            float First = 0.0f;
            float Last = 0.0f;
            if (Times->count > 0 && cgltf_accessor_read_float(Times, 0, &First, 1) && cgltf_accessor_read_float(Times, Times->count - 1, &Last, 1))
            {
                Start = LMathLibrary::Min(Start, First);
                End = LMathLibrary::Max(End, Last);
            }
        }
        for (cgltf_size Channel = 0; Channel < Source.channels_count; ++Channel)
        {
            AddChannel(Import, Source.channels[Channel], Start, Clip);
        }
        if (Clip.Tracks.IsEmpty())
        {
            Import.Mesh.Warnings.AddUnique(FString::Format("The animation '{}' moves no node of the scene, so it is left out.", Clip.Name));
            continue;
        }
        Clip.Length = LMathLibrary::Max(End - Start, 0.0f);
        Import.Mesh.Clips.Add(MoveTemp(Clip));
    }
}

void LGltfReaderLibrary::AddChannel(FGltfImport& Import, const cgltf_animation_channel& Channel, float Start, FMeshClip& Clip)
{
    if (Channel.target_path == cgltf_animation_path_type_weights)
    {
        Import.Mesh.Warnings.AddUnique("The file changes the shape of faces or other parts by themselves (morph targets). That is left out.");
        return;
    }
    const int32 Node = Channel.target_node != nullptr ? Import.NodePlaces[static_cast<int32>(cgltf_node_index(Import.Data, Channel.target_node))] : -1;
    const bool bTurn = Channel.target_path == cgltf_animation_path_type_rotation;
    const int32 Parts = bTurn ? 4 : 3;
    if (Node < 0 || Channel.target_path == cgltf_animation_path_type_invalid)
    {
        return;
    }
    TArray<float> Times;
    TArray<TStaticArray<float, 4>> Values;
    ReadKeys(*Channel.sampler, Parts, Start, bTurn, Times, Values);
    if (Times.IsEmpty())
    {
        return;
    }
    FMeshTrack* Track = Clip.Tracks.FindByPredicate([Node](const FMeshTrack& Each) { return Each.Node == Node; });
    if (Track == nullptr)
    {
        Track = &Clip.Tracks.Emplace();
        Track->Node = Node;
    }
    if (bTurn)
    {
        TArray<FQuat> Rotations;
        for (const TStaticArray<float, 4>& Value : Values)
        {
            Rotations.Add(ToEngineRotation(Value[0], Value[1], Value[2], Value[3]));
        }
        DropKeys(Times, Rotations, [](const FQuat& A, const FQuat& B, const FQuat& Key, float Alpha) { return FQuat::Slerp(A, B, Alpha).Equals(Key, TurnSlack); });
        Track->RotationTimes = MoveTemp(Times);
        Track->Rotations = MoveTemp(Rotations);
        return;
    }
    const bool bPlace = Channel.target_path == cgltf_animation_path_type_translation;
    const float Slack = bPlace ? LocationSlack : TurnSlack;
    TArray<FVector> Vectors;
    for (const TStaticArray<float, 4>& Value : Values)
    {
        // A scale has no direction, so its numbers only change places
        Vectors.Add(bPlace ? ToEngine(FVector(Value[0], Value[1], Value[2]), Import.UnitsPerMeter) : FVector(Value[2], Value[0], Value[1]));
    }
    DropKeys(Times, Vectors, [Slack](const FVector& A, const FVector& B, const FVector& Key, float Alpha) { return (A + (B - A) * Alpha).Equals(Key, Slack); });
    (bPlace ? Track->LocationTimes : Track->ScaleTimes) = MoveTemp(Times);
    (bPlace ? Track->Locations : Track->Scales) = MoveTemp(Vectors);
}

void LGltfReaderLibrary::ReadKeys(const cgltf_animation_sampler& Sampler, int32 Parts, float Start, bool bTurn, TArray<float>& OutTimes, TArray<TStaticArray<float, 4>>& OutValues)
{
    const bool bCurve = Sampler.interpolation == cgltf_interpolation_type_cubic_spline;
    const auto Read = [&Sampler, Parts, bCurve](cgltf_size Key, cgltf_size Place)
    {
        TStaticArray<float, 4> Value = {};
        cgltf_accessor_read_float(Sampler.output, bCurve ? Key * 3 + Place : Key, Value.GetData(), static_cast<cgltf_size>(Parts));
        return Value;
    };
    const auto Add = [&OutTimes, &OutValues, bTurn](float Time, TStaticArray<float, 4> Value)
    {
        if (bTurn)
        {
            const float Length = LMathLibrary::Sqrt(Value[0] * Value[0] + Value[1] * Value[1] + Value[2] * Value[2] + Value[3] * Value[3]);
            for (float& Part : Value)
            {
                Part = Length > 0.0f ? Part / Length : 0.0f;
            }
            Value[3] = Length > 0.0f ? Value[3] : 1.0f;
        }
        OutTimes.Add(Time);
        OutValues.Add(Value);
    };
    for (cgltf_size Key = 0; Key < Sampler.input->count; ++Key)
    {
        float Time = 0.0f;
        cgltf_accessor_read_float(Sampler.input, Key, &Time, 1);
        Time -= Start;
        if (!OutTimes.IsEmpty() && Time <= OutTimes.Last())
        {
            continue;
        }
        const TStaticArray<float, 4> Value = Read(Key, 1);
        if (Key > 0 && Sampler.interpolation == cgltf_interpolation_type_step)
        {
            // It stays until the next key, and then jumps
            Add(Time, Read(Key - 1, 1));
        }
        else if (Key > 0 && bCurve)
        {
            // Short straight parts along the curve through both keys
            const float From = OutTimes.Last();
            const float Room = Time - From;
            const TStaticArray<float, 4> Before = Read(Key - 1, 1);
            const TStaticArray<float, 4> Leaves = Read(Key - 1, 2);
            const TStaticArray<float, 4> Arrives = Read(Key, 0);
            const int32 Steps = LMathLibrary::Max(static_cast<int32>(Room * CurveKeysPerSecond + 0.999f), 1);
            for (int32 Step = 1; Step < Steps; ++Step)
            {
                const float T = static_cast<float>(Step) / static_cast<float>(Steps);
                const float T2 = T * T;
                const float T3 = T2 * T;
                TStaticArray<float, 4> Point = {};
                for (int32 Part = 0; Part < Parts; ++Part)
                {
                    Point[Part] = (2.0f * T3 - 3.0f * T2 + 1.0f) * Before[Part] + (T3 - 2.0f * T2 + T) * Room * Leaves[Part] + (3.0f * T2 - 2.0f * T3) * Value[Part]
                        + (T3 - T2) * Room * Arrives[Part];
                }
                Add(From + Room * T, Point);
            }
        }
        Add(Time, Value);
    }
}

FMatrix44 LGltfReaderLibrary::ToEngineMatrix(const FGltfImport& Import, const FMatrix44& Matrix)
{
    const FVector Columns[4] = {ToEngine(Matrix.GetColumn(2), 1.0f), ToEngine(-Matrix.GetColumn(0), 1.0f), ToEngine(Matrix.GetColumn(1), 1.0f),
        ToEngine(Matrix.GetColumn(3), Import.UnitsPerMeter)};
    FMatrix44 Result = FMatrix44::Identity();
    for (int32 Column = 0; Column < 4; ++Column)
    {
        Result.M[Column][0] = Columns[Column].X;
        Result.M[Column][1] = Columns[Column].Y;
        Result.M[Column][2] = Columns[Column].Z;
    }
    return Result;
}

FQuat LGltfReaderLibrary::ToEngineRotation(float X, float Y, float Z, float W)
{
    // The engine's axes are a mirror image of glTF's, so the axis moves with them and the turn goes the other way
    const FVector Axis = ToEngine(FVector(X, Y, Z), -1.0f);
    return FQuat(Axis.X, Axis.Y, Axis.Z, W).GetNormalized();
}
