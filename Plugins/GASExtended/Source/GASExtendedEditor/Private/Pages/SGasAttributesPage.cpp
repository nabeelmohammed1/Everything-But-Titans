#include "SGasPages.h"

#include "GasListUtils.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SHeaderRow.h"
#include "Widgets/Views/STableRow.h"
#include "Widgets/Views/SExpanderArrow.h"
#include "Styling/AppStyle.h"

#define LOCTEXT_NAMESPACE "GASExtended.Attributes"

namespace GasAttrColumns
{
	static const FName Name("Name");
	static const FName Current("Current");
	static const FName Base("Base");
	static const FName Change("Change");
}

class SGasAttrRow : public SMultiColumnTableRow<TSharedPtr<FGasAttrNode>>
{
public:
	SLATE_BEGIN_ARGS(SGasAttrRow) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, const TSharedRef<STableViewBase>& Owner, TSharedPtr<FGasAttrNode> InItem)
	{
		Item = InItem;
		SMultiColumnTableRow::Construct(FSuperRowType::FArguments(), Owner);
	}

	virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& Column) override
	{
		using EKind = FGasAttrNode::EKind;
		TSharedPtr<FGasAttrNode> Node = Item;

		auto Color = [Node]
		{
			if (Node->Kind == EKind::Modifier)
			{
				return Node->bInhibited ? GasListUtils::InhibitedColor() : GasListUtils::DimColor();
			}
			return GasListUtils::NormalColor();
		};

		if (Column == GasAttrColumns::Name)
		{
			return SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				[
					SNew(SExpanderArrow, SharedThis(this)).IndentAmount(14.f)
				]
				+ SHorizontalBox::Slot()
				.FillWidth(1.f)
				.VAlign(VAlign_Center)
				.Padding(FMargin(2.f, 2.f))
				[
					SNew(STextBlock)
					.Text_Lambda([Node]
					{
						if (Node->Kind != EKind::Modifier)
						{
							return FText::FromString(Node->Label);
						}
						FString Label = FString::Printf(TEXT("%s  from %s"), *Node->Op, *Node->EffectName);
						if (Node->Stacks > 1)
						{
							Label += FString::Printf(TEXT(" (x%d stacks)"), Node->Stacks);
						}
						if (Node->bInhibited)
						{
							Label += TEXT("  [inhibited]");
						}
						return FText::FromString(Label);
					})
					.Font(Node->Kind == EKind::Set ? FAppStyle::GetFontStyle("BoldFont") : FAppStyle::GetFontStyle("NormalFont"))
					.ColorAndOpacity_Lambda(Color)
				];
		}

		TAttribute<FText> Text = TAttribute<FText>::CreateLambda([Node, Column]
		{
			if (Node->Kind == EKind::Set)
			{
				return FText::GetEmpty();
			}
			if (Node->Kind == EKind::Modifier)
			{
				return Column == GasAttrColumns::Current ? FText::FromString(GasListUtils::FormatFloat(Node->Magnitude)) : FText::GetEmpty();
			}
			if (Column == GasAttrColumns::Current) return FText::FromString(GasListUtils::FormatFloat(Node->Current));
			if (Column == GasAttrColumns::Base)    return FText::FromString(GasListUtils::FormatFloat(Node->Base));

			const float Delta = Node->Current - Node->Base;
			if (FMath::IsNearlyZero(Delta))
			{
				return FText::FromString(TEXT("0"));
			}
			return FText::FromString((Delta > 0.f ? TEXT("+") : TEXT("")) + GasListUtils::FormatFloat(Delta));
		});

		return SNew(SBox)
			.Padding(FMargin(4.f, 2.f))
			[
				SNew(STextBlock)
				.Text(Text)
				.ColorAndOpacity_Lambda([Node, Column, Color]
				{
					if (Node->Kind == EKind::Attribute && Column == GasAttrColumns::Change)
					{
						const float Delta = Node->Current - Node->Base;
						if (Delta > KINDA_SMALL_NUMBER)  return GasListUtils::ActiveColor();
						if (Delta < -KINDA_SMALL_NUMBER) return GasListUtils::PendingColor();
						return GasListUtils::DimColor();
					}
					return Color();
				})
			];
	}

private:
	TSharedPtr<FGasAttrNode> Item;
};

void SGasAttributesPage::Construct(const FArguments&)
{
	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(4.f)
		[
			SNew(STextBlock)
			.AutoWrapText(true)
			.ColorAndOpacity(GasListUtils::DimColor())
			.Text(LOCTEXT("Caveat", "Modifier rows list the effects currently on this component. They are not a calculation history and may not sum to Current: tag requirements, channels, inhibition and executions also affect the result."))
		]
		+ SVerticalBox::Slot()
		.FillHeight(1.f)
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SAssignNew(TreeView, STreeView<TSharedPtr<FGasAttrNode>>)
				.TreeItemsSource(&Roots)
				.SelectionMode(ESelectionMode::Single)
				.OnGenerateRow(this, &SGasAttributesPage::OnGenerateRow)
				.OnGetChildren(this, &SGasAttributesPage::OnGetChildren)
				.OnExpansionChanged(this, &SGasAttributesPage::OnExpansionChanged)
				.HeaderRow
				(
					SNew(SHeaderRow)
					+ SHeaderRow::Column(GasAttrColumns::Name).DefaultLabel(LOCTEXT("ColName", "Attribute")).FillWidth(0.52f)
					+ SHeaderRow::Column(GasAttrColumns::Current).DefaultLabel(LOCTEXT("ColCurrent", "Current")).FillWidth(0.16f)
					+ SHeaderRow::Column(GasAttrColumns::Base).DefaultLabel(LOCTEXT("ColBase", "Base")).FillWidth(0.16f)
					+ SHeaderRow::Column(GasAttrColumns::Change).DefaultLabel(LOCTEXT("ColChange", "Change")).FillWidth(0.16f)
				)
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text_Lambda([this] { return EmptyText; })
				.ColorAndOpacity(GasListUtils::DimColor())
				.Visibility_Lambda([this] { return Roots.Num() == 0 ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			]
		]
	];
}

void SGasAttributesPage::SetPageState(const TSharedPtr<FGasPageState>& InState)
{
	SGasPageBase::SetPageState(InState);
	Roots.Reset();
	NodeCache.Reset();
	TreeView->RequestTreeRefresh();
}

TSharedPtr<FGasAttrNode> SGasAttributesPage::FindOrMakeNode(const FString& Key, TMap<FString, TSharedPtr<FGasAttrNode>>& NewCache)
{
	TSharedPtr<FGasAttrNode> Node;
	if (TSharedPtr<FGasAttrNode>* Existing = NodeCache.Find(Key))
	{
		Node = *Existing;
	}
	else
	{
		Node = MakeShared<FGasAttrNode>();
		Node->Key = Key;
	}
	NewCache.Add(Key, Node);
	return Node;
}

void SGasAttributesPage::Update(const TSharedPtr<const FGasSnapshot>& Snapshot, const FString& Search)
{
	using EKind = FGasAttrNode::EKind;

	TMap<FString, TSharedPtr<FGasAttrNode>> NewCache;
	TArray<TSharedPtr<FGasAttrNode>> NewRoots;
	bool bStructureChanged = false;

	auto SetChildren = [&bStructureChanged](FGasAttrNode& Parent, TArray<TSharedPtr<FGasAttrNode>>&& NewChildren)
	{
		if (Parent.Children != NewChildren)
		{
			bStructureChanged = true;
			Parent.Children = MoveTemp(NewChildren);
		}
	};

	if (Snapshot.IsValid())
	{
		for (const FGasAttrSetGroup& Group : Snapshot->AttributeSets)
		{
			const bool bSetMatches = GasListUtils::Matches(Search, Group.SetName);
			TArray<TSharedPtr<FGasAttrNode>> AttrNodes;

			for (const FGasAttributeRow& Attr : Group.Attributes)
			{
				bool bMatches = bSetMatches || GasListUtils::Matches(Search, Attr.Name);
				for (const FGasModifierRow& Mod : Attr.Modifiers)
				{
					bMatches = bMatches || GasListUtils::Matches(Search, Mod.EffectName);
				}
				if (!bMatches)
				{
					continue;
				}

				TSharedPtr<FGasAttrNode> AttrNode = FindOrMakeNode(Attr.Key, NewCache);
				AttrNode->Kind = EKind::Attribute;
				AttrNode->Label = Attr.Name;
				AttrNode->Current = Attr.Current;
				AttrNode->Base = Attr.Base;

				TArray<TSharedPtr<FGasAttrNode>> ModNodes;
				for (const FGasModifierRow& Mod : Attr.Modifiers)
				{
					TSharedPtr<FGasAttrNode> ModNode = FindOrMakeNode(Mod.Key, NewCache);
					ModNode->Kind = EKind::Modifier;
					ModNode->Op = Mod.Op;
					ModNode->EffectName = Mod.EffectName;
					ModNode->Magnitude = Mod.Magnitude;
					ModNode->Stacks = Mod.Stacks;
					ModNode->bInhibited = Mod.bFromInhibited;
					ModNodes.Add(ModNode);
				}
				SetChildren(*AttrNode, MoveTemp(ModNodes));
				AttrNodes.Add(AttrNode);
			}

			if (AttrNodes.Num() == 0)
			{
				continue;
			}

			TSharedPtr<FGasAttrNode> SetNode = FindOrMakeNode(Group.Key, NewCache);
			SetNode->Kind = EKind::Set;
			SetNode->Label = Group.SetName;
			SetChildren(*SetNode, MoveTemp(AttrNodes));
			NewRoots.Add(SetNode);
		}

		EmptyText = Snapshot->AttributeSets.Num() == 0
			? LOCTEXT("NoSets", "No attribute sets on this component.")
			: LOCTEXT("NoMatches", "No attributes match the search.");
	}
	else
	{
		EmptyText = FText::GetEmpty();
	}

	if (Roots != NewRoots)
	{
		bStructureChanged = true;
		Roots = MoveTemp(NewRoots);
	}
	NodeCache = MoveTemp(NewCache);

	if (State.IsValid() && !State->bAttributesInitialized && Roots.Num() > 0)
	{
		// First visit: expand every attribute set so values are visible immediately.
		for (const TSharedPtr<FGasAttrNode>& Root : Roots)
		{
			State->ExpandedAttributeKeys.Add(Root->Key);
		}
		State->bAttributesInitialized = true;
		bStructureChanged = true;
	}

	if (bStructureChanged)
	{
		ApplyExpansion(Roots);
		TreeView->RequestTreeRefresh();
	}
}

void SGasAttributesPage::ApplyExpansion(const TArray<TSharedPtr<FGasAttrNode>>& Nodes)
{
	if (!State.IsValid())
	{
		return;
	}

	TGuardValue<bool> Guard(bApplyingExpansion, true);
	for (const TSharedPtr<FGasAttrNode>& Node : Nodes)
	{
		if (Node->Children.Num() == 0)
		{
			continue;
		}
		TreeView->SetItemExpansion(Node, State->ExpandedAttributeKeys.Contains(Node->Key));
		ApplyExpansion(Node->Children);
	}
}

void SGasAttributesPage::OnExpansionChanged(TSharedPtr<FGasAttrNode> Item, bool bExpanded)
{
	if (bApplyingExpansion || !State.IsValid() || !Item.IsValid())
	{
		return;
	}
	if (bExpanded)
	{
		State->ExpandedAttributeKeys.Add(Item->Key);
	}
	else
	{
		State->ExpandedAttributeKeys.Remove(Item->Key);
	}
}

void SGasAttributesPage::OnGetChildren(TSharedPtr<FGasAttrNode> Item, TArray<TSharedPtr<FGasAttrNode>>& OutChildren)
{
	if (Item.IsValid())
	{
		OutChildren = Item->Children;
	}
}

TSharedRef<ITableRow> SGasAttributesPage::OnGenerateRow(TSharedPtr<FGasAttrNode> Item, const TSharedRef<STableViewBase>& Owner)
{
	return SNew(SGasAttrRow, Owner, Item);
}

#undef LOCTEXT_NAMESPACE
