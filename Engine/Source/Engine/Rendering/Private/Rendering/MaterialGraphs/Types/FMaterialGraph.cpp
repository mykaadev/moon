#include "Rendering/MaterialGraphs/Types/FMaterialGraph.h"

#include "Rendering/MaterialGraphs/Objects/MMaterialWriter.h"
#include "Rendering/MaterialGraphs/Types/MaterialNodes.h"

FMaterialGraph FMaterialGraph::MakeNew()
{
    FMaterialGraph Graph;
    FMaterialGraphNode& Color = Graph.Nodes.Emplace();
    Color.Id = "Color";
    FMaterialColorNode Gray;
    Gray.Name = "Color";
    Color.Value = Gray;
    FMaterialGraphNode& Surface = Graph.Nodes.Emplace();
    Surface.Id = "Surface";
    Surface.Place = FVector2(360.0f, 0.0f);
    Surface.Value = FMaterialSurfaceNode();
    FGraphLink& Link = Graph.Links.Emplace();
    Link.Id = "ColorToSurface";
    Link.From = "Color";
    Link.Out = "Color";
    Link.To = "Surface";
    Link.In = "Color";
    return Graph;
}

bool FMaterialGraph::CanJoin(FName Out, FName In)
{
    if (Out == In)
    {
        return true;
    }
    if (Out == FMaterialNode::Normal || In == FMaterialNode::Normal)
    {
        return false;
    }

    // One number fills any other, a color is three numbers, and what fits Numbers shows only once they meet
    const bool bThree = (Out == FMaterialNode::Three || Out == FMaterialNode::Color) && (In == FMaterialNode::Three || In == FMaterialNode::Color);
    return bThree || Out == FMaterialNode::Number || Out == FMaterialNode::Any || In == FMaterialNode::Any;
}

void FMaterialGraph::Check(TArray<FGraphProblem>& Out) const
{
    Out.Append(MMaterialWriter::Write(*this).Problems);
}
