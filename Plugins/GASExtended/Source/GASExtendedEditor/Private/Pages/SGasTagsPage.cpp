#include "SGasPages.h"

#include "GasListUtils.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SHeaderRow.h"
#include "Widgets/Views/STableRow.h"

#define LOCTEXT_NAMESPACE "GASExtended.Tags"

namespace GasTagColumns
{
	static const FName Tag("Tag");
	static const FName Count("Count");
}

class SGasTagRow : public SMultiColumnTableRow<TSharedPtr<FGasTagRow>>
{
public:
	SLATE_BEGIN_ARGS(SGasTagRow) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, const TSharedRef<STableViewBase>& Owner, TSharedPtr<FGasTagRow> InItem)
	{
		Item = InItem;
		SMultiColumnTableRow::Construct(FSuperRowType::FArguments(), Owner);
	}

	virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& Column) override
	{
		TSharedPtr<FGasTagRow> Row = Item;
		if (Column == GasTagColumns::Tag)
		{
			return SNew(SBox).Padding(FMargin(4.f, 2.f))
				[
					SNew(STextBlock).Text_Lambda([Row] { return FText::FromString(Row->TagName); })
				];
		}

		return SNew(SBox).Padding(FMargin(4.f, 2.f))
			[
				SNew(STextBlock)
				.Text_Lambda([Row] { return Row->Count == INDEX_NONE ? LOCTEXT("NA", "n/a") : FText::AsNumber(Row->Count); })
				.ToolTipText_Lambda([Row]
				{
					return Row->Count == INDEX_NONE
						? LOCTEXT("NATooltip", "GAS does not expose reference counts for blocked ability tags.")
						: LOCTEXT("CountTooltip", "Combined count from every source (effects, loose tags, replication). Per-source breakdown is not available.");
				})
				.ColorAndOpacity(Row->Count == INDEX_NONE ? GasListUtils::DimColor() : GasListUtils::NormalColor())
			];
	}

private:
	TSharedPtr<FGasTagRow> Item;
};

static TSharedRef<SHeaderRow> MakeTagHeader(const FText& TagLabel)
{
	return SNew(SHeaderRow)
		+ SHeaderRow::Column(GasTagColumns::Tag).DefaultLabel(TagLabel).FillWidth(0.8f)
		+ SHeaderRow::Column(GasTagColumns::Count).DefaultLabel(LOCTEXT("ColCount", "Count")).FillWidth(0.2f);
}

void SGasTagsPage::Construct(const FArguments&)
{
	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(4.f)
		[
			SNew(SCheckBox)
			.IsChecked_Lambda([this] { return State.IsValid() && State->bCueTagsOnly ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([this](ECheckBoxState NewState)
			{
				if (State.IsValid())
				{
					State->bCueTagsOnly = NewState == ECheckBoxState::Checked;
				}
				Rebuild();
			})
			[
				SNew(STextBlock)
				.Text(LOCTEXT("CueOnly", "Cue tags only (GameplayCue.*)"))
				.ToolTipText(LOCTEXT("CueOnlyTip", "Narrow owned tags to the GameplayCue hierarchy. One-shot cue events are not recorded."))
			]
		]
		+ SVerticalBox::Slot()
		.FillHeight(1.f)
		[
			SNew(SSplitter)
			.Orientation(Orient_Vertical)
			+ SSplitter::Slot()
			.Value(0.65f)
			[
				SAssignNew(OwnedList, SListView<TSharedPtr<FGasTagRow>>)
				.ListItemsSource(&OwnedItems)
				.OnGenerateRow(this, &SGasTagsPage::OnGenerateRow)
				.HeaderRow(MakeTagHeader(LOCTEXT("OwnedTags", "Owned tags")))
			]
			+ SSplitter::Slot()
			.Value(0.35f)
			[
				SAssignNew(BlockedList, SListView<TSharedPtr<FGasTagRow>>)
				.ListItemsSource(&BlockedItems)
				.OnGenerateRow(this, &SGasTagsPage::OnGenerateRow)
				.HeaderRow(MakeTagHeader(LOCTEXT("BlockedTags", "Blocking ability tags")))
			]
		]
	];
}

void SGasTagsPage::SetPageState(const TSharedPtr<FGasPageState>& InState)
{
	SGasPageBase::SetPageState(InState);
	LastSnapshot.Reset();
	OwnedItems.Reset();
	BlockedItems.Reset();
	OwnedList->RequestListRefresh();
	BlockedList->RequestListRefresh();
}

void SGasTagsPage::Update(const TSharedPtr<const FGasSnapshot>& Snapshot, const FString& Search)
{
	LastSnapshot = Snapshot;
	LastSearch = Search;
	Rebuild();
}

void SGasTagsPage::Rebuild()
{
	const bool bCueOnly = State.IsValid() && State->bCueTagsOnly;

	TArray<FGasTagRow> Owned;
	TArray<FGasTagRow> Blocked;
	if (LastSnapshot.IsValid())
	{
		for (const FGasTagRow& Row : LastSnapshot->OwnedTags)
		{
			if ((!bCueOnly || Row.bIsCue) && GasListUtils::Matches(LastSearch, Row.TagName))
			{
				Owned.Add(Row);
			}
		}
		for (const FGasTagRow& Row : LastSnapshot->BlockedTags)
		{
			if (GasListUtils::Matches(LastSearch, Row.TagName))
			{
				Blocked.Add(Row);
			}
		}
	}

	if (GasListUtils::SyncItems(OwnedItems, Owned))
	{
		OwnedList->RequestListRefresh();
	}
	if (GasListUtils::SyncItems(BlockedItems, Blocked))
	{
		BlockedList->RequestListRefresh();
	}
}

TSharedRef<ITableRow> SGasTagsPage::OnGenerateRow(TSharedPtr<FGasTagRow> Item, const TSharedRef<STableViewBase>& Owner)
{
	return SNew(SGasTagRow, Owner, Item);
}

#undef LOCTEXT_NAMESPACE
