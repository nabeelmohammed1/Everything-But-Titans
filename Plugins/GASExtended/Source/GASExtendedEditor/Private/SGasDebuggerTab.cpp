#include "SGasDebuggerTab.h"

#include "GasDiscovery.h"
#include "GasListUtils.h"
#include "GasSampler.h"
#include "Pages/SGasPages.h"

#include "AbilitySystemComponent.h"
#include "Editor.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Input/SSegmentedControl.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/STableRow.h"

#define LOCTEXT_NAMESPACE "GASExtended.Debugger"

namespace
{
	constexpr float DiscoveryInterval = 0.5f;
	constexpr float SampleInterval = 0.1f;
}

void SGasDebuggerTab::Construct(const FArguments&)
{
	TSharedRef<SGasAbilitiesPage> AbilitiesPage = SNew(SGasAbilitiesPage);
	TSharedRef<SGasTagsPage> TagsPage = SNew(SGasTagsPage);
	TSharedRef<SGasEffectsPage> EffectsPage = SNew(SGasEffectsPage);
	TSharedRef<SGasAttributesPage> AttributesPage = SNew(SGasAttributesPage);
	Pages = { AbilitiesPage, TagsPage, EffectsPage, AttributesPage };

	ChildSlot
	[
		SNew(SVerticalBox)

		// ---- Toolbar ------------------------------------------------------------------------
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(4.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(STextBlock).Text(LOCTEXT("World", "World:"))
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				SNew(SBox)
				.MinDesiredWidth(150.f)
				[
					SAssignNew(WorldCombo, SComboBox<TSharedPtr<FGasWorldEntry>>)
					.OptionsSource(&Worlds)
					.OnGenerateWidget(this, &SGasDebuggerTab::OnGenerateWorldWidget)
					.OnSelectionChanged(this, &SGasDebuggerTab::OnWorldSelected)
					.ToolTipText(LOCTEXT("WorldTip", "Multiplayer PIE runs one world per server and client. Choose which one to inspect."))
					[
						SNew(STextBlock).Text(this, &SGasDebuggerTab::GetSelectedWorldText)
					]
				]
			]
			+ SHorizontalBox::Slot()
			.FillWidth(1.f)
			[
				SNullWidget::NullWidget
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(4.f, 0.f)
			[
				SNew(SButton)
				.Text_Lambda([this] { return bPaused ? LOCTEXT("Resume", "Resume") : LOCTEXT("Pause", "Pause"); })
				.ToolTipText(LOCTEXT("PauseTip", "Freeze the displayed sample while gameplay continues. Search and page switching still work."))
				.OnClicked(this, &SGasDebuggerTab::OnTogglePause)
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(4.f, 0.f)
			[
				SNew(SButton)
				.Text(LOCTEXT("Copy", "Copy snapshot"))
				.ToolTipText(LOCTEXT("CopyTip", "Copy the displayed sample to the clipboard as text."))
				.IsEnabled_Lambda([this] { return Snapshot.IsValid(); })
				.OnClicked(this, &SGasDebuggerTab::OnCopySnapshot)
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(4.f, 0.f, 0.f, 0.f)
			[
				SNew(SBox)
				.WidthOverride(240.f)
				[
					SNew(SSearchBox)
					.HintText(LOCTEXT("SearchHint", "Search page..."))
					.ToolTipText(LOCTEXT("SearchTip", "Filters rows on every page. The query is kept when switching pages and components."))
					.OnTextChanged_Lambda([this](const FText& Text)
					{
						PageSearch = Text.ToString();
						UpdatePages();
					})
				]
			]
		]

		// ---- Status banner ------------------------------------------------------------------
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(4.f, 0.f, 4.f, 4.f)
		[
			SNew(SBorder)
			.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
			.Visibility(this, &SGasDebuggerTab::GetStatusVisibility)
			.Padding(6.f)
			[
				SNew(STextBlock)
				.Text(this, &SGasDebuggerTab::GetStatusText)
				.ColorAndOpacity(this, &SGasDebuggerTab::GetStatusColor)
				.AutoWrapText(true)
			]
		]

		// ---- Body ---------------------------------------------------------------------------
		+ SVerticalBox::Slot()
		.FillHeight(1.f)
		[
			SNew(SSplitter)
			.Orientation(Orient_Horizontal)

			// Component browser
			+ SSplitter::Slot()
			.Value(0.28f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(4.f)
				[
					SNew(SSearchBox)
					.HintText(LOCTEXT("ComponentFilterHint", "Filter by actor, class or component..."))
					.OnTextChanged_Lambda([this](const FText& Text)
					{
						ComponentFilter = Text.ToString();
						ApplyComponentFilter();
					})
				]
				+ SVerticalBox::Slot()
				.FillHeight(1.f)
				[
					SAssignNew(ComponentList, SListView<TSharedPtr<FGasComponentEntry>>)
					.ListItemsSource(&FilteredComponents)
					.SelectionMode(ESelectionMode::Single)
					.OnGenerateRow(this, &SGasDebuggerTab::OnGenerateComponentRow)
					.OnSelectionChanged(this, &SGasDebuggerTab::OnComponentSelected)
				]
			]

			// Inspector
			+ SSplitter::Slot()
			.Value(0.72f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(4.f)
				[
					SNew(STextBlock)
					.Text(this, &SGasDebuggerTab::GetHeaderText)
					.AutoWrapText(true)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(4.f)
				[
					SNew(SSegmentedControl<int32>)
					.Value(this, &SGasDebuggerTab::GetActivePage)
					.OnValueChanged(this, &SGasDebuggerTab::SetActivePage)
					+ SSegmentedControl<int32>::Slot(0).Text(LOCTEXT("PageAbilities", "Abilities"))
					+ SSegmentedControl<int32>::Slot(1).Text(LOCTEXT("PageTags", "Tags"))
					+ SSegmentedControl<int32>::Slot(2).Text(LOCTEXT("PageEffects", "Effects"))
					+ SSegmentedControl<int32>::Slot(3).Text(LOCTEXT("PageAttributes", "Attributes"))
				]
				+ SVerticalBox::Slot()
				.FillHeight(1.f)
				.Padding(4.f, 0.f, 4.f, 4.f)
				[
					SAssignNew(PageSwitcher, SWidgetSwitcher)
					.WidgetIndex(0)
					+ SWidgetSwitcher::Slot() [ AbilitiesPage ]
					+ SWidgetSwitcher::Slot() [ TagsPage ]
					+ SWidgetSwitcher::Slot() [ EffectsPage ]
					+ SWidgetSwitcher::Slot() [ AttributesPage ]
				]
			]
		]
	];

	BeginPIEHandle = FEditorDelegates::BeginPIE.AddSP(this, &SGasDebuggerTab::OnBeginPIE);
	EndPIEHandle = FEditorDelegates::EndPIE.AddSP(this, &SGasDebuggerTab::OnEndPIE);

	// Requested intervals; actual delivery depends on editor scheduling.
	RegisterActiveTimer(DiscoveryInterval, FWidgetActiveTimerDelegate::CreateSP(this, &SGasDebuggerTab::TickDiscovery));
	RegisterActiveTimer(SampleInterval, FWidgetActiveTimerDelegate::CreateSP(this, &SGasDebuggerTab::TickSample));

	RefreshDiscovery();
}

SGasDebuggerTab::~SGasDebuggerTab()
{
	FEditorDelegates::BeginPIE.Remove(BeginPIEHandle);
	FEditorDelegates::EndPIE.Remove(EndPIEHandle);
}

// ---- Timers ---------------------------------------------------------------------------------

EActiveTimerReturnType SGasDebuggerTab::TickDiscovery(double, float)
{
	RefreshDiscovery();
	return EActiveTimerReturnType::Continue;
}

EActiveTimerReturnType SGasDebuggerTab::TickSample(double, float)
{
	if (!bPaused)
	{
		SampleNow();
	}
	return EActiveTimerReturnType::Continue;
}

// ---- Session --------------------------------------------------------------------------------

void SGasDebuggerTab::OnBeginPIE(bool)
{
	bPieEnded = false;
	ResetSession();
}

void SGasDebuggerTab::OnEndPIE(bool)
{
	// EndPIE fires before the PIE worlds are torn down; ignore them from here until the next BeginPIE.
	bPieEnded = true;
	ResetSession();
}

void SGasDebuggerTab::ResetSession()
{
	Worlds.Reset();
	SelectedWorld.Reset();
	ComponentCache.Reset();
	AllComponents.Reset();
	FilteredComponents.Reset();
	PageStates.Reset();
	SelectedASC.Reset();
	SelectedEntry.Reset();
	LostTargetName.Reset();
	CurrentState.Reset();
	Snapshot.Reset();
	bPaused = false;

	if (WorldCombo.IsValid())
	{
		WorldCombo->RefreshOptions();
		WorldCombo->ClearSelection();
	}
	if (ComponentList.IsValid())
	{
		ComponentList->ClearSelection();
		ComponentList->RequestListRefresh();
	}
	for (const TSharedPtr<SGasPageBase>& Page : Pages)
	{
		Page->SetPageState(nullptr);
		Page->Update(nullptr, PageSearch);
	}
}

void SGasDebuggerTab::RefreshDiscovery()
{
	TArray<TSharedPtr<FGasWorldEntry>> NewWorlds;
	if (!bPieEnded)
	{
		GasDiscovery::GetPieWorlds(NewWorlds);
	}

	// Keep the existing entry objects when the set of worlds is unchanged so the combo box stays put.
	bool bWorldsChanged = NewWorlds.Num() != Worlds.Num();
	for (int32 i = 0; !bWorldsChanged && i < NewWorlds.Num(); ++i)
	{
		bWorldsChanged = NewWorlds[i]->World != Worlds[i]->World || NewWorlds[i]->Label != Worlds[i]->Label;
	}

	if (bWorldsChanged)
	{
		TSharedPtr<FGasWorldEntry> Previous = SelectedWorld;
		Worlds = MoveTemp(NewWorlds);
		SelectedWorld.Reset();
		if (Previous.IsValid())
		{
			for (const TSharedPtr<FGasWorldEntry>& Entry : Worlds)
			{
				if (Entry->World == Previous->World)
				{
					SelectedWorld = Entry;
					break;
				}
			}
		}
		if (!SelectedWorld.IsValid() && Worlds.Num() > 0)
		{
			SelectedWorld = Worlds[0];
		}

		WorldCombo->RefreshOptions();
		if (SelectedWorld.IsValid())
		{
			WorldCombo->SetSelectedItem(SelectedWorld);
		}
		else
		{
			WorldCombo->ClearSelection();
		}
	}

	UWorld* World = SelectedWorld.IsValid() ? SelectedWorld->World.Get() : nullptr;
	GasDiscovery::DiscoverComponents(World, ComponentCache, AllComponents);
	ApplyComponentFilter();
}

// ---- Worlds ---------------------------------------------------------------------------------

void SGasDebuggerTab::OnWorldSelected(TSharedPtr<FGasWorldEntry> Entry, ESelectInfo::Type SelectInfo)
{
	if (SelectInfo == ESelectInfo::Direct || !Entry.IsValid() || Entry == SelectedWorld)
	{
		return;
	}

	SelectedWorld = Entry;
	SelectComponent(nullptr);
	ComponentCache.Reset();
	ComponentList->ClearSelection();
	RefreshDiscovery();
}

TSharedRef<SWidget> SGasDebuggerTab::OnGenerateWorldWidget(TSharedPtr<FGasWorldEntry> Entry) const
{
	return SNew(STextBlock).Text(FText::FromString(Entry.IsValid() ? Entry->Label : FString()));
}

FText SGasDebuggerTab::GetSelectedWorldText() const
{
	return SelectedWorld.IsValid() ? FText::FromString(SelectedWorld->Label) : LOCTEXT("NoWorld", "Not in PIE");
}

// ---- Components -----------------------------------------------------------------------------

void SGasDebuggerTab::ApplyComponentFilter()
{
	TArray<TSharedPtr<FGasComponentEntry>> NewFiltered;
	for (const TSharedPtr<FGasComponentEntry>& Entry : AllComponents)
	{
		if (Entry->MatchesFilter(ComponentFilter))
		{
			NewFiltered.Add(Entry);
		}
	}

	if (NewFiltered != FilteredComponents)
	{
		FilteredComponents = MoveTemp(NewFiltered);
		ComponentList->RequestListRefresh();
	}

	// Re-highlight the inspected component if it reappears (e.g. after clearing the filter).
	if (SelectedEntry.IsValid() && FilteredComponents.Contains(SelectedEntry) && !ComponentList->IsItemSelected(SelectedEntry))
	{
		ComponentList->SetSelection(SelectedEntry, ESelectInfo::Direct);
	}
}

TSharedRef<ITableRow> SGasDebuggerTab::OnGenerateComponentRow(TSharedPtr<FGasComponentEntry> Entry, const TSharedRef<STableViewBase>& Owner)
{
	return SNew(STableRow<TSharedPtr<FGasComponentEntry>>, Owner)
		.Padding(FMargin(4.f, 2.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(STextBlock)
				.Text_Lambda([Entry] { return FText::FromString(Entry->OwnerName); })
				.ToolTipText_Lambda([Entry]
				{
					return FText::FromString(FString::Printf(TEXT("Owner: %s (%s)\nAvatar: %s\nComponent: %s"),
						*Entry->OwnerName, *Entry->OwnerClass, *Entry->AvatarName, *Entry->ComponentName));
				})
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(STextBlock)
				.Text_Lambda([Entry] { return FText::FromString(FString::Printf(TEXT("%s  -  %s"), *Entry->ComponentName, *Entry->OwnerClass)); })
				.ColorAndOpacity(GasListUtils::DimColor())
				.Font(FAppStyle::GetFontStyle("SmallFont"))
			]
		];
}

void SGasDebuggerTab::OnComponentSelected(TSharedPtr<FGasComponentEntry> Entry, ESelectInfo::Type SelectInfo)
{
	// Direct selections come from us (restoring highlight); a null selection just means the row was filtered out.
	if (SelectInfo == ESelectInfo::Direct || !Entry.IsValid() || Entry == SelectedEntry)
	{
		return;
	}
	SelectComponent(Entry);
}

void SGasDebuggerTab::SelectComponent(const TSharedPtr<FGasComponentEntry>& Entry)
{
	SelectedEntry = Entry;
	SelectedASC = Entry.IsValid() ? Entry->Component : nullptr;
	LostTargetName = Entry.IsValid() ? Entry->OwnerName : FString();
	Snapshot.Reset();

	if (SelectedASC.IsValid())
	{
		TSharedPtr<FGasPageState>& StateRef = PageStates.FindOrAdd(SelectedASC);
		if (!StateRef.IsValid())
		{
			StateRef = MakeShared<FGasPageState>();
			StateRef->PageIndex = GetActivePage();
		}
		CurrentState = StateRef;
	}
	else
	{
		CurrentState.Reset();
	}

	for (const TSharedPtr<SGasPageBase>& Page : Pages)
	{
		Page->SetPageState(CurrentState);
	}
	PageSwitcher->SetActiveWidgetIndex(GetActivePage());

	// Take one sample immediately (even while paused) so the newly selected component has data.
	SampleNow();
	UpdatePages();
}

// ---- Inspector ------------------------------------------------------------------------------

void SGasDebuggerTab::SampleNow()
{
	if (const UAbilitySystemComponent* ASC = SelectedASC.Get())
	{
		Snapshot = MakeShared<FGasSnapshot>(GasSampler::SampleASC(ASC));
		UpdatePages();
	}
	// A stale SelectedASC is reported by GetStatusText; the last snapshot stays on screen.
}

void SGasDebuggerTab::UpdatePages()
{
	for (const TSharedPtr<SGasPageBase>& Page : Pages)
	{
		Page->Update(Snapshot, PageSearch);
	}
}

void SGasDebuggerTab::SetActivePage(int32 PageIndex)
{
	DefaultPage = PageIndex;
	if (CurrentState.IsValid())
	{
		CurrentState->PageIndex = PageIndex;
	}
	PageSwitcher->SetActiveWidgetIndex(PageIndex);
}

int32 SGasDebuggerTab::GetActivePage() const
{
	return CurrentState.IsValid() ? CurrentState->PageIndex : DefaultPage;
}

FReply SGasDebuggerTab::OnTogglePause()
{
	bPaused = !bPaused;
	if (!bPaused)
	{
		SampleNow();
	}
	return FReply::Handled();
}

FReply SGasDebuggerTab::OnCopySnapshot()
{
	if (Snapshot.IsValid())
	{
		FPlatformApplicationMisc::ClipboardCopy(*GasSampler::SnapshotToText(*Snapshot));
	}
	return FReply::Handled();
}

FText SGasDebuggerTab::GetHeaderText() const
{
	if (!Snapshot.IsValid())
	{
		return FText::GetEmpty();
	}
	return FText::FromString(FString::Printf(TEXT("Owner: %s (%s)     Avatar: %s (%s)     Component: %s     t = %.2f s"),
		*Snapshot->OwnerName, *Snapshot->OwnerClass, *Snapshot->AvatarName, *Snapshot->AvatarClass,
		*Snapshot->ComponentName, Snapshot->SampleTime));
}

FText SGasDebuggerTab::GetStatusText() const
{
	if (Worlds.Num() == 0)
	{
		return LOCTEXT("NotInPIE", "Not in Play In Editor. Start PIE to inspect ability system components.");
	}
	if (SelectedEntry.IsValid() && !SelectedASC.IsValid())
	{
		return FText::Format(LOCTEXT("TargetLost", "Target lost: the inspected component on {0} no longer exists. Showing its last sample."),
			FText::FromString(LostTargetName));
	}
	if (!SelectedEntry.IsValid())
	{
		return AllComponents.Num() == 0
			? LOCTEXT("NoComponents", "No ability system components found in this world.")
			: LOCTEXT("SelectComponent", "Select a component on the left to inspect it.");
	}
	if (bPaused && Snapshot.IsValid())
	{
		return FText::Format(LOCTEXT("Paused", "Paused: showing the sample from t = {0} s. Gameplay continues."),
			FText::AsNumber(Snapshot->SampleTime, &FNumberFormattingOptions::DefaultNoGrouping()));
	}
	return FText::GetEmpty();
}

FSlateColor SGasDebuggerTab::GetStatusColor() const
{
	if (SelectedEntry.IsValid() && !SelectedASC.IsValid())
	{
		return GasListUtils::PendingColor();
	}
	if (bPaused)
	{
		return GasListUtils::InhibitedColor();
	}
	return GasListUtils::NormalColor();
}

EVisibility SGasDebuggerTab::GetStatusVisibility() const
{
	return GetStatusText().IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible;
}

#undef LOCTEXT_NAMESPACE
