#pragma once

#include "CoreMinimal.h"
#include "GasSnapshot.h"

class UWorld;

namespace GasDiscovery
{
	/** Every PIE world currently running (one per client/server in multiplayer PIE). */
	void GetPieWorlds(TArray<TSharedPtr<FGasWorldEntry>>& OutWorlds);

	/**
	 * Fills OutEntries with every ability system component in World. Entries already present in
	 * InOutCache are reused (and refreshed) so list selection stays stable between discoveries.
	 */
	void DiscoverComponents(UWorld* World,
		TMap<TWeakObjectPtr<UAbilitySystemComponent>, TSharedPtr<FGasComponentEntry>>& InOutCache,
		TArray<TSharedPtr<FGasComponentEntry>>& OutEntries);
}
