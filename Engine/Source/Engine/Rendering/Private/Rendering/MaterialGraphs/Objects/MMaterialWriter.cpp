#include "Rendering/MaterialGraphs/Objects/MMaterialWriter.h"

#include "Rendering/MaterialGraphs/Types/FMaterialGraph.h"
#include "Rendering/MaterialGraphs/Types/MaterialNodes.h"

FMaterialCode MMaterialWriter::Write(const FMaterialGraph& Graph)
{
    MMaterialWriter Writer(Graph);
    Writer.WriteAll();
    return MoveTemp(Writer.Made);
}

MMaterialWriter::MMaterialWriter(const FMaterialGraph& InGraph)
    : Graph(InGraph)
{
    for (int32 Index = 0; Index < Graph.Nodes.Num(); ++Index)
    {
        NodesById.Add(Graph.Nodes[Index].Id, Index);
    }
    for (int32 Index = 0; Index < Graph.Links.Num(); ++Index)
    {
        LinksByEnd.Add(GetPin(Graph.Links[Index].To, Graph.Links[Index].In), Index);
    }
}

void MMaterialWriter::WriteAll()
{
    int32 Surface = IndexNone;
    for (int32 Index = 0; Index < Graph.Nodes.Num(); ++Index)
    {
        if (dynamic_cast<const FMaterialSurfaceNode*>(Graph.Nodes[Index].Value.Get()) == nullptr)
        {
            continue;
        }
        if (Surface != IndexNone)
        {
            Made.Problems.Emplace(Graph.Nodes[Index].Id, "A graph has one Surface, and this is another one");
            continue;
        }
        Surface = Index;
    }
    if (Surface == IndexNone)
    {
        Made.Problems.Emplace(FString(), "The graph has no Surface, so there is nothing to show");
        return;
    }
    Functions.Emplace();
    Nodes.Add(Surface);
    Graph.Nodes[Surface].Value.Get()->Write(*this);
    Made.Text = FString::Format("{}{}\nFGraphSurface GetLook(FGraphPoint At, float4* Numbers)\n{{\n    FGraphSurface Look;\n{}    return Look;\n}}\n{}",
        GetImports(), Finished, Functions[0].Body, GetEntries());
}

FStringView MMaterialWriter::GetImports() const
{
    if (Made.Kind == EMaterialKind::Glass)
    {
        return "import GraphGlass;\nimport MaterialGraph;\nimport MeshPoint;\n";
    }
    return Made.bHoles ? "import GraphHoles;\nimport GraphPixels;\nimport HolePoint;\nimport MaterialGraph;\nimport ShownSurface;\n"
                       : "import GraphPixels;\nimport MaterialGraph;\n";
}

FString MMaterialWriter::GetEntries() const
{
    if (Made.Kind == EMaterialKind::Glass)
    {
        return "\n[shader(\"fragment\")]\nFGlassPixel GlassMain(FVertexOutput Input, bool bFrontFace : SV_IsFrontFace)\n{\n"
            "    const FGraphGlass Glass = FindGlass(Input, bFrontFace);\n"
            "    return LightGlass(Glass, GetLook(Glass.Point, Glass.Numbers), GetCover(Glass.Point, Glass.Numbers));\n}\n";
    }
    FString Entries = "\n[shader(\"compute\")]\n[numthreads(GraphGroupSize, 1, 1)]\nvoid ShadeMain(uint3 Thread : SV_DispatchThreadID)\n{\n    FGraphPixel Pixel;\n"
        "    if (FindGraphPixel(Thread.xy, Pixel))\n    {\n        LightGraphPixel(Pixel, GetLook(Pixel.Point, Pixel.Numbers));\n    }\n}\n";
    if (Made.bHoles)
    {
        Entries += "\n[shader(\"fragment\")]\nuint2 HolesMain(FHolePoint Input, uint Triangle : SV_PrimitiveID, bool bFrontFace : SV_IsFrontFace) : SV_Target\n{\n"
            "    const FGraphHole Hole = FindHole(Input, bFrontFace);\n    CutHole(GetCover(Hole.Point, Hole.Numbers));\n    return PackPixel(Input.Slot, Triangle);\n}\n"
            "\n[shader(\"fragment\")]\nvoid HoleShadowMain(FHolePoint Input)\n{\n"
            "    const FGraphHole Hole = FindShadowHole(Input);\n    CutHole(GetCover(Hole.Point, Hole.Numbers));\n}\n";
    }
    return Entries;
}

bool MMaterialWriter::IsLinked(FStringView Input) const
{
    return FindLink(Nodes.Last(), Input) != nullptr;
}

const FGraphLink* MMaterialWriter::FindLink(int32 Node, FStringView Input) const
{
    const int32* const Found = LinksByEnd.Find(GetPin(Graph.Nodes[Node].Id, Input));
    return Found != nullptr ? &Graph.Links[*Found] : nullptr;
}

FString MMaterialWriter::GetPin(FStringView Node, FStringView Pin)
{
    return FString::Format("{}/{}", Node, Pin);
}

FMaterialTerm MMaterialWriter::ReadLink(FStringView Input)
{
    const FGraphLink& Link = *FindLink(Nodes.Last(), Input);
    const FString Pin = GetPin(Link.From, Link.Out);
    if (const FMaterialTerm* const Given = Functions.Last().Given.Find(Pin))
    {
        return *Given;
    }
    const int32* const Node = NodesById.Find(Link.From);
    const FMaterialNode* const Value = Node != nullptr ? Graph.Nodes[*Node].Value.Get() : nullptr;
    if (Value == nullptr)
    {
        Fail(FString::Format("What {} gets comes from a node that is not there", Input));
        return {};
    }
    if (Nodes.Contains(*Node))
    {
        Fail(FString::Format("What {} gets depends on this node itself", Input));
        return {};
    }

    // The node counts what it keeps from the start, so that it finds its values again in another function
    const int32 Before = Kept;
    Kept = 0;
    Nodes.Add(*Node);
    Value->Write(*this);
    Nodes.Pop();
    Kept = Before;
    if (const FMaterialTerm* const Given = Functions.Last().Given.Find(Pin))
    {
        return *Given;
    }
    Fail(FString::Format("What {} gets comes from an output '{}' that is not there", Input, Link.Out));
    return {};
}

FMaterialTerm MMaterialWriter::ReadOr(FStringView Input, const FMaterialTerm& Else)
{
    return IsLinked(Input) ? ReadLink(Input) : Else;
}

FString MMaterialWriter::Widen(const FMaterialTerm& Term, int32 Width, FStringView Input)
{
    if (Term.Width == Width)
    {
        return Term.Code;
    }
    if (Term.Width != 1)
    {
        Fail(FString::Format("{} takes {} numbers and gets {}. Split and Join change that", Input, Width, Term.Width));
        return FString::Format("{}(0.0)", GetType(Width));
    }
    return FString::Format("{}({})", GetType(Width), Term.Code);
}

int32 MMaterialWriter::Match(FMaterialTerm& First, FMaterialTerm& Second)
{
    const int32 Width = LMathLibrary::Max(First.Width, Second.Width);
    for (FMaterialTerm* const Each : {&First, &Second})
    {
        if (Each->Width != Width && Each->Width != 1)
        {
            Fail(FString::Format("It cannot work with {} numbers and {} at once. Split and Join change that", First.Width, Second.Width));
            Each->Code = "0.0";
            Each->Width = 1;
        }
        Each->Code = Each->Width != Width ? FString::Format("{}({})", GetType(Width), Each->Code) : Each->Code;
        Each->Width = Width;
    }
    return Width;
}

FMaterialPlace MMaterialWriter::ReadPlace(FStringView Input, float Tiling)
{
    const FString Times = Keep(Tiling).Code;
    if (!IsLinked(Input))
    {
        FMaterialPlace Place;
        Place.Place = Set(2, FString::Format("At.Texture * {}", Times)).Code;
        Place.AcrossX = FString::Format("At.TextureAcrossX * {}", Times);
        Place.AcrossY = FString::Format("At.TextureAcrossY * {}", Times);
        return Place;
    }

    // The place is a function of its own, asked again one pixel to the right and one down: that says how fast it changes there
    const FGraphLink& Link = *FindLink(Nodes.Last(), Input);
    const FString Pin = GetPin(Link.From, Link.Out);
    if (Names.Find(Pin) == nullptr)
    {
        Functions.Emplace();
        const FString Code = Widen(ReadLink(Input), 2, Input);
        const FString Name = FString::Format("GetPlace{}", Names.Num());
        Finished += FString::Format("\nfloat2 {}(FGraphPoint At, float4* Numbers)\n{{\n{}    return {};\n}}\n", Name, Functions.Last().Body, Code);
        Functions.Pop();
        Names.Add(Pin, Name);
    }
    const FString& Name = *Names.Find(Pin);
    FMaterialPlace Place;
    Place.Place = Set(2, FString::Format("{}(At, Numbers) * {}", Name, Times)).Code;
    Place.AcrossX = Set(2, FString::Format("{}(StepRight(At), Numbers) * {} - {}", Name, Times, Place.Place)).Code;
    Place.AcrossY = Set(2, FString::Format("{}(StepDown(At), Numbers) * {} - {}", Name, Times, Place.Place)).Code;
    return Place;
}

FMaterialTerm MMaterialWriter::Keep(float Value, FStringView Name)
{
    FMaterialSlot Slot;
    Slot.Value.Name = FString(Name);
    Slot.Value.Number = Value;
    return FMaterialTerm(GetNumbers(KeepNumbers(TArrayView<const float>(&Value, 1), MoveTemp(Slot)), 1), 1);
}

FMaterialTerm MMaterialWriter::Keep(FVector2 Value)
{
    const float Numbers[] = {Value.X, Value.Y};
    return FMaterialTerm(GetNumbers(KeepNumbers(Numbers, FMaterialSlot()), 2), 2);
}

FMaterialTerm MMaterialWriter::Keep(FColor Value, FStringView Name)
{
    const FLinearColor Color = FLinearColor::FromColor(Value);
    const float Numbers[] = {Color.R, Color.G, Color.B};
    FMaterialSlot Slot;
    Slot.Value.Name = FString(Name);
    Slot.Value.Kind = EMaterialValueKind::Color;
    Slot.Value.Color = Value;
    return FMaterialTerm(GetNumbers(KeepNumbers(Numbers, MoveTemp(Slot)), 3), 3);
}

FString MMaterialWriter::KeepImage(FAssetId Id, EMaterialImage Read, FStringView Name)
{
    FMaterialSlot Slot;
    Slot.Value.Name = FString(Name);
    Slot.Value.Kind = EMaterialValueKind::Image;
    Slot.Value.Image = Id;
    Slot.Read = Read;
    const float None = 0.0f;
    return GetNumbers(KeepNumbers(TArrayView<const float>(&None, 1), MoveTemp(Slot)), 1);
}

int32 MMaterialWriter::KeepNumbers(TArrayView<const float> Value, FMaterialSlot Slot)
{
    const FString& Node = Graph.Nodes[Nodes.Last()].Id;
    const FString Key = GetPin(Node, FString::Format("{}", Kept++));
    if (const int32* const Known = Places.Find(Key))
    {
        return *Known;
    }
    for (const FMaterialSlot& Other : Made.Slots)
    {
        if (!Slot.Value.Name.IsEmpty() && Other.Value.Name == Slot.Value.Name && Other.Value.Kind != Slot.Value.Kind)
        {
            Fail(FString::Format("Another node names something else '{}'. Give one of them another name", Slot.Value.Name));
        }
    }

    // The shader reads four numbers at a time, so none lies across two such rows
    const int32 Left = 4 - Made.Numbers.Num() % 4;
    if (Left < Value.Num())
    {
        Made.Numbers.SetNum(Made.Numbers.Num() + Left);
    }
    const int32 Place = Made.Numbers.Num();
    for (const float Number : Value)
    {
        Made.Numbers.Add(Number);
    }
    Slot.Place = Place;
    Made.Slots.Add(MoveTemp(Slot));
    Places.Add(Key, Place);
    return Place;
}

FString MMaterialWriter::GetNumbers(int32 Place, int32 Width)
{
    return FString::Format("Numbers[{}].{}", Place / 4, FStringView("xyzw").Mid(Place % 4, Width));
}

FMaterialTerm MMaterialWriter::Set(int32 Width, FStringView Code)
{
    const FString Name = FString::Format("V{}", NameCount++);
    Functions.Last().Body += FString::Format("    const {} {} = {};\n", GetType(Width), Name, Code);
    return FMaterialTerm(Name, Width);
}

void MMaterialWriter::Give(FStringView Output, const FMaterialTerm& Term)
{
    // The Surface gives what the function of the whole graph does
    const FString& Node = Graph.Nodes[Nodes.Last()].Id;
    if (Nodes.Num() == 1)
    {
        Functions.Last().Body += FString::Format("    Look.{} = {};\n", Output, Term.Code);
        return;
    }
    Functions.Last().Given.Add(GetPin(Node, Output), Term);
}

void MMaterialWriter::WriteCover(FStringView Input, float Value, bool bGlass)
{
    Made.Kind = bGlass ? EMaterialKind::Glass : EMaterialKind::Solid;
    Made.bHoles = !bGlass && IsLinked(Input);
    if (!bGlass && !Made.bHoles)
    {
        return;
    }

    // It is the first one written, so every node that it needs is written for it, and says whether it moves
    Functions.Emplace();
    const FString Cover = ReadAs(1, Input, Value);
    Finished += FString::Format("\nfloat GetCover(FGraphPoint At, float4* Numbers)\n{{\n{}    return {};\n}}\n", Functions.Last().Body, Cover);
    Functions.Pop();
    Made.bHolesMove = Made.bHoles && bMoving;
}

bool MMaterialWriter::CutsHoles(FStringView Output) const
{
    const FGraphLink* const Link = Made.bHoles ? FindLink(Nodes[0], "Opacity") : nullptr;
    return Link != nullptr && Link->From == Graph.Nodes[Nodes.Last()].Id && Link->Out == Output;
}

void MMaterialWriter::Fail(FStringView Message)
{
    // A node that several functions need is written in each of them, and says the same
    const FString& Node = Graph.Nodes[Nodes.Last()].Id;
    const bool bSaid = Made.Problems.ContainsByPredicate([&Node, Message](const FGraphProblem& Each)
    {
        return Each.Part == Node && Each.Message == Message;
    });
    if (!bSaid)
    {
        Made.Problems.Emplace(Node, FString(Message));
    }
}

FString MMaterialWriter::GetType(int32 Width)
{
    return Width == 1 ? FString("float") : FString::Format("float{}", Width);
}
