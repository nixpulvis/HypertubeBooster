#include "HypertubeRegulatorRCO.h"

#include "HypertubeRegulator.h"
#include "Net/UnrealNetwork.h"

void UHypertubeRegulatorRCO::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UHypertubeRegulatorRCO, bForceNetField);
}

void UHypertubeRegulatorRCO::Server_SetRegulatorSettings_Implementation(
	AHypertubeRegulator* Regulator, const FHypertubeRegulatorSettings& NewSettings)
{
	// It may have been dismantled in the meantime.
	if (IsValid(Regulator))
	{
		Regulator->SetSettings(NewSettings);
	}
}
