// Open-source under the MIT License. See LICENSE.

#include "UIForgeThemeDataAsset.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"

#if WITH_EDITOR
#include "Misc/TransactionObjectEvent.h"
#include "Templates/UnrealTemplate.h"
#include "UObject/UnrealType.h"
#endif

const FUIForgeElementStyle* UUIForgeThemeDataAsset::FindElementStyle(FName ElementName) const
{
	if (ElementName.IsNone())
	{
		return nullptr;
	}

	for (const FUIForgeElementGroup& Group : ScreenGroups)
	{
		if (const FUIForgeElementStyle* Found = Group.Elements.Find(ElementName))
		{
			return Found;
		}
	}

	return nullptr;
}

FUIForgeElementStyle* UUIForgeThemeDataAsset::FindElementStyleMutable(FName ElementName)
{
	if (ElementName.IsNone())
	{
		return nullptr;
	}

	for (FUIForgeElementGroup& Group : ScreenGroups)
	{
		if (FUIForgeElementStyle* Found = Group.Elements.Find(ElementName))
		{
			return Found;
		}
	}

	return nullptr;
}

FUIForgeElementStyle* UUIForgeThemeDataAsset::FindOrAddElementStyle(FName GroupName, FName ElementName)
{
	if (ElementName.IsNone())
	{
		return nullptr;
	}

	const bool bExplicitGroup = !GroupName.IsNone() && GroupName != FName(TEXT("Default"));
	const FName TargetGroupName = GroupName.IsNone() ? FName(TEXT("Default")) : GroupName;

	// Locate the first existing occurrence and deduplicate any accidental duplicate keys across groups.
	int32 FirstGroupIdx = INDEX_NONE;
	for (int32 GroupIdx = 0; GroupIdx < ScreenGroups.Num(); ++GroupIdx)
	{
		if (ScreenGroups[GroupIdx].Elements.Contains(ElementName))
		{
			if (FirstGroupIdx == INDEX_NONE)
			{
				FirstGroupIdx = GroupIdx;
			}
			else
			{
				ScreenGroups[GroupIdx].Elements.Remove(ElementName);
			}
		}
	}

	if (FirstGroupIdx != INDEX_NONE)
	{
		// When an explicit non-Default group is requested, move the existing entry into that group
		// while preserving single-key uniqueness across all ScreenGroups.
		if (!bExplicitGroup || ScreenGroups[FirstGroupIdx].GroupName == TargetGroupName)
		{
			return ScreenGroups[FirstGroupIdx].Elements.Find(ElementName);
		}

		FUIForgeElementStyle MovedStyle;
		ScreenGroups[FirstGroupIdx].Elements.RemoveAndCopyValue(ElementName, MovedStyle);

		for (FUIForgeElementGroup& Group : ScreenGroups)
		{
			if (Group.GroupName == TargetGroupName)
			{
				return &Group.Elements.Add(ElementName, MoveTemp(MovedStyle));
			}
		}

		FUIForgeElementGroup& NewGroup = ScreenGroups.AddDefaulted_GetRef();
		NewGroup.GroupName = TargetGroupName;
		return &NewGroup.Elements.Add(ElementName, MoveTemp(MovedStyle));
	}

	for (FUIForgeElementGroup& Group : ScreenGroups)
	{
		if (Group.GroupName == TargetGroupName)
		{
			return &Group.Elements.FindOrAdd(ElementName);
		}
	}

	FUIForgeElementGroup& NewGroup = ScreenGroups.AddDefaulted_GetRef();
	NewGroup.GroupName = TargetGroupName;
	return &NewGroup.Elements.FindOrAdd(ElementName);
}

bool UUIForgeThemeDataAsset::IsValidUIMaterial(const UMaterialInterface* Candidate)
{
	if (!IsValid(Candidate))
	{
		return false;
	}

	const UMaterial* BaseMat = Candidate->GetMaterial();
	return IsValid(BaseMat) && BaseMat->MaterialDomain == MD_UI;
}

void UUIForgeThemeDataAsset::GetAllElementNames(TArray<FName>& OutNames) const
{
	OutNames.Reset();
	for (const FUIForgeElementGroup& Group : ScreenGroups)
	{
		for (const TPair<FName, FUIForgeElementStyle>& Pair : Group.Elements)
		{
			if (!Pair.Key.IsNone())
			{
				OutNames.AddUnique(Pair.Key);
			}
		}
	}
}

#if WITH_EDITOR
void UUIForgeThemeDataAsset::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	if (!bSuppressEditorChangeBroadcast)
	{
		OnThemeChanged.Broadcast(this);
	}
}

void UUIForgeThemeDataAsset::PostEditChangeChainProperty(FPropertyChangedChainEvent& PropertyChangedEvent)
{
	if (!bSuppressEditorChangeBroadcast)
	{
		TGuardValue<bool> Guard(bSuppressEditorChangeBroadcast, true);
		Super::PostEditChangeChainProperty(PropertyChangedEvent);
		OnThemeChanged.Broadcast(this);
		return;
	}

	Super::PostEditChangeChainProperty(PropertyChangedEvent);
}

void UUIForgeThemeDataAsset::PostTransacted(const FTransactionObjectEvent& TransactionEvent)
{
	Super::PostTransacted(TransactionEvent);

	if (TransactionEvent.GetEventType() == ETransactionObjectEventType::UndoRedo)
	{
		OnThemeChanged.Broadcast(this);
	}
}
#endif
