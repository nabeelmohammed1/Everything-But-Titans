#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateColor.h"

namespace GasListUtils
{
	/**
	 * Updates InOutItems to mirror Source, reusing existing item objects whose Key matches so that
	 * list rows (and their selection / hover state) survive the 10 Hz resampling. Row widgets read
	 * item fields through lambdas, so updating an item in place is enough to refresh its row.
	 *
	 * @return true if the set or order of items changed and the list view needs RequestListRefresh().
	 */
	template <typename T>
	bool SyncItems(TArray<TSharedPtr<T>>& InOutItems, const TArray<T>& Source)
	{
		TMap<FString, TSharedPtr<T>> Old;
		Old.Reserve(InOutItems.Num());
		for (const TSharedPtr<T>& Item : InOutItems)
		{
			Old.Add(Item->Key, Item);
		}

		bool bChanged = InOutItems.Num() != Source.Num();
		TArray<TSharedPtr<T>> NewItems;
		NewItems.Reserve(Source.Num());

		for (int32 Index = 0; Index < Source.Num(); ++Index)
		{
			TSharedPtr<T> Item;
			if (!Old.RemoveAndCopyValue(Source[Index].Key, Item) || !Item.IsValid())
			{
				Item = MakeShared<T>();
			}
			*Item = Source[Index];

			if (!InOutItems.IsValidIndex(Index) || InOutItems[Index] != Item)
			{
				bChanged = true;
			}
			NewItems.Add(Item);
		}

		InOutItems = MoveTemp(NewItems);
		return bChanged;
	}

	inline bool Matches(const FString& Search, const FString& Text)
	{
		return Search.IsEmpty() || Text.Contains(Search);
	}

	inline FSlateColor ActiveColor()    { return FSlateColor(FLinearColor(0.35f, 0.85f, 0.35f)); }
	inline FSlateColor InhibitedColor() { return FSlateColor(FLinearColor(1.0f, 0.6f, 0.15f)); }
	inline FSlateColor PendingColor()   { return FSlateColor(FLinearColor(0.9f, 0.3f, 0.3f)); }
	inline FSlateColor DimColor()       { return FSlateColor::UseSubduedForeground(); }
	inline FSlateColor NormalColor()    { return FSlateColor::UseForeground(); }

	inline FString FormatFloat(float Value)
	{
		return FString::SanitizeFloat(FMath::RoundToFloat(Value * 1000.f) / 1000.f, 0);
	}
}
