#pragma once

#include "CoreMinimal.h"
#include "GasSnapshot.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Input/SComboBox.h"

class SGasPageBase;
class SWidgetSwitcher;
class UAbilitySystemComponent;

/**
 * Root widget of the GAS Debugger tab.
 *  - Discovers ability system components in the selected PIE world every 0.5 s.
 *  - Samples the selected component into an FGasSnapshot every 0.1 s (skipped while paused).
 *  - Pages only ever read the snapshot; per-component page state is kept in PageStates.
 */
class SGasDebuggerTab : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SGasDebuggerTab) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SGasDebuggerTab() override;

private:
	// Timers
	EActiveTimerReturnType TickDiscovery(double InCurrentTime, float InDeltaTime);
	EActiveTimerReturnType TickSample(double InCurrentTime, float InDeltaTime);

	// Session
	void OnBeginPIE(bool bIsSimulating);
	void OnEndPIE(bool bIsSimulating);
	void ResetSession();
	void RefreshDiscovery();

	// Worlds
	void OnWorldSelected(TSharedPtr<FGasWorldEntry> Entry, ESelectInfo::Type SelectInfo);
	TSharedRef<SWidget> OnGenerateWorldWidget(TSharedPtr<FGasWorldEntry> Entry) const;
	FText GetSelectedWorldText() const;

	// Components
	void ApplyComponentFilter();
	TSharedRef<ITableRow> OnGenerateComponentRow(TSharedPtr<FGasComponentEntry> Entry, const TSharedRef<STableViewBase>& Owner);
	void OnComponentSelected(TSharedPtr<FGasComponentEntry> Entry, ESelectInfo::Type SelectInfo);
	void SelectComponent(const TSharedPtr<FGasComponentEntry>& Entry);

	// Inspector
	void SampleNow();
	void UpdatePages();
	void SetActivePage(int32 PageIndex);
	int32 GetActivePage() const;
	FReply OnTogglePause();
	FReply OnCopySnapshot();
	FText GetHeaderText() const;
	FText GetStatusText() const;
	FSlateColor GetStatusColor() const;
	EVisibility GetStatusVisibility() const;

	// PIE worlds
	TArray<TSharedPtr<FGasWorldEntry>> Worlds;
	TSharedPtr<FGasWorldEntry> SelectedWorld;
	TSharedPtr<SComboBox<TSharedPtr<FGasWorldEntry>>> WorldCombo;

	// Components
	TMap<TWeakObjectPtr<UAbilitySystemComponent>, TSharedPtr<FGasComponentEntry>> ComponentCache;
	TArray<TSharedPtr<FGasComponentEntry>> AllComponents;
	TArray<TSharedPtr<FGasComponentEntry>> FilteredComponents;
	TSharedPtr<SListView<TSharedPtr<FGasComponentEntry>>> ComponentList;
	FString ComponentFilter;

	// Selection
	TWeakObjectPtr<UAbilitySystemComponent> SelectedASC;
	TSharedPtr<FGasComponentEntry> SelectedEntry;
	FString LostTargetName;

	// Inspector state
	TSharedPtr<const FGasSnapshot> Snapshot;
	TMap<TWeakObjectPtr<UAbilitySystemComponent>, TSharedPtr<FGasPageState>> PageStates;
	TSharedPtr<FGasPageState> CurrentState;
	TArray<TSharedPtr<SGasPageBase>> Pages;
	TSharedPtr<SWidgetSwitcher> PageSwitcher;
	FString PageSearch;
	int32 DefaultPage = 0;
	bool bPaused = false;
	bool bPieEnded = false;

	FDelegateHandle BeginPIEHandle;
	FDelegateHandle EndPIEHandle;
};
