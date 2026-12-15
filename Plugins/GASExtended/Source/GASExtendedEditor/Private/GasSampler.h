#pragma once

#include "CoreMinimal.h"
#include "GasSnapshot.h"

class UAbilitySystemComponent;

namespace GasSampler
{
	/** Copies the current state of ASC into plain structs. ASC must be valid. */
	FGasSnapshot SampleASC(const UAbilitySystemComponent* ASC);

	/** Display label for an EGameplayModOp value. */
	FString ModOpLabel(int32 ModOp);

	/** Human-readable dump of a snapshot, for the clipboard. */
	FString SnapshotToText(const FGasSnapshot& Snapshot);

	/** Formats a duration/remaining value: Infinite, Instant or "12.3 s". */
	FString FormatSeconds(float Seconds);
}
