#include "SGasPages.h"

#include "GasListUtils.h"
#include "GasSampler.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SHeaderRow.h"
#include "Widgets/Views/STableRow.h"
#include "Styling/AppStyle.h"

#define LOCTEXT_NAMESPACE "GASExtended.Effects"

namespace GasEffectColumns
{
	static const FName Name("Name");
	static const FName Stacks("Stacks");
	static const FName Duration("Duration");
	static const FName Remaining("Remaining");
	static const FName State("State");
}

class SGasEffectRow : public SMultiColumnTableRow<TSharedPtr<FGasEffectRow>>
{
public:
	SLATE_BEGIN_ARGS(SGasEffectRow) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, const TSharedRef<STableViewBase>& Owner, TSharedPtr<FGasEffectRow> InItem)
	{
		Item = InItem;
		SMultiColumnTableRow::Construct(FSuperRowType::FArguments(), Owner);
	}

	virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& Column) override
	{
		TSharedPtr<FGasEffectRow> Row = Item;
		TAttribute<FText> Text;

		if (Column == GasEffectColumns::Name)
		{
			Text = TAttribute<FText>::CreateLambda([Row] { return FText::FromString(Row->Name); });
		}
		else if (Column == GasEffectColumns::Stacks)
		{
			Text = TAttribute<FText>::CreateLambda([Row] { return FText::AsNumber(Row->Stacks); });
		}
		else if (Column == GasEffectColumns::Duration)
		{
			Text = TAttribute<FText>::CreateLambda([Row]
			{
				FString Out = GasSampler::FormatSeconds(Row->Duration);
				if (Row->Period > 0.f)
				{
					Out += FString::Printf(TEXT(" (period %.2f s)"), Row->Period);
				}
				return FText::FromString(Out);
			});
		}
		else if (Column == GasEffectColumns::Remaining)
		{
			Text = TAttribute<FText>::CreateLambda([Row] { return FText::FromString(GasSampler::FormatSeconds(Row->Remaining)); });
		}
		else
		{
			Text = TAttribute<FText>::CreateLambda([Row] { return FText::FromString(Row->State); });
		}

		return SNew(SBox)
			.Padding(FMargin(4.f, 2.f))
			[
				SNew(STextBlock)
				.Text(Text)
				.ColorAndOpacity_Lambda([Row]
				{
					if (Row->State == TEXT("Pending remove")) return GasListUtils::PendingColor();
					return Row->bInhibited ? GasListUtils::InhibitedColor() : GasListUtils::NormalColor();
				})
			];
	}

private:
	TSharedPtr<FGasEffectRow> Item;
};

void SGasEffectsPage::Construct(const FArguments&)
{
	ChildSlot
	[
		SNew(SSplitter)
		.Orientation(Orient_Vertical)
		+ SSplitter::Slot()
		.Value(0.6f)
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SAssignNew(ListView, SListView<TSharedPtr<FGasEffectRow>>)
				.ListItemsSource(&Items)
				.SelectionMode(ESelectionMode::Single)
				.OnGenerateRow(this, &SGasEffectsPage::OnGenerateRow)
				.OnSelectionChanged(this, &SGasEffectsPage::OnSelectionChanged)
				.HeaderRow
				(
					SNew(SHeaderRow)
					+ SHeaderRow::Column(GasEffectColumns::Name).DefaultLabel(LOCTEXT("ColName", "Effect")).FillWidth(0.36f)
					+ SHeaderRow::Column(GasEffectColumns::Stacks).DefaultLabel(LOCTEXT("ColStacks", "Stacks")).FillWidth(0.1f)
					+ SHeaderRow::Column(GasEffectColumns::Duration).DefaultLabel(LOCTEXT("ColDuration", "Duration")).FillWidth(0.2f)
					+ SHeaderRow::Column(GasEffectColumns::Remaining).DefaultLabel(LOCTEXT("ColRemaining", "Remaining")).FillWidth(0.16f)
					+ SHeaderRow::Column(GasEffectColumns::State).DefaultLabel(LOCTEXT("ColState", "State")).FillWidth(0.18f)
				)
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text_Lambda([this] { return EmptyText; })
				.ColorAndOpacity(GasListUtils::DimColor())
				.Visibility_Lambda([this] { return Items.Num() == 0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			]
		]
		+ SSplitter::Slot()
		.Value(0.4f)
		[
			SNew(SBorder)
			.BorderImage(FAppStyle::GetBrush("ToolPanel.GroupBorder"))
			.Padding(6.f)
			[
				SNew(SScrollBox)
				+ SScrollBox::Slot()
				[
					SNew(STextBlock)
					.Text(this, &SGasEffectsPage::GetDetailsText)
					.AutoWrapText(true)
				]
			]
		]
	];
}

void SGasEffectsPage::SetPageState(const TSharedPtr<FGasPageState>& InState)
{
	SGasPageBase::SetPageState(InState);
	Items.Reset();
	ListView->ClearSelection();
	ListView->RequestListRefresh();
}

void SGasEffectsPage::Update(const TSharedPtr<const FGasSnapshot>& Snapshot, const FString& Search)
{
	TArray<FGasEffectRow> Filtered;
	if (Snapshot.IsValid())
	{
		for (const FGasEffectRow& Row : Snapshot->Effects)
		{
			if (GasListUtils::Matches(Search, Row.Name) || GasListUtils::Matches(Search, Row.State)
				|| GasListUtils::Matches(Search, Row.GrantedTags) || GasListUtils::Matches(Search, Row.Instigator))
			{
				Filtered.Add(Row);
			}
		}
		EmptyText = Snapshot->Effects.Num() == 0
			? LOCTEXT("NoEffects", "No active gameplay effects.")
			: LOCTEXT("NoMatches", "No effects match the search.");
	}
	else
	{
		EmptyText = FText::GetEmpty();
	}

	if (GasListUtils::SyncItems(Items, Filtered))
	{
		ListView->RequestListRefresh();
	}
	RestoreSelection();
}

void SGasEffectsPage::RestoreSelection()
{
	if (!State.IsValid() || State->SelectedEffectKey.IsEmpty())
	{
		return;
	}

	TSharedPtr<FGasEffectRow> Wanted = GetSelectedItem();
	TArray<TSharedPtr<FGasEffectRow>> Current = ListView->GetSelectedItems();
	if (Wanted.IsValid() && (Current.Num() != 1 || Current[0] != Wanted))
	{
		TGuardValue<bool> Guard(bRestoringSelection, true);
		ListView->SetSelection(Wanted, ESelectInfo::Direct);
	}
}

void SGasEffectsPage::OnSelectionChanged(TSharedPtr<FGasEffectRow> Item, ESelectInfo::Type SelectInfo)
{
	if (bRestoringSelection || !State.IsValid())
	{
		return;
	}
	// Keep the remembered selection when the effect simply disappears from the list (expired or filtered).
	if (Item.IsValid())
	{
		State->SelectedEffectKey = Item->Key;
	}
	else if (SelectInfo != ESelectInfo::Direct)
	{
		State->SelectedEffectKey.Reset();
	}
}

TSharedPtr<FGasEffectRow> SGasEffectsPage::GetSelectedItem() const
{
	if (!State.IsValid() || State->SelectedEffectKey.IsEmpty())
	{
		return nullptr;
	}
	for (const TSharedPtr<FGasEffectRow>& Item : Items)
	{
		if (Item->Key == State->SelectedEffectKey)
		{
			return Item;
		}
	}
	return nullptr;
}

FText SGasEffectsPage::GetDetailsText() const
{
	const TSharedPtr<FGasEffectRow> Row = GetSelectedItem();
	if (!Row.IsValid())
	{
		if (State.IsValid() && !State->SelectedEffectKey.IsEmpty())
		{
			return LOCTEXT("EffectGone", "The selected effect is no longer active (or is hidden by the search).");
		}
		return LOCTEXT("SelectEffect", "Select an effect to see its context and modifiers.");
	}

	FString Out;
	Out += FString::Printf(TEXT("%s\n"), *Row->Name);
	Out += FString::Printf(TEXT("Handle: %s    Level: %s    State: %s\n\n"), *Row->Handle, *GasListUtils::FormatFloat(Row->Level), *Row->State);
	Out += FString::Printf(TEXT("Instigator:     %s\n"), *Row->Instigator);
	Out += FString::Printf(TEXT("Effect causer:  %s\n"), *Row->Causer);
	Out += FString::Printf(TEXT("Source object:  %s\n\n"), *Row->SourceObject);
	Out += FString::Printf(TEXT("Granted tags: %s\n\n"), *Row->GrantedTags);

	if (Row->Modifiers.Num() == 0)
	{
		Out += TEXT("Modifiers: none");
	}
	else
	{
		Out += TEXT("Modifiers (evaluated magnitude per stack):\n");
		for (const FGasEffectModifierRow& Mod : Row->Modifiers)
		{
			Out += FString::Printf(TEXT("  %s  %s  %s\n"), *Mod.Attribute, *Mod.Op, *GasListUtils::FormatFloat(Mod.Magnitude));
		}
	}
	if (Row->bInhibited)
	{
		Out += TEXT("\nThis effect is inhibited: its modifiers and granted tags are not currently applied.");
	}
	return FText::FromString(Out);
}

TSharedRef<ITableRow> SGasEffectsPage::OnGenerateRow(TSharedPtr<FGasEffectRow> Item, const TSharedRef<STableViewBase>& Owner)
{
	return SNew(SGasEffectRow, Owner, Item);
}

#undef LOCTEXT_NAMESPACE
