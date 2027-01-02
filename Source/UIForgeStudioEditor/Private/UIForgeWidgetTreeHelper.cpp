// Open-source under the MIT License. See LICENSE.

#include "UIForgeWidgetTreeHelper.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CheckBox.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/PanelSlot.h"
#include "Components/PanelWidget.h"
#include "Components/ProgressBar.h"
#include "Components/SafeZone.h"
#include "Components/SafeZoneSlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/SizeBoxSlot.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/TextWidgetTypes.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Logging/TokenizedMessage.h"
#include "Misc/PackageName.h"
#include "Runtime/Launch/Resources/Version.h"
#include "ScopedTransaction.h"
#include "UIForgeThemeDataAsset.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
#include "WidgetBlueprint.h"

#define LOCTEXT_NAMESPACE "FUIForgeWidgetTreeHelper"

namespace UIForgeWidgetTreeHelperPrivate
{
	const TCHAR* VisibilityToString(ESlateVisibility Vis)
	{
		switch (Vis)
		{
		case ESlateVisibility::Visible:              return TEXT("Visible");
		case ESlateVisibility::Collapsed:            return TEXT("Collapsed");
		case ESlateVisibility::Hidden:               return TEXT("Hidden");
		case ESlateVisibility::HitTestInvisible:     return TEXT("HitTestInvisible");
		case ESlateVisibility::SelfHitTestInvisible: return TEXT("SelfHitTestInvisible");
		default:                                     return TEXT("Unknown");
		}
	}

	const TCHAR* ClassifyWidgetType(const UWidget* W)
	{
		if (!IsValid(W))                     { return TEXT("unknown"); }
		if (W->IsA<UBorder>())               { return TEXT("panel"); }
		if (W->IsA<UButton>())               { return TEXT("button"); }
		if (W->IsA<UTextBlock>())            { return TEXT("text"); }
		if (W->IsA<UImage>())                { return TEXT("image"); }
		if (W->IsA<UProgressBar>())          { return TEXT("bar"); }
		if (W->IsA<UOverlay>())              { return TEXT("overlay"); }
		if (W->IsA<UHorizontalBox>())        { return TEXT("horizontal_box"); }
		if (W->IsA<UVerticalBox>())          { return TEXT("vertical_box"); }
		if (W->IsA<USizeBox>())              { return TEXT("size_box"); }
		if (W->IsA<UScrollBox>())            { return TEXT("scroll_box"); }
		if (W->IsA<USlider>())               { return TEXT("slider"); }
		if (W->IsA<UCheckBox>())             { return TEXT("checkbox"); }
		if (W->IsA<UEditableTextBox>())      { return TEXT("text_input"); }
		if (W->IsA<UCanvasPanel>())          { return TEXT("canvas_panel"); }
		if (W->IsA<USafeZone>())             { return TEXT("safe_zone"); }
		return TEXT("other");
	}

	bool IsContainerWidget(const UWidget* W)
	{
		return IsValid(W) && W->IsA<UPanelWidget>();
	}

	bool IsInputWidget(const UWidget* W)
	{
		return IsValid(W) && (W->IsA<USlider>() || W->IsA<UCheckBox>() || W->IsA<UEditableTextBox>());
	}

	bool IsLeafVisualWidget(const UWidget* W)
	{
		return IsValid(W) && (W->IsA<UBorder>() || W->IsA<UButton>() || W->IsA<UTextBlock>() || W->IsA<UImage>() || W->IsA<UProgressBar>());
	}

	bool WouldCreateCycle(const UWidget* Node, const UWidget* CandidateParent)
	{
		if (!IsValid(Node) || !IsValid(CandidateParent)) { return false; }
		int32 Depth = 0;
		for (const UWidget* Cur = CandidateParent; IsValid(Cur) && Depth < 128; Cur = Cur->GetParent(), ++Depth)
		{
			if (Cur == Node)
			{
				return true;
			}
		}
		return false;
	}

	void ApplySlotSpecToSlot(UPanelSlot* Slot, const FUIForgeWidgetSlotSpec& Spec, const FVector2D& DefaultSize, int32 DefaultZOrder, bool bApplyDefaults)
	{
		if (!IsValid(Slot))
		{
			return;
		}

		if (UCanvasPanelSlot* CS = Cast<UCanvasPanelSlot>(Slot))
		{
			if (Spec.bStretchFill)
			{
				CS->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
				CS->SetAlignment(FVector2D(0.0f, 0.0f));
				CS->SetOffsets(Spec.Padding.IsSet() ? Spec.Padding.GetValue() : FMargin(0.0f));
			}
			else
			{
				FAnchors Anchors(0.5f, 0.5f, 0.5f, 0.5f);
				FVector2D Alignment(0.5f, 0.5f);
				bool bSetAnchorOrAlign = false;
				if (Spec.AnchorPreset.IsSet())
				{
					FUIForgeWidgetTreeHelper::ResolveAnchorPreset(Spec.AnchorPreset.GetValue(), Anchors, Alignment);
					bSetAnchorOrAlign = true;
				}
				if (Spec.Anchors.IsSet())
				{
					Anchors = Spec.Anchors.GetValue();
					bSetAnchorOrAlign = true;
				}
				if (Spec.Alignment.IsSet())
				{
					Alignment = Spec.Alignment.GetValue();
					bSetAnchorOrAlign = true;
				}
				if (bSetAnchorOrAlign || bApplyDefaults)
				{
					CS->SetAnchors(Anchors);
					CS->SetAlignment(Alignment);
				}

				if (Spec.PosX.IsSet() || Spec.PosY.IsSet() || bApplyDefaults)
				{
					FVector2D Pos = CS->GetPosition();
					if (Spec.PosX.IsSet()) { Pos.X = Spec.PosX.GetValue(); }
					else if (bApplyDefaults) { Pos.X = 0.0f; }
					if (Spec.PosY.IsSet()) { Pos.Y = Spec.PosY.GetValue(); }
					else if (bApplyDefaults) { Pos.Y = 0.0f; }
					CS->SetPosition(Pos);
				}

				if (Spec.bAutoSize.IsSet())
				{
					CS->SetAutoSize(Spec.bAutoSize.GetValue());
				}
				else if (bApplyDefaults)
				{
					CS->SetAutoSize(false);
				}

				if (!CS->GetAutoSize() && (Spec.Width.IsSet() || Spec.Height.IsSet() || bApplyDefaults))
				{
					FVector2D Size = bApplyDefaults ? DefaultSize : CS->GetSize();
					if (Spec.Width.IsSet())  { Size.X = FMath::Max(1.0f, Spec.Width.GetValue()); }
					if (Spec.Height.IsSet()) { Size.Y = FMath::Max(1.0f, Spec.Height.GetValue()); }
					CS->SetSize(Size);
				}
			}

			if (Spec.ZOrder.IsSet())
			{
				CS->SetZOrder(Spec.ZOrder.GetValue());
			}
			else if (bApplyDefaults)
			{
				CS->SetZOrder(DefaultZOrder);
			}
		}
		else if (UOverlaySlot* OS = Cast<UOverlaySlot>(Slot))
		{
			if (Spec.Padding.IsSet()) { OS->SetPadding(Spec.Padding.GetValue()); }
			if (Spec.bStretchFill)
			{
				OS->SetHorizontalAlignment(HAlign_Fill);
				OS->SetVerticalAlignment(VAlign_Fill);
			}
		}
		else if (UHorizontalBoxSlot* HS = Cast<UHorizontalBoxSlot>(Slot))
		{
			if (Spec.Padding.IsSet()) { HS->SetPadding(Spec.Padding.GetValue()); }
			if (Spec.bStretchFill)
			{
				HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				HS->SetHorizontalAlignment(HAlign_Fill);
				HS->SetVerticalAlignment(VAlign_Fill);
			}
		}
		else if (UVerticalBoxSlot* VS = Cast<UVerticalBoxSlot>(Slot))
		{
			if (Spec.Padding.IsSet()) { VS->SetPadding(Spec.Padding.GetValue()); }
			if (Spec.bStretchFill)
			{
				VS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				VS->SetHorizontalAlignment(HAlign_Fill);
				VS->SetVerticalAlignment(VAlign_Fill);
			}
		}
		else if (UScrollBoxSlot* SBS = Cast<UScrollBoxSlot>(Slot))
		{
			if (Spec.Padding.IsSet()) { SBS->SetPadding(Spec.Padding.GetValue()); }
			if (Spec.bStretchFill)
			{
				SBS->SetHorizontalAlignment(HAlign_Fill);
				SBS->SetVerticalAlignment(VAlign_Fill);
			}
		}
		else if (USizeBoxSlot* SZBS = Cast<USizeBoxSlot>(Slot))
		{
			if (Spec.Padding.IsSet()) { SZBS->SetPadding(Spec.Padding.GetValue()); }
			if (Spec.bStretchFill)
			{
				SZBS->SetHorizontalAlignment(HAlign_Fill);
				SZBS->SetVerticalAlignment(VAlign_Fill);
			}
		}
		else if (USafeZoneSlot* SZS = Cast<USafeZoneSlot>(Slot))
		{
			if (Spec.Padding.IsSet()) { SZS->SetPadding(Spec.Padding.GetValue()); }
			if (Spec.bStretchFill)
			{
				SZS->SetHorizontalAlignment(HAlign_Fill);
				SZS->SetVerticalAlignment(VAlign_Fill);
			}
		}
	}

	void PopulateSlotJson(TSharedPtr<FJsonObject>& Obj, const UPanelSlot* Slot)
	{
		if (!Obj.IsValid() || !IsValid(Slot))
		{
			Obj->SetStringField(TEXT("slot_type"), TEXT("none"));
			return;
		}
		Obj->SetStringField(TEXT("slot_type"), Slot->GetClass()->GetName());

		if (const UCanvasPanelSlot* CS = Cast<UCanvasPanelSlot>(Slot))
		{
			const FAnchors A = CS->GetAnchors();
			const FVector2D Align = CS->GetAlignment();
			const FVector2D Pos = CS->GetPosition();
			const FVector2D Size = CS->GetSize();
			const FMargin Off = CS->GetOffsets();

			TSharedPtr<FJsonObject> AnchorsJson = MakeShared<FJsonObject>();
			AnchorsJson->SetNumberField(TEXT("min_x"), A.Minimum.X);
			AnchorsJson->SetNumberField(TEXT("min_y"), A.Minimum.Y);
			AnchorsJson->SetNumberField(TEXT("max_x"), A.Maximum.X);
			AnchorsJson->SetNumberField(TEXT("max_y"), A.Maximum.Y);
			Obj->SetObjectField(TEXT("anchors"), AnchorsJson);

			TSharedPtr<FJsonObject> AlignJson = MakeShared<FJsonObject>();
			AlignJson->SetNumberField(TEXT("x"), Align.X);
			AlignJson->SetNumberField(TEXT("y"), Align.Y);
			Obj->SetObjectField(TEXT("alignment"), AlignJson);

			TSharedPtr<FJsonObject> PosJson = MakeShared<FJsonObject>();
			PosJson->SetNumberField(TEXT("x"), Pos.X);
			PosJson->SetNumberField(TEXT("y"), Pos.Y);
			Obj->SetObjectField(TEXT("position"), PosJson);

			TSharedPtr<FJsonObject> SizeJson = MakeShared<FJsonObject>();
			SizeJson->SetNumberField(TEXT("width"), Size.X);
			SizeJson->SetNumberField(TEXT("height"), Size.Y);
			Obj->SetObjectField(TEXT("size"), SizeJson);

			TSharedPtr<FJsonObject> PadJson = MakeShared<FJsonObject>();
			PadJson->SetNumberField(TEXT("left"), Off.Left);
			PadJson->SetNumberField(TEXT("top"), Off.Top);
			PadJson->SetNumberField(TEXT("right"), Off.Right);
			PadJson->SetNumberField(TEXT("bottom"), Off.Bottom);
			Obj->SetObjectField(TEXT("padding"), PadJson);

			Obj->SetNumberField(TEXT("z_order"), CS->GetZOrder());
			Obj->SetBoolField(TEXT("auto_size"), CS->GetAutoSize());
		}
		else if (const UOverlaySlot* OS = Cast<UOverlaySlot>(Slot))
		{
			const FMargin P = OS->GetPadding();
			TSharedPtr<FJsonObject> PadJson = MakeShared<FJsonObject>();
			PadJson->SetNumberField(TEXT("left"), P.Left);
			PadJson->SetNumberField(TEXT("top"), P.Top);
			PadJson->SetNumberField(TEXT("right"), P.Right);
			PadJson->SetNumberField(TEXT("bottom"), P.Bottom);
			Obj->SetObjectField(TEXT("padding"), PadJson);
		}
		else if (const UHorizontalBoxSlot* HS = Cast<UHorizontalBoxSlot>(Slot))
		{
			const FMargin P = HS->GetPadding();
			TSharedPtr<FJsonObject> PadJson = MakeShared<FJsonObject>();
			PadJson->SetNumberField(TEXT("left"), P.Left);
			PadJson->SetNumberField(TEXT("top"), P.Top);
			PadJson->SetNumberField(TEXT("right"), P.Right);
			PadJson->SetNumberField(TEXT("bottom"), P.Bottom);
			Obj->SetObjectField(TEXT("padding"), PadJson);
		}
		else if (const UVerticalBoxSlot* VS = Cast<UVerticalBoxSlot>(Slot))
		{
			const FMargin P = VS->GetPadding();
			TSharedPtr<FJsonObject> PadJson = MakeShared<FJsonObject>();
			PadJson->SetNumberField(TEXT("left"), P.Left);
			PadJson->SetNumberField(TEXT("top"), P.Top);
			PadJson->SetNumberField(TEXT("right"), P.Right);
			PadJson->SetNumberField(TEXT("bottom"), P.Bottom);
			Obj->SetObjectField(TEXT("padding"), PadJson);
		}
		else if (const UScrollBoxSlot* SBS = Cast<UScrollBoxSlot>(Slot))
		{
			const FMargin P = SBS->GetPadding();
			TSharedPtr<FJsonObject> PadJson = MakeShared<FJsonObject>();
			PadJson->SetNumberField(TEXT("left"), P.Left);
			PadJson->SetNumberField(TEXT("top"), P.Top);
			PadJson->SetNumberField(TEXT("right"), P.Right);
			PadJson->SetNumberField(TEXT("bottom"), P.Bottom);
			Obj->SetObjectField(TEXT("padding"), PadJson);
		}
		else if (const USizeBoxSlot* SZBS = Cast<USizeBoxSlot>(Slot))
		{
			const FMargin P = SZBS->GetPadding();
			TSharedPtr<FJsonObject> PadJson = MakeShared<FJsonObject>();
			PadJson->SetNumberField(TEXT("left"), P.Left);
			PadJson->SetNumberField(TEXT("top"), P.Top);
			PadJson->SetNumberField(TEXT("right"), P.Right);
			PadJson->SetNumberField(TEXT("bottom"), P.Bottom);
			Obj->SetObjectField(TEXT("padding"), PadJson);
		}
	}

	TSharedPtr<FJsonObject> BuildNodeJsonRecursive(const UWidgetTree* Tree, const UWidget* Widget, const UWidget* Parent, int32 ChildIndex, int32 Depth)
	{
		TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();
		if (!IsValid(Widget) || Depth > 64)
		{
			return Obj;
		}

		Obj->SetStringField(TEXT("name"), Widget->GetName());
		Obj->SetStringField(TEXT("class"), Widget->GetClass()->GetName());
		Obj->SetStringField(TEXT("widget_type"), ClassifyWidgetType(Widget));
		Obj->SetStringField(TEXT("parent_name"), IsValid(Parent) ? Parent->GetName() : TEXT(""));
		Obj->SetNumberField(TEXT("child_index"), ChildIndex);
		Obj->SetStringField(TEXT("visibility"), VisibilityToString(Widget->GetVisibility()));
		Obj->SetBoolField(TEXT("is_protected"), FUIForgeWidgetTreeHelper::IsProtectedSubtreeNode(Tree, Widget));
		PopulateSlotJson(Obj, Widget->Slot);

		if (const UTextBlock* TB = Cast<UTextBlock>(Widget))
		{
			Obj->SetStringField(TEXT("text"), TB->GetText().ToString());
		}

		TArray<TSharedPtr<FJsonValue>> ChildValues;
		if (const UPanelWidget* Panel = Cast<UPanelWidget>(Widget))
		{
			for (int32 i = 0; i < Panel->GetChildrenCount(); ++i)
			{
				if (const UWidget* Child = Panel->GetChildAt(i))
				{
					ChildValues.Add(MakeShared<FJsonValueObject>(BuildNodeJsonRecursive(Tree, Child, Panel, i, Depth + 1)));
				}
			}
		}
		Obj->SetArrayField(TEXT("children"), ChildValues);
		return Obj;
	}

	void CopyTextJustification(UTextBlock* Dst, const UTextBlock* Src)
	{
		if (IsValid(Dst) && IsValid(Src))
		{
			if (const FByteProperty* JustProp = FindFProperty<FByteProperty>(UTextLayoutWidget::StaticClass(), TEXT("Justification")))
			{
				Dst->SetJustification(static_cast<ETextJustify::Type>(JustProp->GetPropertyValue_InContainer(Src)));
			}
		}
	}

	void RemoveKeysFromTheme(UUIForgeThemeDataAsset* Theme, const TArray<FName>& KeysToRemove)
	{
		if (!IsValid(Theme) || KeysToRemove.Num() == 0)
		{
			return;
		}
		for (FUIForgeElementGroup& Group : Theme->ScreenGroups)
		{
			for (const FName& K : KeysToRemove)
			{
				Group.Elements.Remove(K);
			}
		}
		Theme->ScreenGroups.RemoveAll([](const FUIForgeElementGroup& G) { return G.Elements.Num() == 0; });
	}

	bool IsNameTaken(const UWidgetTree* Tree, const UUIForgeThemeDataAsset* OptionalTheme, FName Candidate)
	{
		if (Candidate.IsNone()) { return true; }
		if (IsValid(Tree))
		{
			if (Tree->FindWidget(Candidate) != nullptr) { return true; }
			if (StaticFindObjectFast(UObject::StaticClass(), const_cast<UWidgetTree*>(Tree), Candidate) != nullptr) { return true; }
		}
		if (IsValid(OptionalTheme) && OptionalTheme->FindElementStyle(Candidate) != nullptr)
		{
			return true;
		}
		return false;
	}
}

bool FUIForgeWidgetTreeHelper::ParseWidgetKind(const FString& InStr, EUIForgeWidgetKind& OutKind)
{
	const FString Key = InStr.TrimStartAndEnd().ToLower().Replace(TEXT("-"), TEXT("_")).Replace(TEXT(" "), TEXT("_"));
	if (Key == TEXT("panel") || Key == TEXT("border") || Key == TEXT("card"))                         { OutKind = EUIForgeWidgetKind::Panel; return true; }
	if (Key == TEXT("button") || Key == TEXT("btn"))                                                   { OutKind = EUIForgeWidgetKind::Button; return true; }
	if (Key == TEXT("text") || Key == TEXT("txt") || Key == TEXT("label") || Key == TEXT("textblock")) { OutKind = EUIForgeWidgetKind::Text; return true; }
	if (Key == TEXT("image") || Key == TEXT("img") || Key == TEXT("icon"))                             { OutKind = EUIForgeWidgetKind::Image; return true; }
	if (Key == TEXT("bar") || Key == TEXT("progress_bar") || Key == TEXT("progressbar"))               { OutKind = EUIForgeWidgetKind::Bar; return true; }
	if (Key == TEXT("overlay"))                                                                        { OutKind = EUIForgeWidgetKind::Overlay; return true; }
	if (Key == TEXT("horizontal_box") || Key == TEXT("horizontalbox") || Key == TEXT("hbox"))          { OutKind = EUIForgeWidgetKind::HorizontalBox; return true; }
	if (Key == TEXT("vertical_box") || Key == TEXT("verticalbox") || Key == TEXT("vbox"))              { OutKind = EUIForgeWidgetKind::VerticalBox; return true; }
	if (Key == TEXT("size_box") || Key == TEXT("sizebox"))                                             { OutKind = EUIForgeWidgetKind::SizeBox; return true; }
	if (Key == TEXT("scroll_box") || Key == TEXT("scrollbox"))                                         { OutKind = EUIForgeWidgetKind::ScrollBox; return true; }
	if (Key == TEXT("slider"))                                                                         { OutKind = EUIForgeWidgetKind::Slider; return true; }
	if (Key == TEXT("checkbox") || Key == TEXT("check_box"))                                           { OutKind = EUIForgeWidgetKind::CheckBox; return true; }
	if (Key == TEXT("text_input") || Key == TEXT("textinput") || Key == TEXT("input") || Key == TEXT("editable_text_box")) { OutKind = EUIForgeWidgetKind::TextInput; return true; }
	return false;
}

const TCHAR* FUIForgeWidgetTreeHelper::WidgetKindToString(EUIForgeWidgetKind Kind)
{
	switch (Kind)
	{
	case EUIForgeWidgetKind::Panel:         return TEXT("panel");
	case EUIForgeWidgetKind::Button:        return TEXT("button");
	case EUIForgeWidgetKind::Text:          return TEXT("text");
	case EUIForgeWidgetKind::Image:         return TEXT("image");
	case EUIForgeWidgetKind::Bar:           return TEXT("bar");
	case EUIForgeWidgetKind::Overlay:       return TEXT("overlay");
	case EUIForgeWidgetKind::HorizontalBox: return TEXT("horizontal_box");
	case EUIForgeWidgetKind::VerticalBox:   return TEXT("vertical_box");
	case EUIForgeWidgetKind::SizeBox:       return TEXT("size_box");
	case EUIForgeWidgetKind::ScrollBox:     return TEXT("scroll_box");
	case EUIForgeWidgetKind::Slider:        return TEXT("slider");
	case EUIForgeWidgetKind::CheckBox:      return TEXT("checkbox");
	case EUIForgeWidgetKind::TextInput:     return TEXT("text_input");
	default:                                return TEXT("panel");
	}
}

FVector2D FUIForgeWidgetTreeHelper::GetDefaultWidgetSize(EUIForgeWidgetKind Kind)
{
	switch (Kind)
	{
	case EUIForgeWidgetKind::Panel:         return FVector2D(260.0f, 160.0f);
	case EUIForgeWidgetKind::Button:        return FVector2D(120.0f, 48.0f);
	case EUIForgeWidgetKind::Text:          return FVector2D(180.0f, 36.0f);
	case EUIForgeWidgetKind::Image:         return FVector2D(160.0f, 160.0f);
	case EUIForgeWidgetKind::Bar:           return FVector2D(280.0f, 24.0f);
	case EUIForgeWidgetKind::Overlay:       return FVector2D(260.0f, 160.0f);
	case EUIForgeWidgetKind::HorizontalBox: return FVector2D(360.0f, 72.0f);
	case EUIForgeWidgetKind::VerticalBox:   return FVector2D(260.0f, 220.0f);
	case EUIForgeWidgetKind::SizeBox:       return FVector2D(200.0f, 120.0f);
	case EUIForgeWidgetKind::ScrollBox:     return FVector2D(320.0f, 260.0f);
	case EUIForgeWidgetKind::Slider:        return FVector2D(240.0f, 32.0f);
	case EUIForgeWidgetKind::CheckBox:      return FVector2D(40.0f, 40.0f);
	case EUIForgeWidgetKind::TextInput:     return FVector2D(280.0f, 44.0f);
	default:                                return FVector2D(200.0f, 100.0f);
	}
}

const TCHAR* FUIForgeWidgetTreeHelper::GetDefaultPrefix(EUIForgeWidgetKind Kind)
{
	switch (Kind)
	{
	case EUIForgeWidgetKind::Panel:         return TEXT("Panel");
	case EUIForgeWidgetKind::Button:        return TEXT("Btn");
	case EUIForgeWidgetKind::Text:          return TEXT("Txt");
	case EUIForgeWidgetKind::Image:         return TEXT("Img");
	case EUIForgeWidgetKind::Bar:           return TEXT("Bar");
	case EUIForgeWidgetKind::Overlay:       return TEXT("Overlay");
	case EUIForgeWidgetKind::HorizontalBox: return TEXT("HBox");
	case EUIForgeWidgetKind::VerticalBox:   return TEXT("VBox");
	case EUIForgeWidgetKind::SizeBox:       return TEXT("SizeBox");
	case EUIForgeWidgetKind::ScrollBox:     return TEXT("ScrollBox");
	case EUIForgeWidgetKind::Slider:        return TEXT("Slider");
	case EUIForgeWidgetKind::CheckBox:      return TEXT("CheckBox");
	case EUIForgeWidgetKind::TextInput:     return TEXT("Input");
	default:                                return TEXT("Widget");
	}
}

FName FUIForgeWidgetTreeHelper::GetDefaultSemanticGroup(EUIForgeWidgetKind Kind)
{
	switch (Kind)
	{
	case EUIForgeWidgetKind::Panel:         return TEXT("01. Panels & Cards");
	case EUIForgeWidgetKind::Button:        return TEXT("02. Buttons");
	case EUIForgeWidgetKind::Bar:           return TEXT("03. Progress Bars");
	case EUIForgeWidgetKind::Image:         return TEXT("04. Images & Icons");
	case EUIForgeWidgetKind::Text:          return TEXT("05. Text Labels");
	case EUIForgeWidgetKind::Slider:
	case EUIForgeWidgetKind::CheckBox:
	case EUIForgeWidgetKind::TextInput:     return TEXT("06. Inputs & Controls");
	case EUIForgeWidgetKind::Overlay:
	case EUIForgeWidgetKind::HorizontalBox:
	case EUIForgeWidgetKind::VerticalBox:
	case EUIForgeWidgetKind::SizeBox:
	case EUIForgeWidgetKind::ScrollBox:     return TEXT("07. Layout Containers");
	default:                                return TEXT("01. Panels & Cards");
	}
}

FName FUIForgeWidgetTreeHelper::ResolveSemanticGroupName(const UWidget* Widget)
{
	if (!IsValid(Widget))               { return TEXT("01. Panels & Cards"); }
	if (Widget->IsA<UBorder>())         { return TEXT("01. Panels & Cards"); }
	if (Widget->IsA<UButton>())         { return TEXT("02. Buttons"); }
	if (Widget->IsA<UProgressBar>())    { return TEXT("03. Progress Bars"); }
	if (Widget->IsA<UImage>())          { return TEXT("04. Images & Icons"); }
	if (Widget->IsA<UTextBlock>())      { return TEXT("05. Text Labels"); }
	if (Widget->IsA<USlider>() || Widget->IsA<UCheckBox>() || Widget->IsA<UEditableTextBox>()) { return TEXT("06. Inputs & Controls"); }
	if (Widget->IsA<UOverlay>() || Widget->IsA<UHorizontalBox>() || Widget->IsA<UVerticalBox>() || Widget->IsA<USizeBox>() || Widget->IsA<UScrollBox>() || Widget->IsA<UCanvasPanel>()) { return TEXT("07. Layout Containers"); }
	return TEXT("01. Panels & Cards");
}

int32 FUIForgeWidgetTreeHelper::GetDefaultZOrder(EUIForgeWidgetKind Kind)
{
	switch (Kind)
	{
	case EUIForgeWidgetKind::Text:      return 5;
	case EUIForgeWidgetKind::Button:
	case EUIForgeWidgetKind::Slider:
	case EUIForgeWidgetKind::CheckBox:
	case EUIForgeWidgetKind::TextInput: return 4;
	case EUIForgeWidgetKind::Image:
	case EUIForgeWidgetKind::Bar:       return 3;
	default:                            return 2;
	}
}

void FUIForgeWidgetTreeHelper::ResolveAnchorPreset(EUIForgeAnchorPreset Preset, FAnchors& OutAnchors, FVector2D& OutAlignment)
{
	switch (Preset)
	{
	case EUIForgeAnchorPreset::TopLeft:      OutAnchors = FAnchors(0.0f, 0.0f, 0.0f, 0.0f); OutAlignment = FVector2D(0.0f, 0.0f); break;
	case EUIForgeAnchorPreset::TopCenter:    OutAnchors = FAnchors(0.5f, 0.0f, 0.5f, 0.0f); OutAlignment = FVector2D(0.5f, 0.0f); break;
	case EUIForgeAnchorPreset::TopRight:     OutAnchors = FAnchors(1.0f, 0.0f, 1.0f, 0.0f); OutAlignment = FVector2D(1.0f, 0.0f); break;
	case EUIForgeAnchorPreset::CenterLeft:   OutAnchors = FAnchors(0.0f, 0.5f, 0.0f, 0.5f); OutAlignment = FVector2D(0.0f, 0.5f); break;
	case EUIForgeAnchorPreset::Center:       OutAnchors = FAnchors(0.5f, 0.5f, 0.5f, 0.5f); OutAlignment = FVector2D(0.5f, 0.5f); break;
	case EUIForgeAnchorPreset::CenterRight:  OutAnchors = FAnchors(1.0f, 0.5f, 1.0f, 0.5f); OutAlignment = FVector2D(1.0f, 0.5f); break;
	case EUIForgeAnchorPreset::BottomLeft:   OutAnchors = FAnchors(0.0f, 1.0f, 0.0f, 1.0f); OutAlignment = FVector2D(0.0f, 1.0f); break;
	case EUIForgeAnchorPreset::BottomCenter: OutAnchors = FAnchors(0.5f, 1.0f, 0.5f, 1.0f); OutAlignment = FVector2D(0.5f, 1.0f); break;
	case EUIForgeAnchorPreset::BottomRight:  OutAnchors = FAnchors(1.0f, 1.0f, 1.0f, 1.0f); OutAlignment = FVector2D(1.0f, 1.0f); break;
	case EUIForgeAnchorPreset::StretchFill:  OutAnchors = FAnchors(0.0f, 0.0f, 1.0f, 1.0f); OutAlignment = FVector2D(0.0f, 0.0f); break;
	default:                                 OutAnchors = FAnchors(0.5f, 0.5f, 0.5f, 0.5f); OutAlignment = FVector2D(0.5f, 0.5f); break;
	}
}

bool FUIForgeWidgetTreeHelper::ParseAnchorPreset(const FString& InStr, EUIForgeAnchorPreset& OutPreset)
{
	const FString Key = InStr.TrimStartAndEnd().ToLower().Replace(TEXT("-"), TEXT("")).Replace(TEXT("_"), TEXT("")).Replace(TEXT(" "), TEXT(""));
	if (Key == TEXT("topleft"))                                { OutPreset = EUIForgeAnchorPreset::TopLeft; return true; }
	if (Key == TEXT("topcenter"))                              { OutPreset = EUIForgeAnchorPreset::TopCenter; return true; }
	if (Key == TEXT("topright"))                               { OutPreset = EUIForgeAnchorPreset::TopRight; return true; }
	if (Key == TEXT("centerleft") || Key == TEXT("midleft"))   { OutPreset = EUIForgeAnchorPreset::CenterLeft; return true; }
	if (Key == TEXT("center") || Key == TEXT("middle"))        { OutPreset = EUIForgeAnchorPreset::Center; return true; }
	if (Key == TEXT("centerright") || Key == TEXT("midright")) { OutPreset = EUIForgeAnchorPreset::CenterRight; return true; }
	if (Key == TEXT("bottomleft"))                             { OutPreset = EUIForgeAnchorPreset::BottomLeft; return true; }
	if (Key == TEXT("bottomcenter"))                           { OutPreset = EUIForgeAnchorPreset::BottomCenter; return true; }
	if (Key == TEXT("bottomright"))                            { OutPreset = EUIForgeAnchorPreset::BottomRight; return true; }
	if (Key == TEXT("stretchfill") || Key == TEXT("stretch") || Key == TEXT("fill")) { OutPreset = EUIForgeAnchorPreset::StretchFill; return true; }
	return false;
}

void FUIForgeWidgetTreeHelper::SyncMissingWidgetGuids(UWidgetBlueprint* WidgetBP)
{
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 6
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree))
	{
		return;
	}
	WidgetBP->WidgetTree->ForEachWidget([WidgetBP](UWidget* W)
	{
		if (IsValid(W))
		{
			const FName WidgetName = W->GetFName();
			if (!WidgetName.IsNone() && !WidgetBP->WidgetVariableNameToGuidMap.Contains(WidgetName))
			{
				WidgetBP->OnVariableAdded(WidgetName);
			}
		}
	});
#else
	(void)WidgetBP;
#endif
}

void FUIForgeWidgetTreeHelper::NotifyWidgetRemoved(UWidgetBlueprint* WidgetBP, FName OldName)
{
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 6
	if (IsValid(WidgetBP) && !OldName.IsNone() && WidgetBP->WidgetVariableNameToGuidMap.Contains(OldName))
	{
		WidgetBP->OnVariableRemoved(OldName);
	}
#else
	(void)WidgetBP;
	(void)OldName;
#endif
}

void FUIForgeWidgetTreeHelper::NotifyWidgetRenamed(UWidgetBlueprint* WidgetBP, FName OldName, FName NewName)
{
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 6
	if (IsValid(WidgetBP) && !OldName.IsNone() && !NewName.IsNone() && OldName != NewName)
	{
		if (WidgetBP->WidgetVariableNameToGuidMap.Contains(OldName))
		{
			WidgetBP->OnVariableRenamed(OldName, NewName);
		}
		else if (!WidgetBP->WidgetVariableNameToGuidMap.Contains(NewName))
		{
			WidgetBP->OnVariableAdded(NewName);
		}
	}
#else
	(void)WidgetBP;
	(void)OldName;
	(void)NewName;
#endif
}

bool FUIForgeWidgetTreeHelper::IsMutableGamePackage(const UObject* Obj)
{
	if (!IsValid(Obj))
	{
		return false;
	}
	const UPackage* Pkg = Obj->GetOutermost();
	if (!IsValid(Pkg) || Pkg == GetTransientPackage() || Pkg->HasAnyFlags(RF_Transient))
	{
		return false;
	}
	const FString PkgName = Pkg->GetName();
	return FPackageName::IsValidLongPackageName(PkgName) && PkgName.StartsWith(TEXT("/Game/"));
}

bool FUIForgeWidgetTreeHelper::IsValidBlueprintWidgetName(const FString& Name)
{
	if (Name.IsEmpty() || Name.Len() > 128)
	{
		return false;
	}
	const TCHAR First = Name[0];
	if (!(FChar::IsAlpha(First) || First == TEXT('_')))
	{
		return false;
	}
	for (const TCHAR Ch : Name)
	{
		if (!(FChar::IsAlnum(Ch) || Ch == TEXT('_')))
		{
			return false;
		}
	}
	return true;
}

bool FUIForgeWidgetTreeHelper::IsReservedRootWidgetName(const FString& Name)
{
	return Name.Equals(TEXT("RootCanvas"), ESearchCase::IgnoreCase)
		|| Name.Equals(TEXT("RootSafeZone"), ESearchCase::IgnoreCase)
		|| Name.Equals(TEXT("SafeZone_Root"), ESearchCase::IgnoreCase);
}

bool FUIForgeWidgetTreeHelper::IsProtectedSubtreeNode(const UWidgetTree* Tree, const UWidget* Node)
{
	if (!IsValid(Node))
	{
		return false;
	}
	if (IsReservedRootWidgetName(Node->GetName()))
	{
		return true;
	}
	if (!IsValid(Tree))
	{
		return false;
	}
	if (Node == Tree->RootWidget)
	{
		return true;
	}
	if (const USafeZone* RootSZ = Cast<USafeZone>(Tree->RootWidget))
	{
		if (Node->IsA<UCanvasPanel>() && RootSZ->GetContent() == Node)
		{
			return true;
		}
	}
	return false;
}

UCanvasPanel* FUIForgeWidgetTreeHelper::FindOrCreateTargetCanvas(UWidgetTree* Tree, bool bCreateIfMissing)
{
	if (!IsValid(Tree))
	{
		return nullptr;
	}
	if (!IsValid(Tree->RootWidget))
	{
		if (!bCreateIfMissing) { return nullptr; }
		const FName RootName = MakeUniqueObjectName(Tree, UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
		UCanvasPanel* RootCP = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), RootName);
		Tree->RootWidget = RootCP;
		return RootCP;
	}
	if (UCanvasPanel* RootCP = Cast<UCanvasPanel>(Tree->RootWidget))
	{
		return RootCP;
	}
	if (USafeZone* RootSZ = Cast<USafeZone>(Tree->RootWidget))
	{
		if (UCanvasPanel* InnerCP = Cast<UCanvasPanel>(RootSZ->GetContent()))
		{
			return InnerCP;
		}
		if (!IsValid(RootSZ->GetContent()) && bCreateIfMissing)
		{
			const FName InnerName = MakeUniqueObjectName(Tree, UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
			UCanvasPanel* InnerCP = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), InnerName);
			RootSZ->SetContent(InnerCP);
			if (USafeZoneSlot* SZSlot = Cast<USafeZoneSlot>(InnerCP->Slot))
			{
				SZSlot->SetHorizontalAlignment(HAlign_Fill);
				SZSlot->SetVerticalAlignment(VAlign_Fill);
			}
			return InnerCP;
		}
	}
	UCanvasPanel* FoundCanvas = nullptr;
	Tree->ForEachWidget([&FoundCanvas](UWidget* W)
	{
		if (!FoundCanvas && IsValid(W) && W->IsA<UCanvasPanel>())
		{
			FoundCanvas = Cast<UCanvasPanel>(W);
		}
	});
	return FoundCanvas;
}

FName FUIForgeWidgetTreeHelper::MakeUniqueWidgetName(const UWidgetTree* Tree, const UUIForgeThemeDataAsset* OptionalTheme, const FString& BaseName)
{
	const FString CleanBase = BaseName.IsEmpty() ? TEXT("Widget") : BaseName;
	for (int32 Index = 1; Index < 9999; ++Index)
	{
		const FName Candidate(*FString::Printf(TEXT("%s_%d"), *CleanBase, Index));
		if (!UIForgeWidgetTreeHelperPrivate::IsNameTaken(Tree, OptionalTheme, Candidate))
		{
			return Candidate;
		}
	}
	return MakeUniqueObjectName(const_cast<UWidgetTree*>(Tree), UWidget::StaticClass(), FName(*CleanBase));
}

void FUIForgeWidgetTreeHelper::CollectCompileErrors(UWidgetBlueprint* WidgetBP, TArray<FString>& OutErrors)
{
	OutErrors.Reset();
	if (!IsValid(WidgetBP))
	{
		return;
	}
	if (WidgetBP->Status == BS_Error)
	{
		OutErrors.Add(FString::Printf(TEXT("Blueprint '%s' finished compiling with BS_Error status."), *WidgetBP->GetName()));
	}
}

namespace UIForgeWidgetTreeHelperPrivate
{
	void CompileWidgetBPAndCollectErrors(UWidgetBlueprint* WidgetBP, TArray<FString>& OutErrors)
	{
		OutErrors.Reset();
		if (!IsValid(WidgetBP))
		{
			return;
		}
		FCompilerResultsLog ResultsLog;
		ResultsLog.SetSourcePath(WidgetBP->GetPathName());
		ResultsLog.BeginEvent(TEXT("$$ Compile $$"));
		FKismetEditorUtilities::CompileBlueprint(WidgetBP, EBlueprintCompileOptions::None, &ResultsLog);
		ResultsLog.EndEvent();

		for (const TSharedRef<FTokenizedMessage>& Msg : ResultsLog.Messages)
		{
			if (Msg->GetSeverity() == EMessageSeverity::Error)
			{
				OutErrors.Add(Msg->ToText().ToString());
			}
		}
		if (OutErrors.Num() == 0 && WidgetBP->Status == BS_Error)
		{
			OutErrors.Add(FString::Printf(TEXT("Blueprint '%s' finished compiling with BS_Error status."), *WidgetBP->GetName()));
		}
	}
}

bool FUIForgeWidgetTreeHelper::InspectWidgetTree(UWidgetBlueprint* WidgetBP, TSharedPtr<FJsonObject>& OutJson, FString& OutError)
{
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree))
	{
		OutError = TEXT("WidgetBlueprint or its WidgetTree is invalid.");
		return false;
	}

	OutJson = MakeShared<FJsonObject>();
	OutJson->SetStringField(TEXT("widget_blueprint"), WidgetBP->GetPathName());
	OutJson->SetStringField(TEXT("name"), WidgetBP->GetName());
	OutJson->SetBoolField(TEXT("is_mutable_game_package"), IsMutableGamePackage(WidgetBP));

	int32 TotalCount = 0;
	WidgetBP->WidgetTree->ForEachWidget([&TotalCount](UWidget* W)
	{
		if (IsValid(W)) { ++TotalCount; }
	});
	OutJson->SetNumberField(TEXT("total_widgets"), TotalCount);

	if (IsValid(WidgetBP->WidgetTree->RootWidget))
	{
		OutJson->SetObjectField(
			TEXT("root"),
			UIForgeWidgetTreeHelperPrivate::BuildNodeJsonRecursive(WidgetBP->WidgetTree, WidgetBP->WidgetTree->RootWidget, nullptr, 0, 0));
	}
	else
	{
		OutJson->SetField(TEXT("root"), MakeShared<FJsonValueNull>());
	}
	return true;
}

bool FUIForgeWidgetTreeHelper::ScanWidgetElements(UWidgetBlueprint* WidgetBP, TSharedPtr<FJsonObject>& OutJson, FString& OutError)
{
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree))
	{
		OutError = TEXT("WidgetBlueprint or its WidgetTree is invalid.");
		return false;
	}

	UWidgetTree* Tree = WidgetBP->WidgetTree;
	OutJson = MakeShared<FJsonObject>();
	OutJson->SetStringField(TEXT("widget_blueprint"), WidgetBP->GetPathName());
	OutJson->SetStringField(TEXT("name"), WidgetBP->GetName());
	OutJson->SetBoolField(TEXT("is_mutable_game_package"), IsMutableGamePackage(WidgetBP));

	TArray<TSharedPtr<FJsonValue>> Elements;
	TArray<TSharedPtr<FJsonValue>> Containers;
	TArray<TSharedPtr<FJsonValue>> Inputs;

	Tree->ForEachWidget([&](UWidget* W)
	{
		if (!IsValid(W)) { return; }
		const FString NameStr = W->GetName();
		if (NameStr.StartsWith(TEXT("Size_")) || NameStr.StartsWith(TEXT("LabelSize_")) || NameStr.StartsWith(TEXT("UIF_FXOverlay_")) || NameStr.StartsWith(TEXT("UIF_SliderFill_")))
		{
			return;
		}

		const bool bIsContainer = UIForgeWidgetTreeHelperPrivate::IsContainerWidget(W);
		const bool bIsInput = UIForgeWidgetTreeHelperPrivate::IsInputWidget(W);
		const bool bIsLeaf = UIForgeWidgetTreeHelperPrivate::IsLeafVisualWidget(W);
		if (!bIsContainer && !bIsInput && !bIsLeaf)
		{
			return;
		}

		UPanelWidget* Parent = W->GetParent();
		TSharedPtr<FJsonObject> Item = MakeShared<FJsonObject>();
		Item->SetStringField(TEXT("name"), NameStr);
		Item->SetStringField(TEXT("class"), W->GetClass()->GetName());
		Item->SetStringField(TEXT("widget_type"), UIForgeWidgetTreeHelperPrivate::ClassifyWidgetType(W));
		Item->SetStringField(TEXT("group"), ResolveSemanticGroupName(W).ToString());
		Item->SetStringField(TEXT("parent_name"), IsValid(Parent) ? Parent->GetName() : TEXT(""));
		Item->SetNumberField(TEXT("child_index"), IsValid(Parent) ? Parent->GetChildIndex(W) : -1);
		Item->SetStringField(TEXT("visibility"), UIForgeWidgetTreeHelperPrivate::VisibilityToString(W->GetVisibility()));
		Item->SetBoolField(TEXT("is_protected"), IsProtectedSubtreeNode(Tree, W));
		Item->SetBoolField(TEXT("is_container"), bIsContainer);
		Item->SetBoolField(TEXT("is_input"), bIsInput);
		UIForgeWidgetTreeHelperPrivate::PopulateSlotJson(Item, W->Slot);

		if (const UTextBlock* TB = Cast<UTextBlock>(W))
		{
			Item->SetStringField(TEXT("text"), TB->GetText().ToString());
		}

		Elements.Add(MakeShared<FJsonValueObject>(Item));
		if (bIsContainer) { Containers.Add(MakeShared<FJsonValueObject>(Item)); }
		if (bIsInput)     { Inputs.Add(MakeShared<FJsonValueObject>(Item)); }
	});

	OutJson->SetArrayField(TEXT("elements"), Elements);
	OutJson->SetArrayField(TEXT("containers"), Containers);
	OutJson->SetArrayField(TEXT("inputs"), Inputs);
	OutJson->SetNumberField(TEXT("count"), Elements.Num());
	return true;
}

FUIForgeWidgetCRUDResult FUIForgeWidgetTreeHelper::AddWidget(
	UWidgetBlueprint* WidgetBP,
	UUIForgeThemeDataAsset* OptionalTheme,
	FName GroupName,
	EUIForgeWidgetKind Kind,
	const FString& RequestedName,
	const FUIForgeWidgetSlotSpec& Spec)
{
	FUIForgeWidgetCRUDResult Result;
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree))
	{
		Result.HttpStatusHint = 400;
		Result.Error = TEXT("Invalid WidgetBlueprint or WidgetTree.");
		return Result;
	}
	if (!IsMutableGamePackage(WidgetBP))
	{
		Result.HttpStatusHint = 403;
		Result.Error = FString::Printf(TEXT("Refusing to mutate non-/Game/ or transient WidgetBlueprint '%s'."), *WidgetBP->GetPathName());
		return Result;
	}

	UWidgetTree* Tree = WidgetBP->WidgetTree;
	FName NewElemName = NAME_None;
	if (!RequestedName.IsEmpty())
	{
		if (!IsValidBlueprintWidgetName(RequestedName))
		{
			Result.HttpStatusHint = 400;
			Result.Error = FString::Printf(TEXT("Invalid widget name '%s'. Must start with letter/underscore and contain only alphanumerics/underscores."), *RequestedName);
			return Result;
		}
		if (IsReservedRootWidgetName(RequestedName))
		{
			Result.HttpStatusHint = 400;
			Result.Error = FString::Printf(TEXT("Widget name '%s' is reserved."), *RequestedName);
			return Result;
		}
		const FName Candidate(*RequestedName);
		if (UIForgeWidgetTreeHelperPrivate::IsNameTaken(Tree, OptionalTheme, Candidate))
		{
			Result.HttpStatusHint = 409;
			Result.Error = FString::Printf(TEXT("Widget name '%s' is already in use."), *RequestedName);
			return Result;
		}
		NewElemName = Candidate;
	}
	else
	{
		NewElemName = MakeUniqueWidgetName(Tree, OptionalTheme, GetDefaultPrefix(Kind));
	}

	UPanelWidget* RequestedParent = nullptr;
	if (!Spec.ParentName.IsEmpty())
	{
		UWidget* Found = Tree->FindWidget(FName(*Spec.ParentName));
		RequestedParent = Cast<UPanelWidget>(Found);
		if (!IsValid(RequestedParent))
		{
			Result.HttpStatusHint = 404;
			Result.Error = FString::Printf(TEXT("Parent container '%s' was not found or is not a UPanelWidget."), *Spec.ParentName);
			return Result;
		}
		if (!RequestedParent->CanAddMoreChildren())
		{
			Result.HttpStatusHint = 409;
			Result.Error = FString::Printf(TEXT("Parent container '%s' cannot accept more children."), *Spec.ParentName);
			return Result;
		}
	}

	const FVector2D DefaultSize = GetDefaultWidgetSize(Kind);
	const int32 DefaultZOrder = GetDefaultZOrder(Kind);
	UWidget* NewWidget = nullptr;
	UTextBlock* NewBtnLabel = nullptr;

	{
		FScopedTransaction Tx(LOCTEXT("AddWidgetTx", "UI Forge: Add Widget"));
		WidgetBP->Modify();
		Tree->Modify();
		if (IsValid(OptionalTheme))
		{
			OptionalTheme->Modify();
		}

		UPanelWidget* TargetParent = RequestedParent;
		if (!IsValid(TargetParent))
		{
			TargetParent = FindOrCreateTargetCanvas(Tree, true);
		}
		if (!IsValid(TargetParent))
		{
			Tx.Cancel();
			Result.HttpStatusHint = 400;
			Result.Error = TEXT("Could not find or create a UCanvasPanel in this WidgetBlueprint.");
			return Result;
		}
		TargetParent->Modify();

		switch (Kind)
		{
		case EUIForgeWidgetKind::Panel:
		{
			UBorder* Panel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), NewElemName);
			if (IsValid(Panel))
			{
				Panel->SetBrushColor(Spec.FillColor.IsSet() ? Spec.FillColor.GetValue() : FLinearColor(0.05f, 0.08f, 0.14f, 0.90f));
				NewWidget = Panel;
			}
			break;
		}
		case EUIForgeWidgetKind::Button:
		{
			UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass(), NewElemName);
			if (IsValid(Btn))
			{
				Btn->SetBackgroundColor(Spec.FillColor.IsSet() ? Spec.FillColor.GetValue() : FLinearColor(0.10f, 0.68f, 0.95f, 1.0f));
				FString Suffix = NewElemName.ToString();
				if (Suffix.StartsWith(TEXT("Btn_"))) { Suffix = Suffix.RightChop(4); }
				FName TxtName = FName(*(TEXT("Txt_Btn_") + Suffix));
				if (UIForgeWidgetTreeHelperPrivate::IsNameTaken(Tree, OptionalTheme, TxtName))
				{
					TxtName = MakeUniqueWidgetName(Tree, OptionalTheme, TEXT("Txt"));
				}
				NewBtnLabel = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TxtName);
				if (IsValid(NewBtnLabel))
				{
					NewBtnLabel->SetText(Spec.Text.IsSet() ? FText::FromString(Spec.Text.GetValue()) : LOCTEXT("NewBtnDefaultText", "BUTTON"));
					NewBtnLabel->SetColorAndOpacity(FSlateColor(Spec.TextColor.IsSet() ? Spec.TextColor.GetValue() : FLinearColor::White));
					NewBtnLabel->SetJustification(ETextJustify::Center);
					FSlateFontInfo FontInfo = NewBtnLabel->GetFont();
					FontInfo.Size = static_cast<float>(Spec.FontSize.IsSet() ? FMath::Clamp(Spec.FontSize.GetValue(), 6, 140) : 14);
					NewBtnLabel->SetFont(FontInfo);
					Btn->SetContent(NewBtnLabel);
				}
				NewWidget = Btn;
			}
			break;
		}
		case EUIForgeWidgetKind::Text:
		{
			UTextBlock* TB = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), NewElemName);
			if (IsValid(TB))
			{
				TB->SetText(Spec.Text.IsSet() ? FText::FromString(Spec.Text.GetValue()) : LOCTEXT("NewTxtDefaultText", "NEW LABEL"));
				TB->SetColorAndOpacity(FSlateColor(Spec.TextColor.IsSet() ? Spec.TextColor.GetValue() : FLinearColor::White));
				TB->SetJustification(ETextJustify::Center);
				FSlateFontInfo FontInfo = TB->GetFont();
				FontInfo.Size = static_cast<float>(Spec.FontSize.IsSet() ? FMath::Clamp(Spec.FontSize.GetValue(), 6, 140) : 18);
				TB->SetFont(FontInfo);
				NewWidget = TB;
			}
			break;
		}
		case EUIForgeWidgetKind::Image:
		{
			UImage* Img = Tree->ConstructWidget<UImage>(UImage::StaticClass(), NewElemName);
			if (IsValid(Img))
			{
				Img->SetColorAndOpacity(Spec.FillColor.IsSet() ? Spec.FillColor.GetValue() : FLinearColor(0.18f, 0.20f, 0.24f, 0.85f));
				NewWidget = Img;
			}
			break;
		}
		case EUIForgeWidgetKind::Bar:
		{
			UProgressBar* Bar = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), NewElemName);
			if (IsValid(Bar))
			{
				Bar->SetPercent(Spec.Percent.IsSet() ? FMath::Clamp(Spec.Percent.GetValue(), 0.0f, 1.0f) : 0.75f);
				Bar->SetFillColorAndOpacity(Spec.FillColor.IsSet() ? Spec.FillColor.GetValue() : FLinearColor(0.13f, 0.83f, 0.93f, 1.0f));
				NewWidget = Bar;
			}
			break;
		}
		case EUIForgeWidgetKind::Overlay:
		{
			NewWidget = Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), NewElemName);
			break;
		}
		case EUIForgeWidgetKind::HorizontalBox:
		{
			NewWidget = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), NewElemName);
			break;
		}
		case EUIForgeWidgetKind::VerticalBox:
		{
			NewWidget = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), NewElemName);
			break;
		}
		case EUIForgeWidgetKind::SizeBox:
		{
			USizeBox* SB = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), NewElemName);
			if (IsValid(SB))
			{
				SB->SetWidthOverride(Spec.Width.IsSet() ? FMath::Max(1.0f, Spec.Width.GetValue()) : DefaultSize.X);
				SB->SetHeightOverride(Spec.Height.IsSet() ? FMath::Max(1.0f, Spec.Height.GetValue()) : DefaultSize.Y);
				NewWidget = SB;
			}
			break;
		}
		case EUIForgeWidgetKind::ScrollBox:
		{
			NewWidget = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), NewElemName);
			break;
		}
		case EUIForgeWidgetKind::Slider:
		{
			USlider* Sld = Tree->ConstructWidget<USlider>(USlider::StaticClass(), NewElemName);
			if (IsValid(Sld))
			{
				Sld->SetValue(Spec.Percent.IsSet() ? FMath::Clamp(Spec.Percent.GetValue(), 0.0f, 1.0f) : 0.5f);
				NewWidget = Sld;
			}
			break;
		}
		case EUIForgeWidgetKind::CheckBox:
		{
			NewWidget = Tree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass(), NewElemName);
			break;
		}
		case EUIForgeWidgetKind::TextInput:
		{
			UEditableTextBox* Inp = Tree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), NewElemName);
			if (IsValid(Inp))
			{
				Inp->SetHintText(Spec.Text.IsSet() ? FText::FromString(Spec.Text.GetValue()) : LOCTEXT("NewInputHint", "Enter text..."));
				NewWidget = Inp;
			}
			break;
		}
		}

		if (!IsValid(NewWidget))
		{
			Tx.Cancel();
			Result.HttpStatusHint = 500;
			Result.Error = TEXT("Failed to construct widget inside WidgetTree.");
			return Result;
		}

		if (Spec.bVisible.IsSet())
		{
			const bool bVis = Spec.bVisible.GetValue();
			const bool bNonInteractiveLeaf = NewWidget->IsA<UTextBlock>() || NewWidget->IsA<UImage>();
			NewWidget->SetVisibility(bVis ? (bNonInteractiveLeaf ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Visible) : ESlateVisibility::Collapsed);
		}
		else if (NewWidget->IsA<UTextBlock>() || NewWidget->IsA<UImage>())
		{
			NewWidget->SetVisibility(ESlateVisibility::HitTestInvisible);
		}

		UPanelSlot* NewSlot = nullptr;
		if (UCanvasPanel* CanvasParent = Cast<UCanvasPanel>(TargetParent))
		{
			NewSlot = CanvasParent->AddChildToCanvas(NewWidget);
		}
		else
		{
			NewSlot = TargetParent->AddChild(NewWidget);
		}

		if (!IsValid(NewSlot))
		{
			Tx.Cancel();
			Result.HttpStatusHint = 500;
			Result.Error = TEXT("Failed to attach new widget to target parent container.");
			return Result;
		}

		UIForgeWidgetTreeHelperPrivate::ApplySlotSpecToSlot(NewSlot, Spec, DefaultSize, DefaultZOrder, true);

		if (IsValid(OptionalTheme))
		{
			const FName EffectiveGroup = GroupName.IsNone() ? ResolveSemanticGroupName(NewWidget) : GroupName;
			if (FUIForgeElementStyle* ElemStyle = OptionalTheme->FindOrAddElementStyle(EffectiveGroup, NewElemName))
			{
				if (Spec.bVisible.IsSet()) { ElemStyle->bVisible = Spec.bVisible.GetValue(); }
				if (UTextBlock* TB = Cast<UTextBlock>(NewWidget))
				{
					ElemStyle->bOverrideText = true;
					ElemStyle->TextOverride = TB->GetText();
					ElemStyle->bOverrideFontSize = true;
					ElemStyle->FontSize = Spec.FontSize.IsSet() ? FMath::Clamp(Spec.FontSize.GetValue(), 6, 140) : 18;
					ElemStyle->TextColor = Spec.TextColor.IsSet() ? Spec.TextColor.GetValue() : FLinearColor::White;
					ElemStyle->bOverrideJustification = true;
					ElemStyle->TextJustification = ETextJustify::Center;
				}
			}
			if (IsValid(NewBtnLabel))
			{
				if (FUIForgeElementStyle* TxtStyle = OptionalTheme->FindOrAddElementStyle(TEXT("05. Text Labels"), NewBtnLabel->GetFName()))
				{
					TxtStyle->bOverrideText = true;
					TxtStyle->TextOverride = NewBtnLabel->GetText();
					TxtStyle->bOverrideFontSize = true;
					TxtStyle->FontSize = Spec.FontSize.IsSet() ? FMath::Clamp(Spec.FontSize.GetValue(), 6, 140) : 14;
					TxtStyle->TextColor = Spec.TextColor.IsSet() ? Spec.TextColor.GetValue() : FLinearColor::White;
					TxtStyle->bOverrideJustification = true;
					TxtStyle->TextJustification = ETextJustify::Center;
				}
			}
			OptionalTheme->MarkPackageDirty();
		}

		SyncMissingWidgetGuids(WidgetBP);
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WidgetBP);
		FKismetEditorUtilities::CompileBlueprint(WidgetBP);
		WidgetBP->MarkPackageDirty();
	}

	if (IsValid(OptionalTheme))
	{
		OptionalTheme->OnThemeChanged.Broadcast(OptionalTheme);
	}

	Result.bOk = true;
	Result.HttpStatusHint = 200;
	Result.ElementName = NewElemName;
	Result.LabelElementName = IsValid(NewBtnLabel) ? NewBtnLabel->GetFName() : NAME_None;
	CollectCompileErrors(WidgetBP, Result.CompileErrors);
	return Result;
}

FUIForgeWidgetCRUDResult FUIForgeWidgetTreeHelper::RemoveWidget(
	UWidgetBlueprint* WidgetBP,
	UUIForgeThemeDataAsset* OptionalTheme,
	FName ElementName)
{
	FUIForgeWidgetCRUDResult Result;
	if (ElementName.IsNone())
	{
		Result.HttpStatusHint = 400;
		Result.Error = TEXT("Element name cannot be empty.");
		return Result;
	}

	UWidgetTree* Tree = (IsValid(WidgetBP) && IsValid(WidgetBP->WidgetTree)) ? WidgetBP->WidgetTree.Get() : nullptr;
	UWidget* TargetWidget = IsValid(Tree) ? Tree->FindWidget(ElementName) : nullptr;

	if (!IsValid(TargetWidget))
	{
		if (IsValid(OptionalTheme) && OptionalTheme->FindElementStyle(ElementName) != nullptr)
		{
			{
				FScopedTransaction Tx(LOCTEXT("DelThemeEntryTx", "UI Forge: Remove Theme Entry"));
				OptionalTheme->Modify();
				UIForgeWidgetTreeHelperPrivate::RemoveKeysFromTheme(OptionalTheme, { ElementName });
				OptionalTheme->MarkPackageDirty();
			}
			OptionalTheme->OnThemeChanged.Broadcast(OptionalTheme);
			Result.bOk = true;
			Result.ElementName = ElementName;
			Result.RemovedNames.Add(ElementName);
			return Result;
		}
		Result.HttpStatusHint = 404;
		Result.Error = FString::Printf(TEXT("Widget '%s' was not found."), *ElementName.ToString());
		return Result;
	}

	if (!IsMutableGamePackage(WidgetBP))
	{
		Result.HttpStatusHint = 403;
		Result.Error = FString::Printf(TEXT("Refusing to mutate non-/Game/ or transient WidgetBlueprint '%s'."), *WidgetBP->GetPathName());
		return Result;
	}

	if (IsProtectedSubtreeNode(Tree, TargetWidget))
	{
		Result.HttpStatusHint = 403;
		Result.Error = FString::Printf(TEXT("Cannot delete protected structural root widget '%s'."), *ElementName.ToString());
		return Result;
	}

	// Collect target + all descendants (e.g., button child label Txt_*).
	TArray<UWidget*> WidgetsToDelete;
	TArray<FName> RemovedNames;
	TFunction<void(UWidget*)> CollectSubtree = [&](UWidget* Node)
	{
		if (!IsValid(Node) || WidgetsToDelete.Contains(Node)) { return; }
		WidgetsToDelete.Add(Node);
		RemovedNames.AddUnique(Node->GetFName());
		if (UPanelWidget* Panel = Cast<UPanelWidget>(Node))
		{
			for (int32 i = 0; i < Panel->GetChildrenCount(); ++i)
			{
				CollectSubtree(Panel->GetChildAt(i));
			}
		}
	};
	CollectSubtree(TargetWidget);

	// Refuse if any descendant is protected.
	for (UWidget* W : WidgetsToDelete)
	{
		if (W != TargetWidget && IsProtectedSubtreeNode(Tree, W))
		{
			Result.HttpStatusHint = 403;
			Result.Error = FString::Printf(TEXT("Cannot delete '%s' because it contains protected root widget '%s'."), *ElementName.ToString(), *W->GetName());
			return Result;
		}
	}

	{
		FScopedTransaction Tx(LOCTEXT("DeleteWidgetTx", "UI Forge: Delete Widget"));
		WidgetBP->Modify();
		Tree->Modify();
		if (UPanelWidget* Parent = TargetWidget->GetParent())
		{
			Parent->Modify();
		}
		if (IsValid(OptionalTheme))
		{
			OptionalTheme->Modify();
		}

		for (UWidget* W : WidgetsToDelete)
		{
			if (!IsValid(W)) { continue; }
			const FName RemovedName = W->GetFName();
			W->Modify();
			W->RemoveFromParent();
			Tree->RemoveWidget(W);
			NotifyWidgetRemoved(WidgetBP, RemovedName);
		}

		if (IsValid(OptionalTheme))
		{
			UIForgeWidgetTreeHelperPrivate::RemoveKeysFromTheme(OptionalTheme, RemovedNames);
			OptionalTheme->MarkPackageDirty();
		}

		SyncMissingWidgetGuids(WidgetBP);
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WidgetBP);
		FKismetEditorUtilities::CompileBlueprint(WidgetBP);
		WidgetBP->MarkPackageDirty();
	}

	if (IsValid(OptionalTheme))
	{
		OptionalTheme->OnThemeChanged.Broadcast(OptionalTheme);
	}

	Result.bOk = true;
	Result.HttpStatusHint = 200;
	Result.ElementName = ElementName;
	Result.RemovedNames = MoveTemp(RemovedNames);
	CollectCompileErrors(WidgetBP, Result.CompileErrors);
	return Result;
}

FUIForgeWidgetCRUDResult FUIForgeWidgetTreeHelper::DuplicateWidget(
	UWidgetBlueprint* WidgetBP,
	UUIForgeThemeDataAsset* OptionalTheme,
	FName SourceElementName,
	const FString& RequestedNewName,
	float OffsetX,
	float OffsetY,
	bool bCopyThemeStyle)
{
	FUIForgeWidgetCRUDResult Result;
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree))
	{
		Result.HttpStatusHint = 400;
		Result.Error = TEXT("Invalid WidgetBlueprint or WidgetTree.");
		return Result;
	}
	if (!IsMutableGamePackage(WidgetBP))
	{
		Result.HttpStatusHint = 403;
		Result.Error = FString::Printf(TEXT("Refusing to mutate non-/Game/ or transient WidgetBlueprint '%s'."), *WidgetBP->GetPathName());
		return Result;
	}

	UWidgetTree* Tree = WidgetBP->WidgetTree;
	UWidget* SrcWidget = Tree->FindWidget(SourceElementName);
	if (!IsValid(SrcWidget))
	{
		Result.HttpStatusHint = 404;
		Result.Error = FString::Printf(TEXT("Source widget '%s' was not found."), *SourceElementName.ToString());
		return Result;
	}
	if (IsProtectedSubtreeNode(Tree, SrcWidget))
	{
		Result.HttpStatusHint = 403;
		Result.Error = FString::Printf(TEXT("Cannot duplicate protected structural root widget '%s'."), *SourceElementName.ToString());
		return Result;
	}

	UPanelWidget* ParentPanel = SrcWidget->GetParent();
	if (!IsValid(ParentPanel) || !ParentPanel->CanAddMoreChildren())
	{
		Result.HttpStatusHint = 409;
		Result.Error = TEXT("Parent container cannot accept another child widget.");
		return Result;
	}

	FName NewName = NAME_None;
	if (!RequestedNewName.IsEmpty())
	{
		if (!IsValidBlueprintWidgetName(RequestedNewName) || IsReservedRootWidgetName(RequestedNewName))
		{
			Result.HttpStatusHint = 400;
			Result.Error = FString::Printf(TEXT("Invalid or reserved widget name '%s'."), *RequestedNewName);
			return Result;
		}
		const FName Candidate(*RequestedNewName);
		if (UIForgeWidgetTreeHelperPrivate::IsNameTaken(Tree, OptionalTheme, Candidate))
		{
			Result.HttpStatusHint = 409;
			Result.Error = FString::Printf(TEXT("Widget name '%s' is already in use."), *RequestedNewName);
			return Result;
		}
		NewName = Candidate;
	}
	else
	{
		NewName = MakeUniqueWidgetName(Tree, OptionalTheme, SrcWidget->GetName());
	}

	UTextBlock* ClonedBtnTxt = nullptr;
	{
		FScopedTransaction Tx(LOCTEXT("DupWidgetTx", "UI Forge: Duplicate Widget"));
		WidgetBP->Modify();
		Tree->Modify();
		ParentPanel->Modify();
		if (IsValid(OptionalTheme) && bCopyThemeStyle)
		{
			OptionalTheme->Modify();
		}

		UWidget* Cloned = nullptr;
		FName SrcBtnTxtName = NAME_None;

		if (const UBorder* SrcBorder = Cast<UBorder>(SrcWidget))
		{
			UBorder* B = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), NewName);
			if (B) { B->SetBrushColor(SrcBorder->GetBrushColor()); Cloned = B; }
		}
		else if (const UButton* SrcBtn = Cast<UButton>(SrcWidget))
		{
			UButton* B = Tree->ConstructWidget<UButton>(UButton::StaticClass(), NewName);
			if (B)
			{
				B->SetBackgroundColor(SrcBtn->GetBackgroundColor());
				if (const UTextBlock* SrcTxt = Cast<UTextBlock>(SrcBtn->GetContent()))
				{
					SrcBtnTxtName = SrcTxt->GetFName();
					const FName NewTxtName = MakeUniqueWidgetName(Tree, OptionalTheme, SrcTxt->GetName());
					ClonedBtnTxt = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), NewTxtName);
					if (ClonedBtnTxt)
					{
						ClonedBtnTxt->SetText(SrcTxt->GetText());
						ClonedBtnTxt->SetColorAndOpacity(SrcTxt->GetColorAndOpacity());
						ClonedBtnTxt->SetFont(SrcTxt->GetFont());
						UIForgeWidgetTreeHelperPrivate::CopyTextJustification(ClonedBtnTxt, SrcTxt);
						B->SetContent(ClonedBtnTxt);
					}
				}
				Cloned = B;
			}
		}
		else if (const UTextBlock* SrcTB = Cast<UTextBlock>(SrcWidget))
		{
			UTextBlock* TB = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), NewName);
			if (TB)
			{
				TB->SetText(SrcTB->GetText());
				TB->SetColorAndOpacity(SrcTB->GetColorAndOpacity());
				TB->SetFont(SrcTB->GetFont());
				UIForgeWidgetTreeHelperPrivate::CopyTextJustification(TB, SrcTB);
				Cloned = TB;
			}
		}
		else if (const UImage* SrcImg = Cast<UImage>(SrcWidget))
		{
			UImage* Img = Tree->ConstructWidget<UImage>(UImage::StaticClass(), NewName);
			if (Img)
			{
				Img->SetBrush(SrcImg->GetBrush());
				Img->SetColorAndOpacity(SrcImg->GetColorAndOpacity());
				Cloned = Img;
			}
		}
		else if (const UProgressBar* SrcBar = Cast<UProgressBar>(SrcWidget))
		{
			UProgressBar* Bar = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), NewName);
			if (Bar)
			{
				Bar->SetPercent(SrcBar->GetPercent());
				Bar->SetFillColorAndOpacity(SrcBar->GetFillColorAndOpacity());
				Cloned = Bar;
			}
		}
		else if (SrcWidget->IsA<UOverlay>())
		{
			Cloned = Tree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), NewName);
		}
		else if (SrcWidget->IsA<UHorizontalBox>())
		{
			Cloned = Tree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), NewName);
		}
		else if (SrcWidget->IsA<UVerticalBox>())
		{
			Cloned = Tree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), NewName);
		}
		else if (const USizeBox* SrcSB = Cast<USizeBox>(SrcWidget))
		{
			USizeBox* SB = Tree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), NewName);
			if (SB)
			{
				if (SrcSB->IsWidthOverride())  { SB->SetWidthOverride(SrcSB->GetWidthOverride()); }
				if (SrcSB->IsHeightOverride()) { SB->SetHeightOverride(SrcSB->GetHeightOverride()); }
				Cloned = SB;
			}
		}
		else if (SrcWidget->IsA<UScrollBox>())
		{
			Cloned = Tree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), NewName);
		}
		else if (const USlider* SrcSlider = Cast<USlider>(SrcWidget))
		{
			USlider* Sld = Tree->ConstructWidget<USlider>(USlider::StaticClass(), NewName);
			if (Sld)
			{
				Sld->SetValue(SrcSlider->GetValue());
				Cloned = Sld;
			}
		}
		else if (const UCheckBox* SrcCB = Cast<UCheckBox>(SrcWidget))
		{
			UCheckBox* CB = Tree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass(), NewName);
			if (CB)
			{
				CB->SetIsChecked(SrcCB->IsChecked());
				Cloned = CB;
			}
		}
		else if (const UEditableTextBox* SrcInput = Cast<UEditableTextBox>(SrcWidget))
		{
			UEditableTextBox* Inp = Tree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), NewName);
			if (Inp)
			{
				Inp->SetText(SrcInput->GetText());
				Inp->SetHintText(SrcInput->GetHintText());
				Cloned = Inp;
			}
		}

		if (!IsValid(Cloned))
		{
			Tx.Cancel();
			Result.HttpStatusHint = 400;
			Result.Error = FString::Printf(TEXT("Duplicate does not support widget class '%s'."), *SrcWidget->GetClass()->GetName());
			return Result;
		}

		Cloned->SetVisibility(SrcWidget->GetVisibility());
		UPanelSlot* NewSlot = nullptr;
		if (UCanvasPanel* CanvasParent = Cast<UCanvasPanel>(ParentPanel))
		{
			NewSlot = CanvasParent->AddChildToCanvas(Cloned);
		}
		else
		{
			NewSlot = ParentPanel->AddChild(Cloned);
		}

		if (UCanvasPanelSlot* SrcCS = Cast<UCanvasPanelSlot>(SrcWidget->Slot))
		{
			if (UCanvasPanelSlot* NewCS = Cast<UCanvasPanelSlot>(NewSlot))
			{
				NewCS->SetAnchors(SrcCS->GetAnchors());
				NewCS->SetAlignment(SrcCS->GetAlignment());
				const FVector2D OffsetPos = SrcCS->GetPosition() + FVector2D(OffsetX, OffsetY);
				NewCS->SetPosition(FVector2D(FMath::GridSnap(OffsetPos.X, 8.0f), FMath::GridSnap(OffsetPos.Y, 8.0f)));
				NewCS->SetAutoSize(SrcCS->GetAutoSize());
				if (!SrcCS->GetAutoSize()) { NewCS->SetSize(SrcCS->GetSize()); }
				NewCS->SetZOrder(SrcCS->GetZOrder() + 1);
			}
		}

		if (IsValid(OptionalTheme) && bCopyThemeStyle)
		{
			const FName GroupName = ResolveSemanticGroupName(Cloned);
			if (FUIForgeElementStyle* NewStyle = OptionalTheme->FindOrAddElementStyle(GroupName, NewName))
			{
				if (const FUIForgeElementStyle* SrcStyle = OptionalTheme->FindElementStyle(SourceElementName))
				{
					*NewStyle = *SrcStyle;
					if (Cast<UCanvasPanelSlot>(SrcWidget->Slot) == nullptr)
					{
						NewStyle->PositionOffset += FVector2D(OffsetX, OffsetY);
					}
				}
			}
			if (IsValid(ClonedBtnTxt) && !SrcBtnTxtName.IsNone())
			{
				if (FUIForgeElementStyle* NewTxtStyle = OptionalTheme->FindOrAddElementStyle(TEXT("05. Text Labels"), ClonedBtnTxt->GetFName()))
				{
					if (const FUIForgeElementStyle* SrcTxtStyle = OptionalTheme->FindElementStyle(SrcBtnTxtName))
					{
						*NewTxtStyle = *SrcTxtStyle;
					}
				}
			}
			OptionalTheme->MarkPackageDirty();
		}

		SyncMissingWidgetGuids(WidgetBP);
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WidgetBP);
		FKismetEditorUtilities::CompileBlueprint(WidgetBP);
		WidgetBP->MarkPackageDirty();
	}

	if (IsValid(OptionalTheme) && bCopyThemeStyle)
	{
		OptionalTheme->OnThemeChanged.Broadcast(OptionalTheme);
	}

	Result.bOk = true;
	Result.HttpStatusHint = 200;
	Result.ElementName = NewName;
	Result.LabelElementName = IsValid(ClonedBtnTxt) ? ClonedBtnTxt->GetFName() : NAME_None;
	CollectCompileErrors(WidgetBP, Result.CompileErrors);
	return Result;
}

FUIForgeWidgetCRUDResult FUIForgeWidgetTreeHelper::RenameWidget(
	UWidgetBlueprint* WidgetBP,
	UUIForgeThemeDataAsset* OptionalTheme,
	FName OldName,
	const FString& NewName)
{
	FUIForgeWidgetCRUDResult Result;
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree) || OldName.IsNone())
	{
		Result.HttpStatusHint = 400;
		Result.Error = TEXT("Invalid WidgetBlueprint, WidgetTree, or source widget name.");
		return Result;
	}
	if (!IsMutableGamePackage(WidgetBP))
	{
		Result.HttpStatusHint = 403;
		Result.Error = FString::Printf(TEXT("Refusing to mutate non-/Game/ or transient WidgetBlueprint '%s'."), *WidgetBP->GetPathName());
		return Result;
	}

	UWidgetTree* Tree = WidgetBP->WidgetTree;
	UWidget* TargetWidget = Tree->FindWidget(OldName);
	if (!IsValid(TargetWidget))
	{
		Result.HttpStatusHint = 404;
		Result.Error = FString::Printf(TEXT("Widget '%s' was not found."), *OldName.ToString());
		return Result;
	}
	if (IsProtectedSubtreeNode(Tree, TargetWidget))
	{
		Result.HttpStatusHint = 403;
		Result.Error = FString::Printf(TEXT("Cannot rename protected structural root widget '%s'."), *OldName.ToString());
		return Result;
	}

	if (!IsValidBlueprintWidgetName(NewName) || IsReservedRootWidgetName(NewName))
	{
		Result.HttpStatusHint = 400;
		Result.Error = FString::Printf(TEXT("Invalid or reserved widget name '%s'."), *NewName);
		return Result;
	}

	const FName NewFName(*NewName);
	if (NewFName == OldName)
	{
		Result.bOk = true;
		Result.ElementName = OldName;
		return Result;
	}
	if (UIForgeWidgetTreeHelperPrivate::IsNameTaken(Tree, OptionalTheme, NewFName))
	{
		Result.HttpStatusHint = 409;
		Result.Error = FString::Printf(TEXT("Name '%s' is already in use."), *NewName);
		return Result;
	}

	{
		FScopedTransaction Tx(LOCTEXT("RenameWidgetTx", "UI Forge: Rename Widget"));
		WidgetBP->Modify();
		Tree->Modify();
		TargetWidget->Modify();

		if (!TargetWidget->Rename(*NewName, Tree, REN_DontCreateRedirectors))
		{
			Tx.Cancel();
			Result.HttpStatusHint = 500;
			Result.Error = FString::Printf(TEXT("Failed to rename '%s' to '%s'."), *OldName.ToString(), *NewName);
			return Result;
		}
		NotifyWidgetRenamed(WidgetBP, OldName, TargetWidget->GetFName());

		if (IsValid(OptionalTheme))
		{
			OptionalTheme->Modify();
			for (FUIForgeElementGroup& Group : OptionalTheme->ScreenGroups)
			{
				FUIForgeElementStyle MovedStyle;
				if (Group.Elements.RemoveAndCopyValue(OldName, MovedStyle))
				{
					Group.Elements.Add(NewFName, MoveTemp(MovedStyle));
					break;
				}
			}
			OptionalTheme->MarkPackageDirty();
		}

		SyncMissingWidgetGuids(WidgetBP);
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WidgetBP);
		FKismetEditorUtilities::CompileBlueprint(WidgetBP);
		WidgetBP->MarkPackageDirty();
	}

	if (IsValid(OptionalTheme))
	{
		OptionalTheme->OnThemeChanged.Broadcast(OptionalTheme);
	}

	Result.bOk = true;
	Result.HttpStatusHint = 200;
	Result.ElementName = NewFName;
	CollectCompileErrors(WidgetBP, Result.CompileErrors);
	return Result;
}

FUIForgeWidgetCRUDResult FUIForgeWidgetTreeHelper::ReparentWidget(
	UWidgetBlueprint* WidgetBP,
	FName ElementName,
	FName NewParentName,
	const FUIForgeWidgetSlotSpec* OptionalSlotSpec)
{
	FUIForgeWidgetCRUDResult Result;
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree) || ElementName.IsNone() || NewParentName.IsNone())
	{
		Result.HttpStatusHint = 400;
		Result.Error = TEXT("Invalid WidgetBlueprint, element name, or parent name.");
		return Result;
	}
	if (!IsMutableGamePackage(WidgetBP))
	{
		Result.HttpStatusHint = 403;
		Result.Error = FString::Printf(TEXT("Refusing to mutate non-/Game/ or transient WidgetBlueprint '%s'."), *WidgetBP->GetPathName());
		return Result;
	}

	UWidgetTree* Tree = WidgetBP->WidgetTree;
	UWidget* Target = Tree->FindWidget(ElementName);
	if (!IsValid(Target))
	{
		Result.HttpStatusHint = 404;
		Result.Error = FString::Printf(TEXT("Widget '%s' was not found."), *ElementName.ToString());
		return Result;
	}
	if (IsProtectedSubtreeNode(Tree, Target))
	{
		Result.HttpStatusHint = 403;
		Result.Error = FString::Printf(TEXT("Cannot reparent protected structural root widget '%s'."), *ElementName.ToString());
		return Result;
	}

	UPanelWidget* NewParent = Cast<UPanelWidget>(Tree->FindWidget(NewParentName));
	if (!IsValid(NewParent))
	{
		Result.HttpStatusHint = 404;
		Result.Error = FString::Printf(TEXT("Target parent '%s' was not found or is not a UPanelWidget."), *NewParentName.ToString());
		return Result;
	}
	if (Target == NewParent || UIForgeWidgetTreeHelperPrivate::WouldCreateCycle(Target, NewParent))
	{
		Result.HttpStatusHint = 400;
		Result.Error = FString::Printf(TEXT("Cannot reparent '%s' into itself or one of its descendants."), *ElementName.ToString());
		return Result;
	}

	UPanelWidget* OldParent = Target->GetParent();
	if (OldParent != NewParent && !NewParent->CanAddMoreChildren())
	{
		Result.HttpStatusHint = 409;
		Result.Error = FString::Printf(TEXT("Target parent '%s' cannot accept more children."), *NewParentName.ToString());
		return Result;
	}

	{
		FScopedTransaction Tx(LOCTEXT("ReparentWidgetTx", "UI Forge: Reparent Widget"));
		WidgetBP->Modify();
		Tree->Modify();
		if (IsValid(OldParent)) { OldParent->Modify(); }
		NewParent->Modify();
		Target->Modify();

		UPanelSlot* Slot = Target->Slot;
		if (OldParent != NewParent)
		{
			Target->RemoveFromParent();
			if (UCanvasPanel* CanvasParent = Cast<UCanvasPanel>(NewParent))
			{
				Slot = CanvasParent->AddChildToCanvas(Target);
			}
			else
			{
				Slot = NewParent->AddChild(Target);
			}
		}

		if (!IsValid(Slot))
		{
			Tx.Cancel();
			Result.HttpStatusHint = 500;
			Result.Error = TEXT("Failed to attach widget to target parent container.");
			return Result;
		}

		if (OptionalSlotSpec)
		{
			UIForgeWidgetTreeHelperPrivate::ApplySlotSpecToSlot(Slot, *OptionalSlotSpec, FVector2D(200.0f, 100.0f), 2, false);
		}

		SyncMissingWidgetGuids(WidgetBP);
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WidgetBP);
		FKismetEditorUtilities::CompileBlueprint(WidgetBP);
		WidgetBP->MarkPackageDirty();
	}

	Result.bOk = true;
	Result.HttpStatusHint = 200;
	Result.ElementName = ElementName;
	CollectCompileErrors(WidgetBP, Result.CompileErrors);
	return Result;
}

FUIForgeWidgetCRUDResult FUIForgeWidgetTreeHelper::SaveWidgetBlueprint(UWidgetBlueprint* WidgetBP)
{
	FUIForgeWidgetCRUDResult Result;
	if (!IsValid(WidgetBP))
	{
		Result.HttpStatusHint = 400;
		Result.Error = TEXT("Invalid WidgetBlueprint.");
		return Result;
	}
	if (!IsMutableGamePackage(WidgetBP))
	{
		Result.HttpStatusHint = 403;
		Result.Error = FString::Printf(TEXT("Refusing to save non-/Game/ or transient WidgetBlueprint '%s'."), *WidgetBP->GetPathName());
		return Result;
	}

	SyncMissingWidgetGuids(WidgetBP);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WidgetBP);
	UIForgeWidgetTreeHelperPrivate::CompileWidgetBPAndCollectErrors(WidgetBP, Result.CompileErrors);

	UPackage* Pkg = WidgetBP->GetOutermost();
	if (!IsValid(Pkg))
	{
		Result.HttpStatusHint = 500;
		Result.Error = TEXT("WidgetBlueprint package is invalid.");
		return Result;
	}

	const FString PackageFilename = FPackageName::LongPackageNameToFilename(Pkg->GetName(), FPackageName::GetAssetPackageExtension());
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	SaveArgs.Error = GError;
	SaveArgs.bWarnOfLongFilename = false;
	SaveArgs.SaveFlags = SAVE_None;

	const bool bSaved = UPackage::SavePackage(Pkg, WidgetBP, *PackageFilename, SaveArgs);
	if (!bSaved)
	{
		Result.HttpStatusHint = 500;
		Result.Error = FString::Printf(TEXT("UPackage::SavePackage failed for '%s'."), *PackageFilename);
		return Result;
	}

	Result.bOk = true;
	Result.HttpStatusHint = 200;
	Result.ElementName = WidgetBP->GetFName();
	Result.SavedFile = PackageFilename;
	return Result;
}

#undef LOCTEXT_NAMESPACE
