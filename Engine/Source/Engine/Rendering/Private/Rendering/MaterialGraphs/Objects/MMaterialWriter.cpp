#include "Rendering/MaterialGraphs/Objects/MMaterialWriter.h"

#include "Core/Strings/Libraries/LCharLibrary.h"
#include "Rendering/MaterialGraphs/Types/FMaterialGraph.h"
#include "Rendering/MaterialGraphs/Types/FMaterialPreviews.h"
#include "Rendering/MaterialGraphs/Types/MaterialNodes.h"
#include "World/Graphs/Types/GraphKindTypes.h"

/** True for a name that shader code can use: letters, digits and underscores, with a letter first */
static bool IsWord(FStringView Name)
{
    for (const char Letter : Name)
    {
        if (!LCharLibrary::IsAlphaNumeric(Letter) && Letter != '_')
        {
            return false;
        }
    }
    return !Name.IsEmpty() && LCharLibrary::IsAlpha(Name[0]);
}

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
        if (const FMaterialSetValueNode* const Named = dynamic_cast<const FMaterialSetValueNode*>(Graph.Nodes[Index].Value.Get()))
        {
            if (NodesByName.Contains(Named->Name))
            {
                Made.Problems.Emplace(Graph.Nodes[Index].Id, FString::Format("Another Set Value has the name '{}' too. Give one of them another name", Named->Name));
                continue;
            }
            NodesByName.Add(Named->Name, Index);
        }
    }
    for (int32 Index = 0; Index < Graph.Links.Num(); ++Index)
    {
        LinksByEnd.Add(GetPin(Graph.Links[Index].To, Graph.Links[Index].In), Index);
    }
}

void MMaterialWriter::WriteAll()
{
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

FMaterialPreviews MMaterialWriter::WritePreviews(const FMaterialGraph& Graph)
{
    MMaterialWriter Writer(Graph);
    FMaterialPreviews Previews;
    FString Cells;
    for (int32 Index = 0; Index < Graph.Nodes.Num(); ++Index)
    {
        const FString Name = FString::Format("Show{}", Previews.Nodes.Num());
        Writer.bFacing = false;
        if (Writer.WritePreview(Index, Name))
        {
            const FStringView Ball = Writer.bFacing ? "true" : "false";
            Cells += FString::Format("    case {}: return ShowPreview({}(GetPreviewPoint(At, Cells, {}), Numbers), At, Cells, {});\n", Previews.Nodes.Num(), Name, Ball, Ball);
            Previews.Nodes.Add(Graph.Nodes[Index].Id);
        }
    }

    // What is wrong with the graph is said where its surface is written
    Writer.Made.Problems.Clear();
    Writer.Made.Text = FString::Format("import GraphPixels;\nimport GraphPreview;\nimport MaterialGraph;\n{}\nFGraphSurface GetLook(FGraphPoint At, float4* Numbers)\n{{\n"
        "    const uint2 Cells = uint2({}, {});\n    switch (GetPreviewCell(At, Cells))\n    {{\n{}    default: return ShowPreview(float3(0.0), At, Cells, false);\n    }}\n}}\n{}",
        Writer.Finished, FMaterialPreviews::Columns, Previews.GetRows(), Cells, Writer.GetEntries());
    Previews.bMoves = Writer.Made.Text.Contains("At.Time");
    Previews.Code = MoveTemp(Writer.Made);
    return Previews;
}

bool MMaterialWriter::WritePreview(int32 Node, FStringView Name)
{
    const FMaterialNode* const Value = Graph.Nodes[Node].Value.Get();
    if (Value == nullptr)
    {
        return false;
    }
    FGraphNodeDesc Desc;
    Value->Describe(Desc);

    // The first thing that it gives, or for one that only keeps a value, what it takes
    const FGraphPin* Pin = nullptr;
    for (const FGraphPin& Each : Desc.Pins)
    {
        if (Desc.bPicture && Each.bLinks && (Pin == nullptr || (Pin->bInput && !Each.bInput)))
        {
            Pin = &Each;
        }
    }
    if (Pin == nullptr)
    {
        return false;
    }
    const int32 Before = Made.Problems.Num();
    Functions.Emplace();
    Kept = 0;
    Nodes.Add(Node);
    Value->Write(*this);
    Nodes.Pop();
    const FFunction Written = Functions.Pop();
    const FMaterialTerm* const Term = Written.Given.Find(GetPin(Graph.Nodes[Node].Id, Pin->Name));
    if (Term == nullptr || Made.Problems.Num() != Before)
    {
        while (Made.Problems.Num() > Before)
        {
            Made.Problems.Pop();
        }
        return false;
    }

    // One number is gray, two are red and green, and a normal looks as in its image
    const FString Three = Term->Width == 3 ? Term->Code : Term->Width == 2 ? FString::Format("float3({}, 0.0)", Term->Code) : FString::Format("float3({})", Term->Code);
    const FStringView End = Pin->Type == FMaterialNode::Normal ? " * 0.5 + 0.5" : "";
    Finished += FString::Format("\nfloat3 {}(FGraphPoint At, float4* Numbers)\n{{\n{}    return {}{};\n}}\n", Name, Written.Body, Three, End);
    return true;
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
    const int32* const Node = NodesById.Find(Link.From);
    return ReadOutput(Node != nullptr ? *Node : IndexNone, Link.Out, Input);
}

TOptional<FGraphProblem> MMaterialWriter::ReadMistake(FStringView Error)
{
    // Such as "error[E30015]: undefined identifier", then " --> code:1:5" and the line with "^^^ undefined identifier 'Missing'"
    static constexpr FStringView Arrow = "--> ";
    const int32 Start = Error.Find(Arrow);
    const FStringView Place = Start != IndexNone ? Error.Mid(Start + Arrow.Len()) : FStringView();
    const int32 NameEnd = Place.FindChar(':');
    const FStringView Line = NameEnd != IndexNone ? Place.Mid(NameEnd + 1) : FStringView();
    const int32 LineEnd = Line.FindChar(':');
    const FStringView File = Place.Left(LMathLibrary::Max(NameEnd, 0));
    if (LineEnd == IndexNone || File.Contains(".slang") || File.Contains("/") || File.Contains("\\"))
    {
        return {};
    }
    const int32 Mark = Line.FindChar('^');
    FStringView Says = Mark != IndexNone ? Line.Mid(Mark) : FStringView();
    while (Says.StartsWith("^"))
    {
        Says = Says.Mid(1);
    }
    const int32 End = Says.FindChar('\n');
    Says = (End != IndexNone ? Says.Left(End) : Says).TrimStartAndEnd();
    return FGraphProblem(FString(File), FString::Format("Line {}: {}", Line.Left(LineEnd), Says.IsEmpty() ? FStringView("The code has a mistake") : Says));
}

FMaterialTerm MMaterialWriter::ReadNamed(FStringView Name)
{
    const int32* const Node = NodesByName.Find(Name);
    if (Node == nullptr)
    {
        Fail(FString::Format("No Set Value of this graph has the name '{}'", Name));
        return {};
    }
    return ReadOutput(*Node, "Value", Name);
}

FMaterialTerm MMaterialWriter::ReadScene(FStringView Name, const FMaterialTerm& Else)
{
    if (Name.IsEmpty())
    {
        Fail("It needs a name, which the World Settings or the code of the game give a value");
        return Else;
    }
    FMaterialSlot Slot;
    Slot.SceneValue = FString(Name);
    const float None = 0.0f;
    const FString Place = GetNumbers(KeepNumbers(TArrayView<const float>(&None, 1), MoveTemp(Slot)), 1);
    const FString Value = FString::Format("ReadSceneValue(At, {}, {})", Place, Widen(Else, 3, Name));
    return Set(Else.Width, Else.Width == 1 ? FString::Format("{}.x", Value) : Value);
}

FMaterialTerm MMaterialWriter::ReadOutput(int32 Node, FStringView Output, FStringView Input)
{
    const FMaterialNode* const Value = Node != IndexNone ? Graph.Nodes[Node].Value.Get() : nullptr;
    if (Value == nullptr)
    {
        Fail(FString::Format("What {} gets comes from a node that is not there", Input));
        return {};
    }
    const FString Pin = GetPin(Graph.Nodes[Node].Id, Output);
    if (const FMaterialTerm* const Given = Functions.Last().Given.Find(Pin))
    {
        return *Given;
    }
    if (Nodes.Contains(Node))
    {
        Fail(FString::Format("What {} gets depends on this node itself", Input));
        return {};
    }

    // The node counts what it keeps from the start, so that it finds its values again in another function
    const int32 Before = Kept;
    Kept = 0;
    Nodes.Add(Node);
    Value->Write(*this);
    Nodes.Pop();
    Kept = Before;
    if (const FMaterialTerm* const Given = Functions.Last().Given.Find(Pin))
    {
        return *Given;
    }
    Fail(FString::Format("What {} gets comes from an output '{}' that is not there", Input, Output));
    return {};
}

FMaterialTerm MMaterialWriter::Call(int32 Width, FStringView Code, const TArray<FString>& InNames, const TArray<FMaterialTerm>& Values)
{
    FString Takes;
    FString Gets;
    for (int32 Index = 0; Index < InNames.Num(); ++Index)
    {
        const FString& Name = InNames[Index];
        if (!IsWord(Name) || Name == "At" || InNames.Find(Name) != Index)
        {
            Fail(FString::Format("An input cannot have the name '{}'. Use letters and digits, start with a letter, and give each its own", Name));
            return FMaterialTerm(FString::Format("{}(0.0)", GetType(Width)), Width);
        }
        Takes += FString::Format(", {} {}", GetType(Values[Index].Width), Name);
        Gets += FString::Format(", {}", Values[Index].Code);
    }
    for (const FStringView Changing : {"At.Time", "At.Distance", "At.ToEye"})
    {
        bMoving = bMoving || Code.Contains(Changing);
    }
    bFacing = bFacing || Code.Contains("At.Normal") || Code.Contains("At.ToEye");

    // A single value needs no return. The compiler counts the lines from the start of Code, and names the node as their file
    const bool bValue = !Code.Contains("return");
    const FString Name = FString::Format("Code{}", NameCount++);
    const FString Lines = FString::Format("#line 1 \"{}\"\n{}\n#line default\n", Graph.Nodes[Nodes.Last()].Id, Code);
    Finished += FString::Format("\n{} {}(FGraphPoint At{})\n{{\n{}{}{}}}\n", GetType(Width), Name, Takes, bValue ? "return\n" : "", Lines, bValue ? ";\n" : "");
    return Set(Width, FString::Format("{}(At{})", Name, Gets));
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

FMaterialTerm MMaterialWriter::Keep(const FVector& Value)
{
    const float Numbers[] = {Value.X, Value.Y, Value.Z};
    return FMaterialTerm(GetNumbers(KeepNumbers(Numbers, FMaterialSlot()), 3), 3);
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
    if (Nodes.Last() == Surface)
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
    if (!Made.bHoles)
    {
        return;
    }
    Made.bHolesMove = bMoving;
    for (const FMaterialSlot& Slot : Made.Slots)
    {
        if (!Slot.SceneValue.IsEmpty())
        {
            Made.HoleValues.AddUnique(Slot.SceneValue);
        }
    }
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
