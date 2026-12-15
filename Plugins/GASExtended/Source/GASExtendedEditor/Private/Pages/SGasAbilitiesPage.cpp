#include "SGasPages.h"

#include "GasListUtils.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SHeaderRow.h"
#include "Widgets/Views/STableRow.h"

#define LOCTEXT_NAMESPACE "GASExtended.Abilities"

namespace GasAbilityColumns
{
	static const FName Name("Name");
	static const FName Level("Level");
	static const FName State("State");
	static const FName Active("Active");
	static const FName Input("Input");
	static const FName Handle("Handle");
}

class SGasAbilityRow : public SMultiColumnTableRow<TSharedPtr<FGasAbilityRow>>
{
public:
	SLATE_BEGIN_ARGS(SGasAbilityRow) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, const TSharedRef<STableViewBase>& Owner, TSharedPtr<FGasAbilityRow> InItem)
	{
		Item = InItem;
		SMultiColumnTableRow::Construct(FSuperRowType::FArguments(), Owner);
	}

	virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& Column) override
	{
		TSharedPtr<FGasAbilityRow> Row = Item;
		TAttribute<FText> Text;

		if (Column == GasAbilityColumns::Name)
		{
			Text = TAttribute<FText>::CreateLambda([Row] { return FText::FromString(Row->Name); });
		}
		else if (Column == GasAbilityColumns::Level)
		{
			Text = TAttribute<FText>::CreateLambda([Row] { return FText::AsNumber(Row->Level); });
		}
		else if (Column == GasAbilityColumns::State)
		{
			Text = TAttribute<FText>::CreateLambda([Row]
			{
				return FText::FromString(Row->bInputPressed ? Row->State + TEXT(" (input held)") : Row->State);
			});
		}
		else if (Column == GasAbilityColumns::Active)
		{
			Text = TAttribute<FText>::CreateLambda([Row] { return FText::FromString(FString::Printf(TEXT("Active (%d)"), Row->ActiveCount)); });
		}
		else if (Column == GasAbilityColumns::Input)
		{
			Text = TAttribute<FText>::CreateLambda([Row]
			{
				return Row->InputID == INDEX_NONE ? LOCTEXT("Unbound", "None") : FText::AsNumber(Row->InputID);
			});
		}
		else
		{
			Text = TAttribute<FText>::CreateLambda([Row] { return FText::FromString(Row->Handle); });
		}

		return SNew(SBox)
			.Padding(FMargin(4.f, 2.f))
			[
				SNew(STextBlock)
				.Text(Text)
				.ToolTipText_Lambda([Row]
				{
					return FText::FromString(FString::Printf(TEXT("%s\nHandle: %s\nAsset tags: %s"),
						*Row->Name, *Row->Handle, Row->AssetTags.IsEmpty() ? TEXT("None") : *Row->AssetTags));
				})
				.ColorAndOpacity_Lambda([Row]
				{
					if (Row->State == TEXT("Pending remove")) return GasListUtils::PendingColor();
					return Row->bActive ? GasListUtils::ActiveColor() : GasListUtils::NormalColor();
				})
			];
	}

private:
	TSharedPtr<FGasAbilityRow> Item;
};

void SGasAbilitiesPage::Construct(const FArguments&)
{
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SAssignNew(ListView, SListView<TSharedPtr<FGasAbilityRow>>)
			.ListItemsSource(&Items)
			.SelectionMode(ESelectionMode::Single)
			.OnGenerateRow(this, &SGasAbilitiesPage::OnGenerateRow)
			.HeaderRow
			(
				SNew(SHeaderRow)
				+ SHeaderRow::Column(GasAbilityColumns::Name).DefaultLabel(LOCTEXT("ColName", "Ability")).FillWidth(0.34f)
				+ SHeaderRow::Column(GasAbilityColumns::Level).DefaultLabel(LOCTEXT("ColLevel", "Lvl")).FillWidth(0.07f)
				+ SHeaderRow::Column(GasAbilityColumns::State).DefaultLabel(LOCTEXT("ColState", "State")).FillWidth(0.18f)
				+ SHeaderRow::Column(GasAbilityColumns::Active).DefaultLabel(LOCTEXT("ColActive", "Active")).FillWidth(0.12f)
				+ SHeaderRow::Column(GasAbilityColumns::Input).DefaultLabel(LOCTEXT("ColInput", "Input ID")).FillWidth(0.1f)
				+ SHeaderRow::Column(GasAbilityColumns::Handle).DefaultLabel(LOCTEXT("ColHandle", "Handle")).FillWidth(0.19f)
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
	];
}

void SGasAbilitiesPage::SetPageState(const TSharedPtr<FGasPageState>& InState)
{
	SGasPageBase::SetPageState(InState);
	Items.Reset();
	ListView->RequestListRefresh();
}

void SGasAbilitiesPage::Update(const TSharedPtr<const FGasSnapshot>& Snapshot, const FString& Search)
{
	TArray<FGasAbilityRow> Filtered;
	if (Snapshot.IsValid())
	{
		for (const FGasAbilityRow& Row : Snapshot->Abilities)
		{
			if (GasListUtils::Matches(Search, Row.Name) || GasListUtils::Matches(Search, Row.AssetTags) || GasListUtils::Matches(Search, Row.State))
			{
				Filtered.Add(Row);
			}
		}
		EmptyText = Snapshot->Abilities.Num() == 0
			? LOCTEXT("NoAbilities", "No abilities granted to this component.")
			: LOCTEXT("NoMatches", "No abilities match the search.");
	}
	else
	{
		EmptyText = FText::GetEmpty();
	}

	if (GasListUtils::SyncItems(Items, Filtered))
	{
		ListView->RequestListRefresh();
	}
}

TSharedRef<ITableRow> SGasAbilitiesPage::OnGenerateRow(TSharedPtr<FGasAbilityRow> Item, const TSharedRef<STableViewBase>& Owner)
{
	return SNew(SGasAbilityRow, Owner, Item);
}

#undef LOCTEXT_NAMESPACE
