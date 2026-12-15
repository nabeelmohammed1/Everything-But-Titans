#pragma once

#include "CoreMinimal.h"
#include "GasSnapshot.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/STreeView.h"

/** Common interface for the four inspector pages. Pages only ever read the snapshot. */
class SGasPageBase : public SCompoundWidget
{
public:
	/** Called after every sample, and when the search text changes (also while paused). Snapshot may be null. */
	virtual void Update(const TSharedPtr<const FGasSnapshot>& Snapshot, const FString& Search) = 0;

	/** Called when the inspected component changes; State is that component's remembered UI state. */
	virtual void SetPageState(const TSharedPtr<FGasPageState>& InState) { State = InState; }

protected:
	TSharedPtr<FGasPageState> State;
};

// ---------------------------------------------------------------------------------------------

class SGasAbilitiesPage : public SGasPageBase
{
public:
	SLATE_BEGIN_ARGS(SGasAbilitiesPage) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Update(const TSharedPtr<const FGasSnapshot>& Snapshot, const FString& Search) override;
	virtual void SetPageState(const TSharedPtr<FGasPageState>& InState) override;

private:
	TSharedRef<ITableRow> OnGenerateRow(TSharedPtr<FGasAbilityRow> Item, const TSharedRef<STableViewBase>& Owner);

	TArray<TSharedPtr<FGasAbilityRow>> Items;
	TSharedPtr<SListView<TSharedPtr<FGasAbilityRow>>> ListView;
	FText EmptyText;
};

// ---------------------------------------------------------------------------------------------

class SGasTagsPage : public SGasPageBase
{
public:
	SLATE_BEGIN_ARGS(SGasTagsPage) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Update(const TSharedPtr<const FGasSnapshot>& Snapshot, const FString& Search) override;
	virtual void SetPageState(const TSharedPtr<FGasPageState>& InState) override;

private:
	TSharedRef<ITableRow> OnGenerateRow(TSharedPtr<FGasTagRow> Item, const TSharedRef<STableViewBase>& Owner);
	void Rebuild();

	TSharedPtr<const FGasSnapshot> LastSnapshot;
	FString LastSearch;

	TArray<TSharedPtr<FGasTagRow>> OwnedItems;
	TArray<TSharedPtr<FGasTagRow>> BlockedItems;
	TSharedPtr<SListView<TSharedPtr<FGasTagRow>>> OwnedList;
	TSharedPtr<SListView<TSharedPtr<FGasTagRow>>> BlockedList;
};

// ---------------------------------------------------------------------------------------------

class SGasEffectsPage : public SGasPageBase
{
public:
	SLATE_BEGIN_ARGS(SGasEffectsPage) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Update(const TSharedPtr<const FGasSnapshot>& Snapshot, const FString& Search) override;
	virtual void SetPageState(const TSharedPtr<FGasPageState>& InState) override;

private:
	TSharedRef<ITableRow> OnGenerateRow(TSharedPtr<FGasEffectRow> Item, const TSharedRef<STableViewBase>& Owner);
	void OnSelectionChanged(TSharedPtr<FGasEffectRow> Item, ESelectInfo::Type SelectInfo);
	TSharedPtr<FGasEffectRow> GetSelectedItem() const;
	void RestoreSelection();
	FText GetDetailsText() const;

	TArray<TSharedPtr<FGasEffectRow>> Items;
	TSharedPtr<SListView<TSharedPtr<FGasEffectRow>>> ListView;
	FText EmptyText;
	bool bRestoringSelection = false;
};

// ---------------------------------------------------------------------------------------------

/** Node of the Attributes tree: Attribute Set -> Attribute -> Modifier. */
struct FGasAttrNode
{
	enum class EKind : uint8 { Set, Attribute, Modifier };

	EKind Kind = EKind::Set;
	FString Key;
	FString Label;
	float Current = 0.f;
	float Base = 0.f;
	FString Op;
	FString EffectName;
	float Magnitude = 0.f;
	int32 Stacks = 1;
	bool bInhibited = false;
	TArray<TSharedPtr<FGasAttrNode>> Children;
};

class SGasAttributesPage : public SGasPageBase
{
public:
	SLATE_BEGIN_ARGS(SGasAttributesPage) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Update(const TSharedPtr<const FGasSnapshot>& Snapshot, const FString& Search) override;
	virtual void SetPageState(const TSharedPtr<FGasPageState>& InState) override;

private:
	TSharedRef<ITableRow> OnGenerateRow(TSharedPtr<FGasAttrNode> Item, const TSharedRef<STableViewBase>& Owner);
	void OnGetChildren(TSharedPtr<FGasAttrNode> Item, TArray<TSharedPtr<FGasAttrNode>>& OutChildren);
	void OnExpansionChanged(TSharedPtr<FGasAttrNode> Item, bool bExpanded);
	TSharedPtr<FGasAttrNode> FindOrMakeNode(const FString& Key, TMap<FString, TSharedPtr<FGasAttrNode>>& NewCache);
	void ApplyExpansion(const TArray<TSharedPtr<FGasAttrNode>>& Nodes);

	TArray<TSharedPtr<FGasAttrNode>> Roots;
	TMap<FString, TSharedPtr<FGasAttrNode>> NodeCache;
	TSharedPtr<STreeView<TSharedPtr<FGasAttrNode>>> TreeView;
	FText EmptyText;
	bool bApplyingExpansion = false;
};
