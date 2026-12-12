#include "Developer/Stats/UI/SStatsPanel.h"

#include "Developer/Stats/Library/FStats.h"
#include "Developer/Stats/MStatsTool.h"
#include "UI/Widgets/SUI.h"

SStatsPanel::SStatsPanel(MStatsTool& InTool)
    : Tool(InTool)
{
}

void SStatsPanel::Draw()
{
    if (!SUI::BeginProperties("Stats"))
    {
        return;
    }
    for (const FStatRow& Row : FStats::GetRows(Tool.GetClock(), Tool.GetSettings(), Tool.GetRenderer(), SUI::Scaled(1.0f)))
    {
        SUI::Property(Row.Label);
        if (Row.bMono)
        {
            SUI::TextMono(Row.Value);
        }
        else
        {
            SUI::Text(Row.Value);
        }
    }
    SUI::EndProperties();
}
