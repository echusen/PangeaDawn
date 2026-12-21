#include "Construction/PangeaStartConstructionAction.h"

#include "Construction/PangeaConstructionSite.h"

DEFINE_LOG_CATEGORY_STATIC(LogPangeaStartConstruction, Log, All);

void UPangeaStartConstructionAction::ExecuteGatedAction(APlayerController* PlayerController)
{
	APangeaConstructionSite* const Site = ConstructionSite.Get();
	if (!IsValid(Site))
	{
		UE_LOG(LogPangeaStartConstruction, Warning, TEXT("%s: construction site %s is not loaded."), *GetName(), *ConstructionSite.ToString());
		return;
	}

	if (Site->HasAuthority())
	{
		Site->StartConstruction();
	}
}
