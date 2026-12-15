#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtrTemplates.h"

class UAbilitySystemComponent;
class UWorld;

/**
 * Plain data copied out of a live UAbilitySystemComponent. The UI only ever reads these structs,
 * never live GAS objects, so redraws are GC-safe and pausing is just "stop replacing the snapshot".
 */

struct FGasAbilityRow
{
	FString Key;            // spec handle, stable across samples
	FString Name;
	FString Handle;
	FString State;          // Active / Idle / Pending remove
	FString AssetTags;
	int32 Level = 0;
	int32 ActiveCount = 0;
	int32 InputID = INDEX_NONE;
	bool bActive = false;
	bool bInputPressed = false;
};

struct FGasTagRow
{
	FString Key;
	FString TagName;
	int32 Count = 0;        // INDEX_NONE = n/a (count not exposed by GAS)
	bool bIsCue = false;
};

struct FGasEffectModifierRow
{
	FString Attribute;
	FString Op;
	float Magnitude = 0.f;
};

struct FGasEffectRow
{
	FString Key;            // active effect handle
	FString Name;
	FString Handle;
	FString State;          // Active / Inhibited / Pending remove
	FString Instigator;
	FString Causer;
	FString SourceObject;
	FString GrantedTags;
	TArray<FGasEffectModifierRow> Modifiers;
	int32 Stacks = 0;
	float Duration = 0.f;   // <0 infinite, 0 instant
	float Remaining = 0.f;  // <0 infinite
	float Period = 0.f;     // <=0 not periodic
	float Level = 0.f;
	bool bInhibited = false;
};

struct FGasModifierRow
{
	FString Key;
	FString EffectName;
	FString EffectHandle;
	FString Op;
	float Magnitude = 0.f;
	int32 Stacks = 1;
	bool bFromInhibited = false;
};

struct FGasAttributeRow
{
	FString Key;
	FString Name;
	float Base = 0.f;
	float Current = 0.f;
	TArray<FGasModifierRow> Modifiers;

	float Change() const { return Current - Base; }
};

struct FGasAttrSetGroup
{
	FString Key;
	FString SetName;
	TArray<FGasAttributeRow> Attributes;
};

struct FGasSnapshot
{
	double SampleTime = 0.0;
	FString OwnerName;
	FString OwnerClass;
	FString AvatarName;
	FString AvatarClass;
	FString ComponentName;
	TArray<FGasAbilityRow> Abilities;
	TArray<FGasTagRow> OwnedTags;
	TArray<FGasTagRow> BlockedTags;
	TArray<FGasEffectRow> Effects;
	TArray<FGasAttrSetGroup> AttributeSets;
};

/** One row of the component browser. */
struct FGasComponentEntry
{
	TWeakObjectPtr<UAbilitySystemComponent> Component;
	FString OwnerName;
	FString OwnerClass;
	FString AvatarName;
	FString ComponentName;

	FString GetDisplayName() const;
	bool MatchesFilter(const FString& Filter) const;
};

/** One PIE world the user can choose to inspect (server, client 1, ...). */
struct FGasWorldEntry
{
	TWeakObjectPtr<UWorld> World;
	FString Label;
	int32 PIEInstance = INDEX_NONE;
};

/** Per-component UI state, preserved while switching between components. */
struct FGasPageState
{
	int32 PageIndex = 0;
	bool bCueTagsOnly = false;
	FString SelectedEffectKey;
	TSet<FString> ExpandedAttributeKeys;
	bool bAttributesInitialized = false;
};
