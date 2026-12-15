#include "GasDiscovery.h"

#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "UObject/UObjectIterator.h"

FString FGasComponentEntry::GetDisplayName() const
{
	return OwnerName;
}

bool FGasComponentEntry::MatchesFilter(const FString& Filter) const
{
	if (Filter.IsEmpty())
	{
		return true;
	}
	return OwnerName.Contains(Filter)
		|| OwnerClass.Contains(Filter)
		|| AvatarName.Contains(Filter)
		|| ComponentName.Contains(Filter);
}

namespace
{
	FString NetModeLabel(const UWorld* World, int32 PIEInstance)
	{
		switch (World->GetNetMode())
		{
		case NM_Standalone:      return TEXT("Standalone");
		case NM_DedicatedServer: return TEXT("Dedicated Server");
		case NM_ListenServer:    return TEXT("Listen Server");
		case NM_Client:          return FString::Printf(TEXT("Client %d"), FMath::Max(PIEInstance, 0));
		default:                 return TEXT("PIE");
		}
	}
}

void GasDiscovery::GetPieWorlds(TArray<TSharedPtr<FGasWorldEntry>>& OutWorlds)
{
	OutWorlds.Reset();
	if (!GEngine)
	{
		return;
	}

	for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
	{
		UWorld* World = Ctx.World();
		if (Ctx.WorldType != EWorldType::PIE || !World)
		{
			continue;
		}

		TSharedPtr<FGasWorldEntry> Entry = MakeShared<FGasWorldEntry>();
		Entry->World = World;
		Entry->PIEInstance = Ctx.PIEInstance;
		Entry->Label = NetModeLabel(World, Ctx.PIEInstance);
		OutWorlds.Add(Entry);
	}
}

void GasDiscovery::DiscoverComponents(UWorld* World,
	TMap<TWeakObjectPtr<UAbilitySystemComponent>, TSharedPtr<FGasComponentEntry>>& InOutCache,
	TArray<TSharedPtr<FGasComponentEntry>>& OutEntries)
{
	OutEntries.Reset();
	if (!World)
	{
		InOutCache.Reset();
		return;
	}

	TMap<TWeakObjectPtr<UAbilitySystemComponent>, TSharedPtr<FGasComponentEntry>> NewCache;

	for (TObjectIterator<UAbilitySystemComponent> It(RF_ClassDefaultObject | RF_ArchetypeObject, /*bIncludeDerivedClasses*/ true); It; ++It)
	{
		UAbilitySystemComponent* ASC = *It;
		if (!IsValid(ASC) || ASC->GetWorld() != World)
		{
			continue;
		}

		const TWeakObjectPtr<UAbilitySystemComponent> Key(ASC);
		TSharedPtr<FGasComponentEntry> Entry;
		if (TSharedPtr<FGasComponentEntry>* Existing = InOutCache.Find(Key))
		{
			Entry = *Existing;
		}
		else
		{
			Entry = MakeShared<FGasComponentEntry>();
			Entry->Component = ASC;
		}

		const AActor* Owner = ASC->GetOwnerActor();
		const AActor* Avatar = ASC->GetAvatarActor_Direct();
		Entry->OwnerName = Owner ? Owner->GetActorNameOrLabel() : TEXT("None");
		Entry->OwnerClass = Owner ? Owner->GetClass()->GetName() : FString();
		Entry->AvatarName = Avatar ? Avatar->GetActorNameOrLabel() : TEXT("None");
		Entry->ComponentName = ASC->GetName();

		NewCache.Add(Key, Entry);
		OutEntries.Add(Entry);
	}

	OutEntries.Sort([](const TSharedPtr<FGasComponentEntry>& A, const TSharedPtr<FGasComponentEntry>& B)
	{
		return A->OwnerName < B->OwnerName;
	});

	InOutCache = MoveTemp(NewCache);
}
