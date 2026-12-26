// Open-source under the MIT License. See LICENSE.

#include "UIForgeThemeDetailsCustomization.h"
#include "DetailCategoryBuilder.h"
#include "DetailLayoutBuilder.h"
#include "DetailWidgetRow.h"
#include "Editor.h"
#include "Framework/Application/SlateApplication.h"
#include "Styling/AppStyle.h"
#include "UIForgeStudioEditorModule.h"
#include "UIForgeThemeDataAsset.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "UIForgeThemeDetailsCustomization"

TSharedRef<IDetailCustomization> FUIForgeThemeDetailsCustomization::MakeInstance()
{
	return MakeShareable(new FUIForgeThemeDetailsCustomization());
}

void FUIForgeThemeDetailsCustomization::CustomizeDetails(IDetailLayoutBuilder& DetailBuilder)
{
	TArray<TWeakObjectPtr<UObject>> SelectedObjects;
	DetailBuilder.GetObjectsBeingCustomized(SelectedObjects);

	TWeakObjectPtr<UUIForgeThemeDataAsset> WeakTheme;
	for (const TWeakObjectPtr<UObject>& Obj : SelectedObjects)
	{
		if (UUIForgeThemeDataAsset* Candidate = Cast<UUIForgeThemeDataAsset>(Obj.Get()))
		{
			WeakTheme = Candidate;
			break;
		}
	}

	IDetailCategoryBuilder& PreviewCat = DetailBuilder.EditCategory(
		TEXT("00. Live Editor Preview"),
		FText::FromString(TEXT("00. Live Editor Preview")),
		ECategoryPriority::Important);

	PreviewCat.AddCustomRow(FText::FromString(TEXT("Open Live Theme Preview")))
	.WholeRowContent()
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0.0f, 6.0f, 0.0f, 4.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				SNew(SButton)
				.ButtonStyle(FAppStyle::Get(), "FlatButton.Primary")
				.ContentPadding(FMargin(16.0f, 8.0f))
				.OnClicked_Lambda([WeakTheme]() -> FReply
				{
					if (!IsEngineExitRequested() && !IsGarbageCollecting() && UObjectInitialized() && GEditor && FSlateApplication::IsInitialized() && WeakTheme.IsValid())
					{
						FUIForgeStudioEditorModule::OpenLivePreviewForTheme(WeakTheme.Get());
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock)
					.Text(LOCTEXT("OpenLivePreviewButton", "Open in UI Forge Studio"))
					.Font(FAppStyle::GetFontStyle("NormalFontBold"))
				]
			]
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0.0f, 2.0f, 0.0f, 6.0f)
		[
			SNew(STextBlock)
			.AutoWrapText(true)
			.Text(LOCTEXT("LivePreviewHelpText", "Edit Metadata, Sprites, Materials, FX Animation Layers, Text, PositionOffset, or AnchorPreset below and preview live in UI Forge Studio — no PIE needed."))
			.Font(FAppStyle::GetFontStyle("SmallFont"))
			.ColorAndOpacity(FSlateColor::UseSubduedForeground())
		]
	];

	if (!IsEngineExitRequested() && !IsGarbageCollecting() && UObjectInitialized() && GEditor && FSlateApplication::IsInitialized() && WeakTheme.IsValid())
	{
		FUIForgeStudioEditorModule::SyncOpenPreviewTheme(WeakTheme.Get());
	}
}

#undef LOCTEXT_NAMESPACE
