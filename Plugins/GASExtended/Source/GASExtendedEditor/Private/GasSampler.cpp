#include "GasSampler.h"

#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "GameplayEffect.h"
#include "GameplayEffectTypes.h"
#include "Abilities/GameplayAbility.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/EngineVersionComparison.h"

namespace
{
	FString NameOrNotRecorded(const UObject* Obj)
	{
		if (!Obj)
		{
			return TEXT("Not recorded");
		}
		if (const AActor* Actor = Cast<AActor>(Obj))
		{
			return Actor->GetActorNameOrLabel();
		}
		return Obj->GetName();
	}

	FString ActorName(const AActor* Actor)
	{
		return Actor ? Actor->GetActorNameOrLabel() : TEXT("None");
	}

	FString ClassName(const UObject* Obj)
	{
		return Obj ? Obj->GetClass()->GetName() : FString();
	}

	FString AbilityDisplayName(const UGameplayAbility* Ability)
	{
		if (!Ability)
		{
			return TEXT("None");
		}
		FString Name = Ability->GetClass()->GetName();
		Name.RemoveFromEnd(TEXT("_C"));
		return Name;
	}

	FString EffectDisplayName(const UGameplayEffect* Def)
	{
		if (!Def)
		{
			return TEXT("None");
		}
		FString Name = Def->GetClass()->GetName();
		Name.RemoveFromEnd(TEXT("_C"));
		return Name;
	}
}

FString GasSampler::ModOpLabel(int32 ModOp)
{
#if UE_VERSION_OLDER_THAN(5, 5, 0)
	switch (ModOp)
	{
	case 0: return TEXT("Add");
	case 1: return TEXT("Multiply");
	case 2: return TEXT("Divide");
	case 3: return TEXT("Override");
	default: return TEXT("Unknown");
	}
#else
	switch (ModOp)
	{
	case EGameplayModOp::AddBase:          return TEXT("Add (Base)");
	case EGameplayModOp::AddFinal:         return TEXT("Add (Final)");
	case EGameplayModOp::MultiplyAdditive: return TEXT("Multiply (Additive)");
	case EGameplayModOp::MultiplyCompound: return TEXT("Multiply (Compound)");
	case EGameplayModOp::DivideAdditive:   return TEXT("Divide (Additive)");
	case EGameplayModOp::Override:         return TEXT("Override");
	default:                               return TEXT("Unknown");
	}
#endif
}

FString GasSampler::FormatSeconds(float Seconds)
{
	if (Seconds < 0.f)
	{
		return TEXT("Infinite");
	}
	if (Seconds == 0.f)
	{
		return TEXT("Instant");
	}
	return FString::Printf(TEXT("%.1f s"), Seconds);
}

FGasSnapshot GasSampler::SampleASC(const UAbilitySystemComponent* ASC)
{
	FGasSnapshot S;
	if (!ASC)
	{
		return S;
	}

	const UWorld* World = ASC->GetWorld();
	S.SampleTime = World ? World->GetTimeSeconds() : 0.0;

	const AActor* Owner = ASC->GetOwnerActor();
	const AActor* Avatar = ASC->GetAvatarActor_Direct();
	S.OwnerName = ActorName(Owner);
	S.OwnerClass = ClassName(Owner);
	S.AvatarName = ActorName(Avatar);
	S.AvatarClass = ClassName(Avatar);
	S.ComponentName = ASC->GetName();

	// ---- Abilities -------------------------------------------------------
	for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
	{
		FGasAbilityRow& Row = S.Abilities.AddDefaulted_GetRef();
		Row.Handle = Spec.Handle.ToString();
		Row.Key = Row.Handle;
		Row.Name = AbilityDisplayName(Spec.Ability);
		Row.Level = Spec.Level;
		Row.bActive = Spec.IsActive();
		Row.ActiveCount = static_cast<int32>(Spec.ActiveCount);
		Row.InputID = Spec.InputID;
		Row.bInputPressed = Spec.InputPressed;
		Row.State = Spec.PendingRemove ? TEXT("Pending remove") : (Row.bActive ? TEXT("Active") : TEXT("Idle"));
		if (Spec.Ability)
		{
#if UE_VERSION_OLDER_THAN(5, 5, 0)
			Row.AssetTags = Spec.Ability->AbilityTags.ToStringSimple();
#else
			Row.AssetTags = Spec.Ability->GetAssetTags().ToStringSimple();
#endif
		}
	}

	// ---- Tags ------------------------------------------------------------
	const FGameplayTag CueRoot = FGameplayTag::RequestGameplayTag(FName(TEXT("GameplayCue")), /*ErrorIfNotFound*/ false);

	FGameplayTagContainer Owned;
	ASC->GetOwnedGameplayTags(Owned);
	for (const FGameplayTag& Tag : Owned)
	{
		FGasTagRow& Row = S.OwnedTags.AddDefaulted_GetRef();
		Row.TagName = Tag.ToString();
		Row.Key = Row.TagName;
		Row.Count = ASC->GetTagCount(Tag);
		Row.bIsCue = CueRoot.IsValid() && Tag.MatchesTag(CueRoot);
	}
	S.OwnedTags.Sort([](const FGasTagRow& A, const FGasTagRow& B) { return A.TagName < B.TagName; });

	FGameplayTagContainer Blocked;
	ASC->GetBlockedAbilityTags(Blocked);
	for (const FGameplayTag& Tag : Blocked)
	{
		FGasTagRow& Row = S.BlockedTags.AddDefaulted_GetRef();
		Row.TagName = Tag.ToString();
		Row.Key = Row.TagName;
		Row.Count = INDEX_NONE; // reference counts are not exposed publicly
		Row.bIsCue = CueRoot.IsValid() && Tag.MatchesTag(CueRoot);
	}
	S.BlockedTags.Sort([](const FGasTagRow& A, const FGasTagRow& B) { return A.TagName < B.TagName; });

	// ---- Effects (and modifiers keyed by attribute) ----------------------
	TMap<FGameplayAttribute, TArray<FGasModifierRow>> ModifiersByAttribute;

	for (auto It = ASC->GetActiveGameplayEffects().CreateConstIterator(); It; ++It)
	{
		const FActiveGameplayEffect& AGE = *It;
		const UGameplayEffect* Def = AGE.Spec.Def;
		const FGameplayEffectContextHandle Ctx = AGE.Spec.GetContext();

		FGasEffectRow& Row = S.Effects.AddDefaulted_GetRef();
		Row.Handle = AGE.Handle.ToString();
		Row.Key = Row.Handle;
		Row.Name = EffectDisplayName(Def);
		Row.Stacks = AGE.Spec.GetStackCount();
		Row.Duration = AGE.GetDuration();
		Row.Remaining = AGE.GetTimeRemaining(static_cast<float>(S.SampleTime));
		Row.Period = AGE.GetPeriod();
		Row.Level = AGE.Spec.GetLevel();
		Row.bInhibited = AGE.bIsInhibited;
		Row.State = AGE.IsPendingRemove ? TEXT("Pending remove") : (AGE.bIsInhibited ? TEXT("Inhibited") : TEXT("Active"));
		Row.Instigator = NameOrNotRecorded(Ctx.GetInstigator());
		Row.Causer = NameOrNotRecorded(Ctx.GetEffectCauser());
		Row.SourceObject = NameOrNotRecorded(Ctx.GetSourceObject());

		FGameplayTagContainer Granted;
		AGE.Spec.GetAllGrantedTags(Granted);
		Row.GrantedTags = Granted.IsEmpty() ? TEXT("None") : Granted.ToStringSimple();

		if (!Def)
		{
			continue;
		}

		const TArray<FGameplayModifierInfo>& ModInfos = Def->Modifiers;
		for (int32 i = 0; i < ModInfos.Num(); ++i)
		{
			if (!AGE.Spec.Modifiers.IsValidIndex(i))
			{
				continue;
			}
			const float Magnitude = AGE.Spec.Modifiers[i].GetEvaluatedMagnitude();
			const FString OpLabel = ModOpLabel(static_cast<int32>(ModInfos[i].ModifierOp));

			FGasEffectModifierRow& EffMod = Row.Modifiers.AddDefaulted_GetRef();
			EffMod.Attribute = ModInfos[i].Attribute.GetName();
			EffMod.Op = OpLabel;
			EffMod.Magnitude = Magnitude;

			FGasModifierRow& AttrMod = ModifiersByAttribute.FindOrAdd(ModInfos[i].Attribute).AddDefaulted_GetRef();
			AttrMod.EffectName = Row.Name;
			AttrMod.EffectHandle = Row.Handle;
			AttrMod.Op = OpLabel;
			AttrMod.Magnitude = Magnitude;
			AttrMod.Stacks = Row.Stacks;
			AttrMod.bFromInhibited = AGE.bIsInhibited;
			AttrMod.Key = FString::Printf(TEXT("%s#%d"), *Row.Handle, i);
		}
	}

	// ---- Attributes ------------------------------------------------------
	for (const UAttributeSet* Set : ASC->GetSpawnedAttributes())
	{
		if (!Set)
		{
			continue;
		}

		FGasAttrSetGroup& Group = S.AttributeSets.AddDefaulted_GetRef();
		Group.SetName = Set->GetClass()->GetName();
		Group.Key = Set->GetName();

		for (TFieldIterator<FProperty> PropIt(Set->GetClass()); PropIt; ++PropIt)
		{
			FProperty* Prop = *PropIt;
			if (!FGameplayAttribute::IsGameplayAttributeDataProperty(Prop))
			{
				continue;
			}

			const FGameplayAttribute Attr(Prop);
			FGasAttributeRow& Row = Group.Attributes.AddDefaulted_GetRef();
			Row.Name = Attr.GetName();
			Row.Key = Group.Key + TEXT(".") + Row.Name;
			Row.Base = ASC->GetNumericAttributeBase(Attr);
			Row.Current = ASC->GetNumericAttribute(Attr);
			if (const TArray<FGasModifierRow>* Mods = ModifiersByAttribute.Find(Attr))
			{
				Row.Modifiers = *Mods;
				for (FGasModifierRow& Mod : Row.Modifiers)
				{
					Mod.Key = Row.Key + TEXT("|") + Mod.Key;
				}
			}
		}
	}

	return S;
}

FString GasSampler::SnapshotToText(const FGasSnapshot& S)
{
	FString Out;
	Out += FString::Printf(TEXT("GAS snapshot @ %.2f s\n"), S.SampleTime);
	Out += FString::Printf(TEXT("Component: %s\nOwner: %s (%s)\nAvatar: %s (%s)\n\n"),
		*S.ComponentName, *S.OwnerName, *S.OwnerClass, *S.AvatarName, *S.AvatarClass);

	Out += TEXT("== Abilities ==\n");
	for (const FGasAbilityRow& A : S.Abilities)
	{
		Out += FString::Printf(TEXT("%s\tLvl %d\t%s\tActive (%d)\tInput %s\t%s\n"),
			*A.Name, A.Level, *A.State, A.ActiveCount,
			A.InputID == INDEX_NONE ? TEXT("None") : *FString::FromInt(A.InputID), *A.Handle);
	}

	Out += TEXT("\n== Owned tags ==\n");
	for (const FGasTagRow& T : S.OwnedTags)
	{
		Out += FString::Printf(TEXT("%s\t%d\n"), *T.TagName, T.Count);
	}
	Out += TEXT("\n== Blocked ability tags ==\n");
	for (const FGasTagRow& T : S.BlockedTags)
	{
		Out += FString::Printf(TEXT("%s\tn/a\n"), *T.TagName);
	}

	Out += TEXT("\n== Effects ==\n");
	for (const FGasEffectRow& E : S.Effects)
	{
		Out += FString::Printf(TEXT("%s\tStacks %d\tDuration %s\tRemaining %s\t%s\tInstigator %s\tCauser %s\tSource %s\n"),
			*E.Name, E.Stacks, *FormatSeconds(E.Duration), *FormatSeconds(E.Remaining), *E.State,
			*E.Instigator, *E.Causer, *E.SourceObject);
		for (const FGasEffectModifierRow& M : E.Modifiers)
		{
			Out += FString::Printf(TEXT("\t%s %s %.3f\n"), *M.Attribute, *M.Op, M.Magnitude);
		}
	}

	Out += TEXT("\n== Attributes ==\n");
	for (const FGasAttrSetGroup& G : S.AttributeSets)
	{
		Out += FString::Printf(TEXT("[%s]\n"), *G.SetName);
		for (const FGasAttributeRow& A : G.Attributes)
		{
			Out += FString::Printf(TEXT("\t%s\tCurrent %.3f\tBase %.3f\tChange %+.3f\n"), *A.Name, A.Current, A.Base, A.Change());
			for (const FGasModifierRow& M : A.Modifiers)
			{
				Out += FString::Printf(TEXT("\t\t%s %.3f from %s%s\n"), *M.Op, M.Magnitude, *M.EffectName,
					M.bFromInhibited ? TEXT(" (inhibited)") : TEXT(""));
			}
		}
	}
	return Out;
}
