#include "Assets/Materials/Types/FMaterial.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Rendering/MaterialGraphs/Libraries/LMaterialGraphsLibrary.h"
#include "Rendering/MaterialGraphs/Objects/MMaterialWriter.h"
#include "Rendering/MaterialGraphs/Objects/MSceneValuePlaces.h"
#include "Rendering/MaterialGraphs/Types/FMaterialGraph.h"
#include "Rendering/MaterialGraphs/Types/FMaterialPreviews.h"
#include "Rendering/MaterialGraphs/Types/MaterialNodes.h"
#include "Rendering/Objects/MShaderCompile.h"
#include "Rendering/Objects/MShaderReloader.h"
#include "Rendering/Types/FShaderStructs.h"
#include "World/Scenes/Libraries/LSceneValuesLibrary.h"

#include <chrono>
#include <doctest/doctest.h>
#include <thread>

/** Adds a node that holds Value to Graph and gives its id, which is Id */
template <typename ValueType>
static FString AddNode(FMaterialGraph& Graph, FStringView Id, const ValueType& Value)
{
    FMaterialGraphNode& Node = Graph.Nodes.Emplace();
    Node.Id = FString(Id);
    Node.Value = Value;
    return Node.Id;
}

/** Links Out of From to In of To */
static void AddLink(FMaterialGraph& Graph, FStringView From, FStringView Out, FStringView To, FStringView In)
{
    FGraphLink& Link = Graph.Links.Emplace();
    Link.From = FString(From);
    Link.Out = FString(Out);
    Link.To = FString(To);
    Link.In = FString(In);
}

#if !ENGINE_BUILD_SHIPPING
/** Runs the shader compiler over Text; what is wrong with it, or nothing */
static FString Compile(FStringView Text)
{
    const FString Name = LPathLibrary::Combine(
        LFileSystemLibrary::GetTempDirectory(), FString::Format("moon-test-{}", std::chrono::steady_clock::now().time_since_epoch().count()));
    const FString Source = Name + ".slang";
    REQUIRE(LFileSystemLibrary::WriteTextFile(Source, Text).IsOk());
    TResult<TUniquePtr<MShaderCompile>> Started = MShaderCompile::Start(
        MShaderReloader::GetEngineCompiler(), MShaderReloader::GetEngineShaderDirectory(), Source, Name + ".spv");
    REQUIRE(Started.IsOk());
    TOptional<TResult<TArray<uint32>>> Spirv;
    for (int32 Try = 0; Try < 6000 && !Spirv.IsSet(); ++Try)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        Spirv = (*Started)->TakeResult();
    }
    (void)LFileSystemLibrary::DeleteFile(Source);
    REQUIRE(Spirv.IsSet());
    return Spirv->IsError() ? Spirv->GetError().Message : FString();
}
#endif

TEST_CASE("Rendering - a number of a material graph changes without a new shader")
{
    FMaterialGraph Graph = FMaterialGraph::MakeNew();
    const FMaterialCode Before = MMaterialWriter::Write(Graph);
    CHECK(Before.Problems.IsEmpty());
    FMaterialColorNode Red;
    Red.Name = "Color";
    Red.Value = FColor(255, 0, 0, 255);
    Graph.Nodes[0].Value = Red;
    const FMaterialCode After = MMaterialWriter::Write(Graph);
    CHECK(After.Text == Before.Text);
    CHECK_FALSE(After.Numbers == Before.Numbers);

    // A material changes the value that has the name, and no other
    FMaterialValue Blue;
    Blue.Name = "Color";
    Blue.Kind = EMaterialValueKind::Color;
    Blue.Color = FColor(0, 0, 255, 255);
    TArray<TSharedPtr<class ATextureAsset>> Textures;
    MSceneValuePlaces Places;
    const TArray<float> Numbers = LMaterialGraphsLibrary::MakeNumbers(After, TArrayView<const FMaterialValue>(&Blue, 1), Places, {}, Textures);
    const FMaterialSlot* const Slot = After.Slots.FindByPredicate([](const FMaterialSlot& Each) { return Each.Value.Name == "Color"; });
    REQUIRE(Slot != nullptr);
    CHECK(Numbers[Slot->Place] == 0.0f);
    CHECK(Numbers[Slot->Place + 2] == 1.0f);
}

TEST_CASE("Rendering - a material graph says which node keeps it from being drawn")
{
    FMaterialGraph Graph = FMaterialGraph::MakeNew();
    AddNode(Graph, "Add", FMaterialAddNode());
    AddLink(Graph, "Add", "Result", "Surface", "Metallic");
    AddLink(Graph, "Add", "Result", "Add", "First");
    FMaterialCode Code = MMaterialWriter::Write(Graph);
    REQUIRE(Code.Problems.Num() == 1);
    CHECK(Code.Problems[0].Part == "Add");

    // Two numbers do not fit where one goes
    Graph.Links.Pop();
    AddNode(Graph, "Place", FMaterialTexturePlaceNode());
    AddLink(Graph, "Place", "Place", "Add", "First");
    Code = MMaterialWriter::Write(Graph);
    REQUIRE(Code.Problems.Num() == 1);
    CHECK(Code.Problems[0].Part == "Surface");

    CHECK(MMaterialWriter::Write(FMaterialGraph()).Problems.Num() == 1);
}

#if !ENGINE_BUILD_SHIPPING
TEST_CASE("Rendering - the code of every node of a material graph compiles")
{
    // A chain through all of them, whose place on the image depends on more nodes
    FMaterialGraph Graph;
    AddNode(Graph, "Surface", FMaterialSurfaceNode());
    AddNode(Graph, "Color", FMaterialColorNode());
    AddNode(Graph, "Number", FMaterialNumberNode());
    AddNode(Graph, "Image", FMaterialImageNode());
    AddNode(Graph, "NormalImage", FMaterialNormalImageNode());
    AddNode(Graph, "TexturePlace", FMaterialTexturePlaceNode());
    AddNode(Graph, "WorldPlace", FMaterialWorldPlaceNode());
    AddNode(Graph, "Facing", FMaterialFacingNode());
    AddNode(Graph, "Distance", FMaterialDistanceNode());
    AddNode(Graph, "Time", FMaterialTimeNode());
    AddNode(Graph, "Noise", FMaterialNoiseNode());
    AddNode(Graph, "FlatNoise", FMaterialNoiseNode());
    AddNode(Graph, "Edge", FMaterialEdgeNode());
    AddNode(Graph, "Add", FMaterialAddNode());
    AddNode(Graph, "Subtract", FMaterialSubtractNode());
    AddNode(Graph, "Multiply", FMaterialMultiplyNode());
    AddNode(Graph, "Divide", FMaterialDivideNode());
    AddNode(Graph, "DivideOne", FMaterialDivideNode());
    AddNode(Graph, "Power", FMaterialPowerNode());
    AddNode(Graph, "Mix", FMaterialMixNode());
    AddNode(Graph, "Clamp", FMaterialClampNode());
    AddNode(Graph, "OneMinus", FMaterialOneMinusNode());
    AddNode(Graph, "Sine", FMaterialSineNode());
    AddNode(Graph, "Remap", FMaterialRemapNode());
    AddNode(Graph, "RemapThree", FMaterialRemapNode());
    AddNode(Graph, "Step", FMaterialStepNode());
    AddNode(Graph, "StepThree", FMaterialStepNode());
    AddNode(Graph, "Split", FMaterialSplitNode());
    AddNode(Graph, "Join", FMaterialJoinNode());
    AddLink(Graph, "Time", "Seconds", "Sine", "Value");
    AddLink(Graph, "Sine", "Result", "Join", "X");
    AddLink(Graph, "WorldPlace", "Place", "Split", "Value");
    AddLink(Graph, "Split", "Z", "Join", "Y");
    AddLink(Graph, "Join", "Two", "TexturePlace", "Offset");
    AddLink(Graph, "TexturePlace", "Place", "Image", "Place");
    AddLink(Graph, "TexturePlace", "Place", "NormalImage", "Place");
    AddLink(Graph, "NormalImage", "Normal", "Surface", "Normal");
    AddLink(Graph, "Image", "Color", "Multiply", "First");
    AddLink(Graph, "Color", "Color", "Multiply", "Second");
    AddLink(Graph, "Multiply", "Result", "Add", "First");
    AddLink(Graph, "Facing", "Way", "Add", "Second");
    AddLink(Graph, "Add", "Result", "Divide", "First");
    AddLink(Graph, "Divide", "Result", "Power", "Value");
    AddLink(Graph, "Power", "Result", "Clamp", "Value");
    AddLink(Graph, "Clamp", "Result", "OneMinus", "Value");
    AddLink(Graph, "OneMinus", "Result", "RemapThree", "Value");
    AddLink(Graph, "RemapThree", "Result", "StepThree", "Value");
    AddLink(Graph, "StepThree", "Result", "Mix", "First");
    AddLink(Graph, "Noise", "Result", "Mix", "Share");
    AddLink(Graph, "Mix", "Result", "Surface", "Color");
    AddLink(Graph, "Distance", "Distance", "DivideOne", "First");
    AddLink(Graph, "DivideOne", "Result", "Remap", "Value");
    AddLink(Graph, "Remap", "Result", "Step", "Value");
    AddLink(Graph, "Step", "Result", "Subtract", "First");
    AddLink(Graph, "Number", "Number", "Subtract", "Second");
    AddLink(Graph, "Subtract", "Result", "Surface", "Roughness");
    AddLink(Graph, "TexturePlace", "Place", "FlatNoise", "Place");
    AddLink(Graph, "FlatNoise", "Result", "Surface", "Metallic");
    AddLink(Graph, "Edge", "Result", "Surface", "GlowStrength");
    AddLink(Graph, "Image", "Alpha", "Surface", "Occlusion");

    // Whole, with holes and as glass
    const FMaterialCode Whole = MMaterialWriter::Write(Graph);
    AddLink(Graph, "Step", "Result", "Surface", "Opacity");
    const FMaterialCode Holes = MMaterialWriter::Write(Graph);
    FMaterialSurfaceNode Look;
    Look.bGlass = true;
    Graph.Nodes.FindByPredicate([](const FMaterialGraphNode& Each) { return Each.Id == "Surface"; })->Value = Look;
    const FMaterialCode Glass = MMaterialWriter::Write(Graph);
    CHECK((!Whole.bHoles && Holes.bHoles && Holes.bHolesMove && !Glass.bHoles));
    CHECK(Glass.Kind == EMaterialKind::Glass);
    for (const FMaterialCode* const Code : {&Whole, &Holes, &Glass})
    {
        for (const FGraphProblem& Problem : Code->Problems)
        {
            FAIL_CHECK(Problem.Part.GetCStr(), ": ", Problem.Message.GetCStr());
        }
        const FString Wrong = Compile(Code->Text);
        CHECK_MESSAGE(Wrong.IsEmpty(), Wrong.GetCStr());
    }
}
#endif

TEST_CASE("Rendering - a material reads the values of the scene, and its holes say which ones they follow")
{
    FMaterialGraph Graph;
    AddNode(Graph, "Surface", FMaterialSurfaceNode());
    FMaterialSceneValueNode Value;
    Value.Name = "Paint";
    Value.Kind = ESceneValueKind::Color;
    AddNode(Graph, "Paint", Value);
    Value.Name = "There";
    Value.Kind = ESceneValueKind::Number;
    AddNode(Graph, "There", Value);
    Value.Name = "Way";
    Value.Kind = ESceneValueKind::Vector;
    AddNode(Graph, "Way", Value);
    AddLink(Graph, "Paint", "Value", "Surface", "Color");
    AddLink(Graph, "There", "Value", "Surface", "Opacity");
    AddLink(Graph, "Way", "Value", "Surface", "Glow");
    const FMaterialCode Code = MMaterialWriter::Write(Graph);
    CHECK(Code.Problems.IsEmpty());
    CHECK((Code.bHoles && !Code.bHolesMove));
    CHECK(Code.HoleValues == TArray<FString>({FString("There")}));
#if !ENGINE_BUILD_SHIPPING
    const FString Wrong = Compile(Code.Text);
    CHECK_MESSAGE(Wrong.IsEmpty(), Wrong.GetCStr());
#endif

    // The material finds what the scene has. What no material reads is left out, and what the scene lacks says so
    MSceneValuePlaces Places;
    TArray<TSharedPtr<class ATextureAsset>> Textures;
    const TArray<float> Numbers = LMaterialGraphsLibrary::MakeNumbers(Code, {}, Places, {}, Textures);
    const FVector Way(1.0f, 2.0f, 3.0f);
    const TUniquePtr<MWorld> World = MWorld::Create();
    LSceneValuesLibrary::Set(*World, "Unread", 5.0f);
    LSceneValuesLibrary::Set(*World, "Way", 7.0f);
    LSceneValuesLibrary::Set(*World, "Way", Way);
    const TArray<FSceneValue> Values = LSceneValuesLibrary::GetAll(*World);
    const TArray<FDrawSceneValue> Arranged = Places.Arrange(Values);
    CHECK(Arranged.Num() == 3);
    for (const FMaterialSlot& Slot : Code.Slots)
    {
        if (!Slot.SceneValue.IsEmpty())
        {
            const FDrawSceneValue& Read = Arranged[static_cast<int32>(Numbers[Slot.Place])];
            CHECK((Read.bGiven != 0) == (Slot.SceneValue == "Way"));
            CHECK(Read.Value == (Slot.SceneValue == "Way" ? Way : FVector()));
        }
    }
}

TEST_CASE("Rendering - a material becomes a graph with the same values")
{
    FMaterial Simple;
    Simple.Color = FColor(200, 80, 60, 255);
    Simple.Roughness = 0.4f;
    Simple.EmissiveStrength = 200.0f;
    Simple.ColorMap = FAssetId::FromHash(1);
    Simple.NormalMap = FAssetId::FromHash(2);
    Simple.OrmMap = FAssetId::FromHash(3);
    const FMaterialCode Code = MMaterialWriter::Write(LMaterialGraphsLibrary::MakeGraph(Simple));
    CHECK(Code.Problems.IsEmpty());

    // What a material changes takes the place of what the graph has
    FMaterialValue Rough;
    Rough.Name = "Roughness";
    Rough.Number = 0.9f;
    const TArray<FMaterialValue> Values = LMaterialGraphsLibrary::GetValues(Code, TArrayView<const FMaterialValue>(&Rough, 1));
    CHECK(Values.Num() == 8);
    CHECK(Values.Contains(Rough));

    // The alpha of the color map still cuts the holes, and is read so that these stay as large far away
    Simple.bCutOut = true;
    const FMaterialCode Holes = MMaterialWriter::Write(LMaterialGraphsLibrary::MakeGraph(Simple));
    CHECK((Holes.bHoles && !Holes.bHolesMove));
    CHECK(Holes.Slots.ContainsByPredicate([](const FMaterialSlot& Each) { return Each.Read == EMaterialImage::CutOut; }));
    CHECK(Values.ContainsByPredicate([&Simple](const FMaterialValue& Each) { return Each.Name == "Color" && Each.Color == Simple.Color; }));
}

#if !ENGINE_BUILD_SHIPPING
TEST_CASE("Rendering - a material graph reads named values and code that a person wrote")
{
    FMaterialGraph Graph;
    FMaterialColorNode Red;
    Red.Value = FColor(255, 0, 0, 255);
    AddNode(Graph, "Red", Red);
    FMaterialSetValueNode Set;
    Set.Name = "Paint";
    AddNode(Graph, "Set", Set);
    FMaterialGetValueNode Get;
    Get.Name = "Paint";
    AddNode(Graph, "Get", Get);
    FMaterialCodeNode Own;
    Own.Code = "const float3 Twice = A * 2.0;\nreturn Twice * abs(sin(At.Time));";
    AddNode(Graph, "Own", Own);
    AddNode(Graph, "Surface", FMaterialSurfaceNode());
    AddLink(Graph, "Red", "Color", "Set", "Value");
    AddLink(Graph, "Get", "Value", "Own", "A");
    AddLink(Graph, "Own", "Result", "Surface", "Color");
    const FMaterialCode Code = MMaterialWriter::Write(Graph);
    CHECK(Code.Problems.IsEmpty());
    const FString Wrong = Compile(Code.Text);
    CHECK_MESSAGE(Wrong.IsEmpty(), Wrong.GetCStr());

    // Each node but the plain color and the surface has a picture, and a mistake in the code names its node and its line
    const FMaterialPreviews Previews = MMaterialWriter::WritePreviews(Graph);
    CHECK(Previews.Nodes == TArray<FString>({FString("Set"), FString("Get"), FString("Own")}));
    CHECK(Previews.bMoves);
    const FString WrongPicture = Compile(Previews.Code.Text);
    CHECK_MESSAGE(WrongPicture.IsEmpty(), WrongPicture.GetCStr());
    Own.Code = "const float3 Twice = A;\nreturn Missing;";
    Graph.Nodes[3].Value = Own;
    const TOptional<FGraphProblem> Mistake = MMaterialWriter::ReadMistake(Compile(MMaterialWriter::Write(Graph).Text));
    REQUIRE(Mistake.IsSet());
    CHECK(Mistake->Part == "Own");
    CHECK(Mistake->Message == "Line 2: undefined identifier 'Missing'.");

    // A name that nothing sets, and a value that needs itself
    Get.Name = "Glue";
    Graph.Nodes[2].Value = Get;
    CHECK(MMaterialWriter::Write(Graph).Problems.Num() == 1);
    Get.Name = "Paint";
    Graph.Nodes[2].Value = Get;
    Graph.Links[0].From = "Get";
    Graph.Links[0].Out = "Value";
    CHECK_FALSE(MMaterialWriter::Write(Graph).Problems.IsEmpty());
}
#endif

/** The start of a compiled shader with the struct "Ray", whose field "At" is Place bytes from its start, and its field "Far" after that */
static TArray<uint32> MakeShader(uint32 Place)
{
    static constexpr uint32 Ray = 0x00796152;
    static constexpr uint32 At = 0x00007441;
    static constexpr uint32 Far = 0x00726146;
    return {0x07230203, 0x00010500, 0, 2, 0,
        3U << 16 | 5U, 1, Ray,
        4U << 16 | 6U, 1, 0, At,
        4U << 16 | 6U, 1, 1, Far,
        5U << 16 | 72U, 1, 0, 35, Place,
        5U << 16 | 72U, 1, 1, 35, Place + 12};
}

TEST_CASE("A shader whose structs changed after the program was built does not run")
{
    const TArray<uint32> Same = MakeShader(0);
    const TArray<uint32> Moved = MakeShader(8);
    const FShaderStructs Built = FShaderStructs(Same);
    CHECK(FShaderStructs(Same).Match(Built).IsOk());
    const TResult<void> Changed = FShaderStructs(Moved).Match(Built);
    REQUIRE(Changed.IsError());
    CHECK(Changed.GetError().Message.Contains("Ray"));
}
