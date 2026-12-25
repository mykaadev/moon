#include "Flows/FFlowStep.h"

#include "Flows/MFlowRun.h"

void FFlowStep::Update(MFlowRun& Flow) const
{
    Flow.Exit();
}
