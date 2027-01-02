// Open-source under the MIT License. See LICENSE.

#include "UIForgePreviewCaptureLibrary.h"
#include "AssetCompilingManager.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CheckBox.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/SafeZone.h"
#include "Components/SafeZoneSlot.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Editor.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "ImageUtils.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "MaterialGraph/MaterialGraph.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpression.h"
#include "Materials/MaterialExpressionComment.h"
#include "Runtime/Launch/Resources/Version.h"
#include "Materials/MaterialFunction.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderDeferredCleanup.h"
#include "RenderingThread.h"
#include "ScopedTransaction.h"
#include "ShaderCompiler.h"
#include "Slate/WidgetRenderer.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateTypes.h"
#include "TextureResource.h"
#include "UIForgeBlueprintLibrary.h"
#include "UIForgeController.h"
#include "UIForgeShowcaseWidget.h"
#include "UIForgeTemplateWidget.h"
#include "UIForgeStudioEditorModule.h"
#include "UIForgeThemeDataAsset.h"
#include "UIForgeWidgetTreeHelper.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectHash.h"
#include "WidgetBlueprint.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SWidget.h"

namespace UIForgeCapturePrivate
{
	inline bool IsMutableAuthoringPackage(const UObject* Asset, bool bAllowPluginContent)
	{
		if (!IsValid(Asset))
		{
			return false;
		}
		if (FUIForgeWidgetTreeHelper::IsMutableGamePackage(Asset))
		{
			return true;
		}
		if (!bAllowPluginContent)
		{
			return false;
		}
		const UPackage* Pkg = Asset->GetOutermost();
		if (!IsValid(Pkg) || Pkg == GetTransientPackage() || Pkg->HasAnyFlags(RF_Transient))
		{
			return false;
		}
		const FString PkgName = Pkg->GetName();
		return FPackageName::IsValidLongPackageName(PkgName)
			&& PkgName.StartsWith(TEXT("/UIForgeStudio/"), ESearchCase::CaseSensitive)
			&& !PkgName.Contains(TEXT(".."))
			&& !PkgName.Contains(TEXT("\\"));
	}

	inline void SyncMissingWidgetGuids(UWidgetBlueprint* WBP)
	{
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 6
		if (!IsValid(WBP) || !IsValid(WBP->WidgetTree)) { return; }
		WBP->WidgetTree->ForEachWidget([WBP](UWidget* W)
		{
			if (IsValid(W))
			{
				const FName WidgetName = W->GetFName();
				if (!WidgetName.IsNone() && !WBP->WidgetVariableNameToGuidMap.Contains(WidgetName))
				{
					WBP->OnVariableAdded(WidgetName);
				}
			}
		});
#endif
	}

	bool SanitizeOutputPNGPath(const FString& Path, FString& OutSafePath)
	{
		OutSafePath.Reset();

		FString CleanPath = Path.TrimStartAndEnd();
		if (CleanPath.IsEmpty())
		{
			return false;
		}

		// Reject UNC prefixes before and after slash normalization.
		if (CleanPath.StartsWith(TEXT("//")) || CleanPath.StartsWith(TEXT("\\\\")))
		{
			return false;
		}

		FPaths::NormalizeFilename(CleanPath);
		if (CleanPath.IsEmpty() || CleanPath.StartsWith(TEXT("//")) || CleanPath.StartsWith(TEXT("\\\\")))
		{
			return false;
		}

		for (int32 Idx = 0; Idx < CleanPath.Len(); ++Idx)
		{
			const TCHAR Ch = CleanPath[Idx];
			if (static_cast<uint32>(Ch) < 32u)
			{
				return false;
			}

			if (Ch == TEXT('<') || Ch == TEXT('>') || Ch == TEXT('"') || Ch == TEXT('|') || Ch == TEXT('?') || Ch == TEXT('*'))
			{
				return false;
			}

			if (Ch == TEXT(':'))
			{
				const bool bValidDrivePrefix = (Idx == 1) && FChar::IsAlpha(CleanPath[0]) && CleanPath.Len() > 2 && CleanPath[2] == TEXT('/');
				if (!bValidDrivePrefix)
				{
					return false;
				}
			}
		}

		if (!CleanPath.EndsWith(TEXT(".png"), ESearchCase::IgnoreCase))
		{
			return false;
		}

		TArray<FString> Segments;
		CleanPath.ParseIntoArray(Segments, TEXT("/"), true);
		if (Segments.Contains(TEXT("..")))
		{
			return false;
		}

		const FString FullPath = FPaths::ConvertRelativePathToFull(CleanPath);
		if (FullPath.IsEmpty() || !FullPath.EndsWith(TEXT(".png"), ESearchCase::IgnoreCase))
		{
			return false;
		}

		TArray<FString> FullSegments;
		FullPath.ParseIntoArray(FullSegments, TEXT("/"), true);
		if (FullSegments.Contains(TEXT("..")))
		{
			return false;
		}

		TArray<FString> ApprovedRoots;
		ApprovedRoots.Add(FPaths::ProjectSavedDir());
		ApprovedRoots.Add(FPaths::ProjectDir());
		ApprovedRoots.Add(FPaths::ProjectPluginsDir());

		bool bUnderApprovedRoot = false;
		for (const FString& Root : ApprovedRoots)
		{
			if (!Root.IsEmpty() && FPaths::IsUnderDirectory(FullPath, Root))
			{
				bUnderApprovedRoot = true;
				break;
			}
		}

		if (!bUnderApprovedRoot)
		{
			return false;
		}

		OutSafePath = FullPath;
		return true;
	}

	FLinearColor SanitizeLinearColor(const FLinearColor& InColor, const FLinearColor& FallbackColor)
	{
		return FLinearColor(
			FMath::IsFinite(InColor.R) ? InColor.R : FallbackColor.R,
			FMath::IsFinite(InColor.G) ? InColor.G : FallbackColor.G,
			FMath::IsFinite(InColor.B) ? InColor.B : FallbackColor.B,
			FMath::IsFinite(InColor.A) ? InColor.A : FallbackColor.A);
	}

	UWorld* ResolveEditorOrGameWorld()
	{
		if (GEditor)
		{
			if (UWorld* EditorWorld = GEditor->GetEditorWorldContext().World())
			{
				return EditorWorld;
			}
		}
		return GWorld;
	}

	bool SaveRenderTargetPixelsToPNG(UTextureRenderTarget2D* RenderTarget, const FString& OutputPNGPath, int32 Width, int32 Height, bool bForceOpaqueAlpha)
	{
		FString SafeOutputPath;
		if (!IsValid(RenderTarget) || !SanitizeOutputPNGPath(OutputPNGPath, SafeOutputPath))
		{
			return false;
		}

		FTextureRenderTargetResource* Resource = RenderTarget->GameThread_GetRenderTargetResource();
		if (!Resource)
		{
			return false;
		}

		TArray<FColor> OutColors;
		if (!Resource->ReadPixels(OutColors) || OutColors.Num() != Width * Height)
		{
			return false;
		}

		if (bForceOpaqueAlpha)
		{
			for (FColor& Pixel : OutColors)
			{
				Pixel.A = 255;
			}
		}

		TArray64<uint8> PNGBytes;
		FImageUtils::PNGCompressImageArray(Width, Height, TArrayView64<const FColor>(OutColors.GetData(), OutColors.Num()), PNGBytes);
		if (PNGBytes.Num() == 0)
		{
			return false;
		}

		const FString Dir = FPaths::GetPath(SafeOutputPath);
		if (!Dir.IsEmpty())
		{
			IFileManager::Get().MakeDirectory(*Dir, true);
		}

		return FFileHelper::SaveArrayToFile(PNGBytes, *SafeOutputPath);
	}

	void FlushPendingCompilation()
	{
		check(IsInGameThread());
#if WITH_EDITOR
		if (GShaderCompilingManager)
		{
			GShaderCompilingManager->FinishAllCompilation();
		}
		FAssetCompilingManager::Get().FinishAllCompilation();
#endif
	}

	/** Detaches outered material expressions/comments from an asset and queues them for GC. */
	void DetachAndGarbageCollectMaterialSubobjects(UObject* Outer)
	{
		TArray<UObject*> StaleObjects;
		ForEachObjectWithOuter(
			Outer,
			[&StaleObjects](UObject* Obj)
			{
				if (IsValid(Obj) && (Obj->IsA<UMaterialExpression>() || Obj->IsA<UMaterialExpressionComment>()))
				{
					StaleObjects.Add(Obj);
				}
			},
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 8
			EGetObjectsFlags::None);
#else
			false);
#endif

		for (UObject* Obj : StaleObjects)
		{
			Obj->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
			Obj->MarkAsGarbage();
		}
	}

	enum class EUIForgeSpawnWidgetKind : uint8
	{
		Panel,
		Button,
		ProgressBar,
		Image,
		Text
	};

	void ResolveCanvasAnchorPreset(EUIForgeAnchorPreset Preset, FAnchors& OutAnchors, FVector2D& OutAlignment)
	{
		switch (Preset)
		{
		case EUIForgeAnchorPreset::TopLeft:
			OutAnchors = FAnchors(0.0f, 0.0f, 0.0f, 0.0f);
			OutAlignment = FVector2D(0.0f, 0.0f);
			break;
		case EUIForgeAnchorPreset::TopCenter:
			OutAnchors = FAnchors(0.5f, 0.0f, 0.5f, 0.0f);
			OutAlignment = FVector2D(0.5f, 0.0f);
			break;
		case EUIForgeAnchorPreset::TopRight:
			OutAnchors = FAnchors(1.0f, 0.0f, 1.0f, 0.0f);
			OutAlignment = FVector2D(1.0f, 0.0f);
			break;
		case EUIForgeAnchorPreset::CenterLeft:
			OutAnchors = FAnchors(0.0f, 0.5f, 0.0f, 0.5f);
			OutAlignment = FVector2D(0.0f, 0.5f);
			break;
		case EUIForgeAnchorPreset::Center:
			OutAnchors = FAnchors(0.5f, 0.5f, 0.5f, 0.5f);
			OutAlignment = FVector2D(0.5f, 0.5f);
			break;
		case EUIForgeAnchorPreset::CenterRight:
			OutAnchors = FAnchors(1.0f, 0.5f, 1.0f, 0.5f);
			OutAlignment = FVector2D(1.0f, 0.5f);
			break;
		case EUIForgeAnchorPreset::BottomLeft:
			OutAnchors = FAnchors(0.0f, 1.0f, 0.0f, 1.0f);
			OutAlignment = FVector2D(0.0f, 1.0f);
			break;
		case EUIForgeAnchorPreset::BottomCenter:
			OutAnchors = FAnchors(0.5f, 1.0f, 0.5f, 1.0f);
			OutAlignment = FVector2D(0.5f, 1.0f);
			break;
		case EUIForgeAnchorPreset::BottomRight:
			OutAnchors = FAnchors(1.0f, 1.0f, 1.0f, 1.0f);
			OutAlignment = FVector2D(1.0f, 1.0f);
			break;
		case EUIForgeAnchorPreset::StretchFill:
			OutAnchors = FAnchors(0.0f, 0.0f, 1.0f, 1.0f);
			OutAlignment = FVector2D(0.0f, 0.0f);
			break;
		default:
			OutAnchors = FAnchors(0.0f, 0.0f, 0.0f, 0.0f);
			OutAlignment = FVector2D(0.0f, 0.0f);
			break;
		}
	}

	EUIForgeSpawnWidgetKind ClassifyThemeElementKind(FName GroupName, FName ElementName, const FUIForgeElementStyle& Style)
	{
		// 1. Classify by Group.GroupName
		const FString GroupStr = GroupName.ToString();
		if (GroupStr.Contains(TEXT("Panel"), ESearchCase::IgnoreCase) || GroupStr.Contains(TEXT("Card"), ESearchCase::IgnoreCase))
		{
			return EUIForgeSpawnWidgetKind::Panel;
		}
		if (GroupStr.Contains(TEXT("Button"), ESearchCase::IgnoreCase))
		{
			return EUIForgeSpawnWidgetKind::Button;
		}
		if (GroupStr.Contains(TEXT("Bar"), ESearchCase::IgnoreCase) || GroupStr.Contains(TEXT("Progress"), ESearchCase::IgnoreCase))
		{
			return EUIForgeSpawnWidgetKind::ProgressBar;
		}
		if (GroupStr.Contains(TEXT("Image"), ESearchCase::IgnoreCase) || GroupStr.Contains(TEXT("Icon"), ESearchCase::IgnoreCase))
		{
			return EUIForgeSpawnWidgetKind::Image;
		}
		if (GroupStr.Contains(TEXT("Text"), ESearchCase::IgnoreCase) || GroupStr.Contains(TEXT("Label"), ESearchCase::IgnoreCase))
		{
			return EUIForgeSpawnWidgetKind::Text;
		}

		// 2. Fallback by element name prefix
		const FString NameStr = ElementName.ToString();
		if (NameStr.StartsWith(TEXT("Border_"), ESearchCase::IgnoreCase) || NameStr.StartsWith(TEXT("Panel_"), ESearchCase::IgnoreCase))
		{
			return EUIForgeSpawnWidgetKind::Panel;
		}
		if (NameStr.StartsWith(TEXT("Btn_"), ESearchCase::IgnoreCase))
		{
			return EUIForgeSpawnWidgetKind::Button;
		}
		if (NameStr.StartsWith(TEXT("Bar_"), ESearchCase::IgnoreCase) || NameStr.StartsWith(TEXT("Progress_"), ESearchCase::IgnoreCase))
		{
			return EUIForgeSpawnWidgetKind::ProgressBar;
		}
		if (NameStr.StartsWith(TEXT("Img_"), ESearchCase::IgnoreCase) || NameStr.StartsWith(TEXT("Icon_"), ESearchCase::IgnoreCase))
		{
			return EUIForgeSpawnWidgetKind::Image;
		}
		if (NameStr.StartsWith(TEXT("Txt_"), ESearchCase::IgnoreCase)
			|| NameStr.StartsWith(TEXT("Text_"), ESearchCase::IgnoreCase)
			|| NameStr.StartsWith(TEXT("Lbl_"), ESearchCase::IgnoreCase))
		{
			return EUIForgeSpawnWidgetKind::Text;
		}

		// 3. Final fallback by style content
		if (Style.bOverrideText)
		{
			return EUIForgeSpawnWidgetKind::Text;
		}
		if (IsValid(Style.IdleSprite) || UUIForgeThemeDataAsset::IsValidUIMaterial(Style.IdleMaterial))
		{
			return EUIForgeSpawnWidgetKind::Image;
		}
		return EUIForgeSpawnWidgetKind::Panel;
	}

	FVector2D GetDefaultWidgetSize(EUIForgeSpawnWidgetKind Kind)
	{
		switch (Kind)
		{
		case EUIForgeSpawnWidgetKind::Panel:       return FVector2D(260.0f, 160.0f);
		case EUIForgeSpawnWidgetKind::Button:      return FVector2D(200.0f, 48.0f);
		case EUIForgeSpawnWidgetKind::Image:       return FVector2D(128.0f, 128.0f);
		case EUIForgeSpawnWidgetKind::ProgressBar: return FVector2D(260.0f, 24.0f);
		case EUIForgeSpawnWidgetKind::Text:        return FVector2D::ZeroVector;
		default:                                   return FVector2D(200.0f, 100.0f);
		}
	}

	UCanvasPanel* FindOrCreateRootCanvas(UWidgetTree* Tree)
	{
		if (!IsValid(Tree))
		{
			return nullptr;
		}

		if (!IsValid(Tree->RootWidget))
		{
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
			if (!IsValid(RootSZ->GetContent()))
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
}

bool UUIForgePreviewCaptureLibrary::CaptureMaterialPreviewToPNG(
	UMaterialInterface* Material,
	const FString& OutputPNGPath,
	int32 Width,
	int32 Height,
	float HoverValue,
	float PressedValue,
	float FillPercent,
	float DamageFlash,
	float ActiveState,
	FLinearColor TintColor,
	float ManualTime,
	float LockAlpha,
	float SheenProgress)
{
	if (!IsInGameThread())
	{
		UE_LOG(LogUIForgeStudioEditor, Error, TEXT("CaptureMaterialPreviewToPNG must be called on the Game Thread."));
		return false;
	}

	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return false;
	}

	FString SafeOutputPath;
	if (!IsValid(Material) || !UIForgeCapturePrivate::SanitizeOutputPNGPath(OutputPNGPath, SafeOutputPath))
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("CaptureMaterialPreviewToPNG: Invalid material or unsafe output PNG path '%s'."), *OutputPNGPath);
		return false;
	}

	if (Width < 16 || Width > 2048 || Height < 16 || Height > 2048)
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("CaptureMaterialPreviewToPNG: Dimensions %dx%d out of 16..2048 range."), Width, Height);
		return false;
	}

	TStrongObjectPtr<UMaterialInterface> KeepMaterialAlive(Material);

	UWorld* World = UIForgeCapturePrivate::ResolveEditorOrGameWorld();
	if (!IsValid(World))
	{
		return false;
	}

	UIForgeCapturePrivate::FlushPendingCompilation();

	if (!IsValid(KeepMaterialAlive.Get()) || IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return false;
	}

	TStrongObjectPtr<UMaterialInstanceDynamic> MID(UMaterialInstanceDynamic::Create(KeepMaterialAlive.Get(), GetTransientPackage()));
	if (!IsValid(MID.Get()))
	{
		return false;
	}

	const float SafeHover = FMath::IsFinite(HoverValue) ? FMath::Clamp(HoverValue, 0.0f, 1.0f) : 0.0f;
	const float SafePressed = FMath::IsFinite(PressedValue) ? FMath::Clamp(PressedValue, 0.0f, 1.0f) : 0.0f;
	const float SafeLock = FMath::IsFinite(LockAlpha) ? FMath::Clamp(LockAlpha, 0.0f, 1.0f) : 0.0f;
	const float SafeFlash = FMath::IsFinite(DamageFlash) ? FMath::Clamp(DamageFlash, 0.0f, 10.0f) : 0.0f;

	MID->SetScalarParameterValue(TEXT("Hover"), SafeHover);
	MID->SetScalarParameterValue(TEXT("HoverAlpha"), SafeHover);
	MID->SetScalarParameterValue(TEXT("Pressed"), SafePressed);
	MID->SetScalarParameterValue(TEXT("PressAlpha"), SafePressed);
	MID->SetScalarParameterValue(TEXT("Locked"), SafeLock);
	MID->SetScalarParameterValue(TEXT("LockAlpha"), SafeLock);
	if (FMath::IsFinite(SheenProgress) && SheenProgress >= 0.0f)
	{
		MID->SetScalarParameterValue(TEXT("SheenProgress"), FMath::Clamp(SheenProgress, 0.0f, 1.0f));
	}
	MID->SetScalarParameterValue(TEXT("FillPercent"), FMath::IsFinite(FillPercent) ? FMath::Clamp(FillPercent, 0.0f, 1.0f) : 0.72f);
	MID->SetScalarParameterValue(TEXT("DamageFlash"), SafeFlash);
	MID->SetScalarParameterValue(TEXT("ActiveState"), FMath::IsFinite(ActiveState) ? ActiveState : 0.0f);
	MID->SetScalarParameterValue(TEXT("AnimSpeed"), 1.0f);
	MID->SetScalarParameterValue(TEXT("bEnableAnim"), 1.0f);
	if (FMath::IsFinite(ManualTime) && ManualTime >= 0.0f)
	{
		MID->SetScalarParameterValue(TEXT("UseManualTime"), 1.0f);
		MID->SetScalarParameterValue(TEXT("ManualTime"), FMath::Clamp(ManualTime, 0.0f, 1000.0f));
	}
	else
	{
		MID->SetScalarParameterValue(TEXT("UseManualTime"), 0.0f);
		MID->SetScalarParameterValue(TEXT("ManualTime"), 0.0f);
	}
	MID->SetVectorParameterValue(TEXT("TintColor"), UIForgeCapturePrivate::SanitizeLinearColor(TintColor, FLinearColor::White));

	const FLinearColor DarkBackdrop(0.02f, 0.025f, 0.05f, 1.0f);
	TStrongObjectPtr<UTextureRenderTarget2D> RT(UKismetRenderingLibrary::CreateRenderTarget2D(World, Width, Height, RTF_RGBA8, DarkBackdrop, false, false));
	if (!IsValid(RT.Get()))
	{
		return false;
	}

	UKismetRenderingLibrary::DrawMaterialToRenderTarget(World, RT.Get(), MID.Get());
	FlushRenderingCommands();

	const bool bSaved = UIForgeCapturePrivate::SaveRenderTargetPixelsToPNG(RT.Get(), SafeOutputPath, Width, Height, true);
	UKismetRenderingLibrary::ReleaseRenderTarget2D(RT.Get());
	FlushRenderingCommands();
	RT->MarkAsGarbage();
	return bSaved;
}

bool UUIForgePreviewCaptureLibrary::CaptureTexturePreviewToPNG(
	UTexture2D* Texture,
	const FString& OutputPNGPath,
	int32 Width,
	int32 Height,
	FLinearColor TintColor)
{
	if (!IsInGameThread())
	{
		UE_LOG(LogUIForgeStudioEditor, Error, TEXT("CaptureTexturePreviewToPNG must be called on the Game Thread."));
		return false;
	}

	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return false;
	}

	if (!FSlateApplication::IsInitialized())
	{
		UE_LOG(LogUIForgeStudioEditor, Error, TEXT("CaptureTexturePreviewToPNG: Slate application is not initialized."));
		return false;
	}

	FString SafeOutputPath;
	if (!IsValid(Texture) || !UIForgeCapturePrivate::SanitizeOutputPNGPath(OutputPNGPath, SafeOutputPath))
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("CaptureTexturePreviewToPNG: Invalid texture or unsafe output PNG path '%s'."), *OutputPNGPath);
		return false;
	}

	if (Width < 16 || Width > 2048 || Height < 16 || Height > 2048)
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("CaptureTexturePreviewToPNG: Dimensions %dx%d out of 16..2048 range."), Width, Height);
		return false;
	}

	TStrongObjectPtr<UTexture2D> KeepTextureAlive(Texture);

	UWorld* World = UIForgeCapturePrivate::ResolveEditorOrGameWorld();
	if (!IsValid(World))
	{
		return false;
	}

	UIForgeCapturePrivate::FlushPendingCompilation();

	if (!IsValid(KeepTextureAlive.Get()) || IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return false;
	}

	const FLinearColor SafeTint = UIForgeCapturePrivate::SanitizeLinearColor(TintColor, FLinearColor::White);
	const FLinearColor DarkBackdrop(FColor(0x0B, 0x0E, 0x17, 0xFF));
	TStrongObjectPtr<UTextureRenderTarget2D> RT(UKismetRenderingLibrary::CreateRenderTarget2D(World, Width, Height, RTF_RGBA8, DarkBackdrop, false, false));
	if (!IsValid(RT.Get()))
	{
		return false;
	}

	FSlateBrush TextureBrush;
	TextureBrush.SetResourceObject(KeepTextureAlive.Get());
	TextureBrush.SetImageSize(FVector2D(static_cast<float>(KeepTextureAlive->GetSizeX()), static_cast<float>(KeepTextureAlive->GetSizeY())));
	TextureBrush.DrawAs = ESlateBrushDrawType::Image;
	TextureBrush.TintColor = FSlateColor(SafeTint);

	TSharedRef<SWidget> ImageWidget = SNew(SImage).Image(&TextureBrush);

	FWidgetRenderer* Renderer = new FWidgetRenderer(true, true);
	Renderer->SetIsPrepassNeeded(true);

	const FVector2D DrawSize(static_cast<float>(Width), static_cast<float>(Height));
	Renderer->DrawWidget(RT.Get(), ImageWidget, DrawSize, 0.016f);
	FlushRenderingCommands();

	BeginCleanup(Renderer);
	Renderer = nullptr;

	const bool bSaved = UIForgeCapturePrivate::SaveRenderTargetPixelsToPNG(RT.Get(), SafeOutputPath, Width, Height, true);

	UKismetRenderingLibrary::ReleaseRenderTarget2D(RT.Get());
	FlushRenderingCommands();
	RT->MarkAsGarbage();
	return bSaved;
}

bool UUIForgePreviewCaptureLibrary::CaptureShowcaseTabToPNG(
	TSubclassOf<UUIForgeShowcaseWidget> WidgetClass,
	UUIForgeThemeDataAsset* Theme,
	int32 TabIndex,
	const FString& OutputPNGPath,
	int32 Width,
	int32 Height)
{
	if (!IsInGameThread())
	{
		UE_LOG(LogUIForgeStudioEditor, Error, TEXT("CaptureShowcaseTabToPNG must be called on the Game Thread."));
		return false;
	}

	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return false;
	}

	if (!FSlateApplication::IsInitialized())
	{
		UE_LOG(LogUIForgeStudioEditor, Error, TEXT("CaptureShowcaseTabToPNG: Slate application is not initialized."));
		return false;
	}

	FString SafeOutputPath;
	if (!UIForgeCapturePrivate::SanitizeOutputPNGPath(OutputPNGPath, SafeOutputPath))
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("CaptureShowcaseTabToPNG: Unsafe output PNG path '%s'."), *OutputPNGPath);
		return false;
	}

	if (Width < 16 || Width > 2048 || Height < 16 || Height > 2048)
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("CaptureShowcaseTabToPNG: Dimensions %dx%d out of 16..2048 range."), Width, Height);
		return false;
	}

	UWorld* World = UIForgeCapturePrivate::ResolveEditorOrGameWorld();
	if (!IsValid(World) || World->bIsTearingDown)
	{
		return false;
	}

	UIForgeCapturePrivate::FlushPendingCompilation();

	UClass* EffectiveClass = WidgetClass ? WidgetClass.Get() : UUIForgeShowcaseWidget::StaticClass();
	if (!IsValid(EffectiveClass)
		|| !EffectiveClass->IsChildOf(UUIForgeShowcaseWidget::StaticClass())
		|| EffectiveClass->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
	{
		return false;
	}

	TStrongObjectPtr<UUIForgeShowcaseWidget> Widget(CreateWidget<UUIForgeShowcaseWidget>(World, EffectiveClass));
	if (!IsValid(Widget.Get()))
	{
		return false;
	}

	UUIForgeThemeDataAsset* SafeTheme = IsValid(Theme) ? Theme : nullptr;
	Widget->PrimaryTheme = SafeTheme;
	Widget->AlternateTheme = SafeTheme;
	Widget->ThemeInfernoWave = SafeTheme;
	Widget->ThemeRoyalMythic = SafeTheme;

	TSharedRef<SWidget> SlateWidget = Widget->TakeWidget();
	Widget->SelectShowcaseTab(TabIndex);

	const FLinearColor StageClearColor(0.025f, 0.032f, 0.06f, 1.0f);
	TStrongObjectPtr<UTextureRenderTarget2D> RT(UKismetRenderingLibrary::CreateRenderTarget2D(World, Width, Height, RTF_RGBA8, StageClearColor, false, false));
	if (!IsValid(RT.Get()))
	{
		if (IsValid(Widget->Controller))
		{
			Widget->Controller->Unbind();
			Widget->Controller = nullptr;
		}
		Widget->RemoveFromParent();
		Widget->MarkAsGarbage();
		return false;
	}

	FWidgetRenderer* Renderer = new FWidgetRenderer(true, true);
	Renderer->SetIsPrepassNeeded(true);

	const FVector2D DrawSize(static_cast<float>(Width), static_cast<float>(Height));
	Renderer->DrawWidget(RT.Get(), SlateWidget, DrawSize, 0.016f);
	Renderer->DrawWidget(RT.Get(), SlateWidget, DrawSize, 0.016f);
	FlushRenderingCommands();

	BeginCleanup(Renderer);
	Renderer = nullptr;

	const bool bSaved = UIForgeCapturePrivate::SaveRenderTargetPixelsToPNG(RT.Get(), SafeOutputPath, Width, Height, true);

	UKismetRenderingLibrary::ReleaseRenderTarget2D(RT.Get());
	FlushRenderingCommands();
	RT->MarkAsGarbage();
	if (IsValid(Widget->Controller))
	{
		Widget->Controller->Unbind();
		Widget->Controller = nullptr;
	}
	Widget->RemoveFromParent();
	Widget->MarkAsGarbage();
	return bSaved;
}

bool UUIForgePreviewCaptureLibrary::CaptureTemplateWidgetToPNG(
	TSubclassOf<UUIForgeTemplateWidget> WidgetClass,
	UUIForgeThemeDataAsset* Theme,
	const FString& OutputPNGPath,
	int32 Width,
	int32 Height)
{
	if (!IsInGameThread())
	{
		UE_LOG(LogUIForgeStudioEditor, Error, TEXT("CaptureTemplateWidgetToPNG must be called on the Game Thread."));
		return false;
	}

	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return false;
	}

	if (!FSlateApplication::IsInitialized())
	{
		UE_LOG(LogUIForgeStudioEditor, Error, TEXT("CaptureTemplateWidgetToPNG: Slate application is not initialized."));
		return false;
	}

	FString SafeOutputPath;
	if (!UIForgeCapturePrivate::SanitizeOutputPNGPath(OutputPNGPath, SafeOutputPath))
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("CaptureTemplateWidgetToPNG: Unsafe output PNG path '%s'."), *OutputPNGPath);
		return false;
	}

	if (Width < 16 || Width > 2048 || Height < 16 || Height > 2048)
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("CaptureTemplateWidgetToPNG: Dimensions %dx%d out of 16..2048 range."), Width, Height);
		return false;
	}

	UWorld* World = UIForgeCapturePrivate::ResolveEditorOrGameWorld();
	if (!IsValid(World) || World->bIsTearingDown)
	{
		return false;
	}

	UIForgeCapturePrivate::FlushPendingCompilation();

	UClass* EffectiveClass = WidgetClass ? WidgetClass.Get() : UUIForgeTemplateWidget::StaticClass();
	if (!IsValid(EffectiveClass)
		|| !EffectiveClass->IsChildOf(UUIForgeTemplateWidget::StaticClass())
		|| EffectiveClass->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
	{
		return false;
	}

	TStrongObjectPtr<UUIForgeTemplateWidget> Widget(CreateWidget<UUIForgeTemplateWidget>(World, EffectiveClass));
	if (!IsValid(Widget.Get()))
	{
		return false;
	}

	UUIForgeThemeDataAsset* SafeTheme = IsValid(Theme) ? Theme : nullptr;
	Widget->DefaultTheme = SafeTheme;

	TSharedRef<SWidget> SlateWidget = Widget->TakeWidget();
	Widget->ApplyTemplateTheme(SafeTheme);
	if (IsValid(Widget->Controller))
	{
		Widget->Controller->Tick(0.016f);
	}

	TSharedRef<SWidget> ScaledWidget =
		SNew(SScaleBox)
		.Stretch(EStretch::ScaleToFit)
		[
			SNew(SBox)
			.WidthOverride(1600.0f)
			.HeightOverride(900.0f)
			[
				SlateWidget
			]
		];

	const FLinearColor StageClearColor(FColor(0x0A, 0x0E, 0x1A, 0xFF));
	TStrongObjectPtr<UTextureRenderTarget2D> RT(UKismetRenderingLibrary::CreateRenderTarget2D(World, Width, Height, RTF_RGBA8, StageClearColor, false, false));
	if (!IsValid(RT.Get()))
	{
		if (IsValid(Widget->Controller))
		{
			Widget->Controller->Unbind();
			Widget->Controller = nullptr;
		}
		Widget->RemoveFromParent();
		Widget->MarkAsGarbage();
		return false;
	}

	FWidgetRenderer* Renderer = new FWidgetRenderer(true, true);
	Renderer->SetIsPrepassNeeded(true);

	const FVector2D DrawSize(static_cast<float>(Width), static_cast<float>(Height));
	Renderer->DrawWidget(RT.Get(), ScaledWidget, DrawSize, 0.016f);
	Renderer->DrawWidget(RT.Get(), ScaledWidget, DrawSize, 0.016f);
	FlushRenderingCommands();

	BeginCleanup(Renderer);
	Renderer = nullptr;

	const bool bSaved = UIForgeCapturePrivate::SaveRenderTargetPixelsToPNG(RT.Get(), SafeOutputPath, Width, Height, true);

	UKismetRenderingLibrary::ReleaseRenderTarget2D(RT.Get());
	FlushRenderingCommands();
	RT->MarkAsGarbage();
	if (IsValid(Widget->Controller))
	{
		Widget->Controller->Unbind();
		Widget->Controller = nullptr;
	}
	Widget->RemoveFromParent();
	Widget->MarkAsGarbage();
	return bSaved;
}

bool UUIForgePreviewCaptureLibrary::CaptureUserWidgetToPNG(
	UUserWidget* Widget,
	const FString& OutputPNGPath,
	int32 Width,
	int32 Height)
{
	if (!IsInGameThread())
	{
		UE_LOG(LogUIForgeStudioEditor, Error, TEXT("CaptureUserWidgetToPNG must be called on the Game Thread."));
		return false;
	}

	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return false;
	}

	if (!FSlateApplication::IsInitialized())
	{
		UE_LOG(LogUIForgeStudioEditor, Error, TEXT("CaptureUserWidgetToPNG: Slate application is not initialized."));
		return false;
	}

	FString SafeOutputPath;
	if (!IsValid(Widget) || !UIForgeCapturePrivate::SanitizeOutputPNGPath(OutputPNGPath, SafeOutputPath))
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("CaptureUserWidgetToPNG: Invalid widget or unsafe output PNG path '%s'."), *OutputPNGPath);
		return false;
	}

	if (Width < 16 || Width > 2048 || Height < 16 || Height > 2048)
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("CaptureUserWidgetToPNG: Dimensions %dx%d out of 16..2048 range."), Width, Height);
		return false;
	}

	TStrongObjectPtr<UUserWidget> KeepWidgetAlive(Widget);

	UWorld* World = UIForgeCapturePrivate::ResolveEditorOrGameWorld();
	if (!IsValid(World) || World->bIsTearingDown)
	{
		return false;
	}

	UIForgeCapturePrivate::FlushPendingCompilation();

	if (!IsValid(KeepWidgetAlive.Get()) || IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return false;
	}

	TSharedRef<SWidget> SlateWidget = KeepWidgetAlive->TakeWidget();
	TSharedRef<SWidget> ScaledWidget =
		SNew(SScaleBox)
		.Stretch(EStretch::ScaleToFit)
		[
			SNew(SBox)
			.WidthOverride(1600.0f)
			.HeightOverride(900.0f)
			[
				SlateWidget
			]
		];

	const FLinearColor StageClearColor(FColor(0x0A, 0x0E, 0x1A, 0xFF));
	TStrongObjectPtr<UTextureRenderTarget2D> RT(UKismetRenderingLibrary::CreateRenderTarget2D(World, Width, Height, RTF_RGBA8, StageClearColor, false, false));
	if (!IsValid(RT.Get()))
	{
		return false;
	}

	FWidgetRenderer* Renderer = new FWidgetRenderer(true, true);
	Renderer->SetIsPrepassNeeded(true);

	const FVector2D DrawSize(static_cast<float>(Width), static_cast<float>(Height));
	Renderer->DrawWidget(RT.Get(), ScaledWidget, DrawSize, 0.016f);
	Renderer->DrawWidget(RT.Get(), ScaledWidget, DrawSize, 0.016f);
	FlushRenderingCommands();

	BeginCleanup(Renderer);
	Renderer = nullptr;

	const bool bSaved = UIForgeCapturePrivate::SaveRenderTargetPixelsToPNG(RT.Get(), SafeOutputPath, Width, Height, true);

	UKismetRenderingLibrary::ReleaseRenderTarget2D(RT.Get());
	FlushRenderingCommands();
	RT->MarkAsGarbage();
	return bSaved;
}

bool UUIForgePreviewCaptureLibrary::ConfigureMaterialComment(
	UMaterialExpressionComment* Comment,
	const FString& Text,
	int32 SizeX,
	int32 SizeY,
	int32 FontSize,
	FLinearColor CommentColor)
{
	if (!IsInGameThread())
	{
		UE_LOG(LogUIForgeStudioEditor, Error, TEXT("ConfigureMaterialComment must be called on the Game Thread."));
		return false;
	}

	if (!IsValid(Comment))
	{
		return false;
	}

	Comment->Modify();
	Comment->Text = Text;
	Comment->SizeX = FMath::Clamp(SizeX, 64, 4096);
	Comment->SizeY = FMath::Clamp(SizeY, 64, 4096);
	Comment->FontSize = FMath::Clamp(FontSize, 8, 72);
	Comment->CommentColor = UIForgeCapturePrivate::SanitizeLinearColor(CommentColor, FLinearColor(0.10f, 0.35f, 0.65f, 1.0f));
	Comment->bCommentBubbleVisible_InDetailsPanel = true;
	Comment->bColorCommentBubble = true;
	return true;
}

void UUIForgePreviewCaptureLibrary::ClearMaterialGraphCompletely(UMaterial* Material)
{
	if (!IsInGameThread())
	{
		UE_LOG(LogUIForgeStudioEditor, Error, TEXT("ClearMaterialGraphCompletely must be called on the Game Thread."));
		return;
	}

	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return;
	}

	if (!IsValid(Material))
	{
		return;
	}

	Material->Modify();

#if WITH_EDITORONLY_DATA
	if (UMaterialEditorOnlyData* EdData = Material->GetEditorOnlyData())
	{
		EdData->EmissiveColor.Expression = nullptr;
		EdData->Opacity.Expression = nullptr;
		EdData->OpacityMask.Expression = nullptr;
		EdData->BaseColor.Expression = nullptr;
	}
#endif

	Material->GetExpressionCollection().Empty();
	UIForgeCapturePrivate::DetachAndGarbageCollectMaterialSubobjects(Material);

#if WITH_EDITORONLY_DATA
	if (IsValid(Material->MaterialGraph))
	{
		Material->MaterialGraph->RebuildGraph();
	}
#endif
}

void UUIForgePreviewCaptureLibrary::ClearMaterialFunctionCompletely(UMaterialFunction* MaterialFunction)
{
	if (!IsInGameThread())
	{
		UE_LOG(LogUIForgeStudioEditor, Error, TEXT("ClearMaterialFunctionCompletely must be called on the Game Thread."));
		return;
	}

	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return;
	}

	if (!IsValid(MaterialFunction))
	{
		return;
	}

	MaterialFunction->Modify();
	MaterialFunction->GetExpressionCollection().Empty();
	UIForgeCapturePrivate::DetachAndGarbageCollectMaterialSubobjects(MaterialFunction);

#if WITH_EDITORONLY_DATA
	if (IsValid(MaterialFunction->MaterialGraph))
	{
		MaterialFunction->MaterialGraph->RebuildGraph();
	}
#endif

	MaterialFunction->UpdateDependentFunctionCandidates();
}

int32 UUIForgePreviewCaptureLibrary::PopulateWidgetBlueprintFromTheme(
	UWidgetBlueprint* WidgetBP,
	UUIForgeThemeDataAsset* Theme,
	FVector2D BaseOrigin,
	bool bBakeOffsetToSlot)
{
	if (!IsInGameThread())
	{
		UE_LOG(LogUIForgeStudioEditor, Error, TEXT("PopulateWidgetBlueprintFromTheme must be called on the Game Thread."));
		return 0;
	}

	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return 0;
	}

	if (!IsValid(WidgetBP) || !IsValid(Theme) || !IsValid(WidgetBP->WidgetTree))
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("PopulateWidgetBlueprintFromTheme: Invalid WidgetBP, Theme, or WidgetTree."));
		return 0;
	}

	UWidgetTree* Tree = WidgetBP->WidgetTree;
	const FVector2D SafeBaseOrigin(
		FMath::IsFinite(BaseOrigin.X) ? BaseOrigin.X : 0.0f,
		FMath::IsFinite(BaseOrigin.Y) ? BaseOrigin.Y : 0.0f);

	if (!FUIForgeWidgetTreeHelper::IsMutableGamePackage(WidgetBP) || !FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("PopulateWidgetBlueprintFromTheme: Refusing to mutate non-/Game/ asset ('%s' / '%s')."), *WidgetBP->GetPathName(), *Theme->GetPathName());
		return 0;
	}

	FScopedTransaction Tx(NSLOCTEXT("UIForgePreviewCaptureLibrary", "PopulateFromThemeTx", "UI Forge: Populate Widget Blueprint From Theme"));
	WidgetBP->Modify();
	Tree->Modify();
	Theme->Modify();

	UCanvasPanel* RootCanvas = UIForgeCapturePrivate::FindOrCreateRootCanvas(Tree);
	if (!IsValid(RootCanvas))
	{
		Tx.Cancel();
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("PopulateWidgetBlueprintFromTheme: No UCanvasPanel found in '%s'."), *WidgetBP->GetName());
		return 0;
	}

	int32 SpawnedCount = 0;
	int32 SkippedExisting = 0;
	int32 BakedOffsetCount = 0;
	bool bThemeModified = false;

	for (FUIForgeElementGroup& Group : Theme->ScreenGroups)
	{
		for (TPair<FName, FUIForgeElementStyle>& Pair : Group.Elements)
		{
			const FName ElemName = Pair.Key;
			FUIForgeElementStyle& Style = Pair.Value;

			if (ElemName.IsNone())
			{
				continue;
			}

			if (IsValid(Tree->FindWidget(ElemName)))
			{
				++SkippedExisting;
				continue;
			}

			if (StaticFindObjectFast(UObject::StaticClass(), Tree, ElemName) != nullptr)
			{
				UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("PopulateWidgetBlueprintFromTheme: Skipping '%s' due to existing non-widget subobject collision."), *ElemName.ToString());
				continue;
			}

			const UIForgeCapturePrivate::EUIForgeSpawnWidgetKind Kind = UIForgeCapturePrivate::ClassifyThemeElementKind(Group.GroupName, ElemName, Style);
			const FLinearColor SafeTint = UIForgeCapturePrivate::SanitizeLinearColor(Style.TintColor, FLinearColor::White);
			const FVector2D SafeOffset(
				FMath::IsFinite(Style.PositionOffset.X) ? FMath::Clamp(Style.PositionOffset.X, -4000.0f, 4000.0f) : 0.0f,
				FMath::IsFinite(Style.PositionOffset.Y) ? FMath::Clamp(Style.PositionOffset.Y, -4000.0f, 4000.0f) : 0.0f);
			const FVector2D SafeSizeOverride(
				FMath::IsFinite(Style.SizeOverride.X) ? FMath::Clamp(Style.SizeOverride.X, 0.0f, 4096.0f) : 0.0f,
				FMath::IsFinite(Style.SizeOverride.Y) ? FMath::Clamp(Style.SizeOverride.Y, 0.0f, 4096.0f) : 0.0f);
			const FVector2D DefaultSize = UIForgeCapturePrivate::GetDefaultWidgetSize(Kind);
			const FVector2D EffectiveSize(
				SafeSizeOverride.X > KINDA_SMALL_NUMBER ? SafeSizeOverride.X : DefaultSize.X,
				SafeSizeOverride.Y > KINDA_SMALL_NUMBER ? SafeSizeOverride.Y : DefaultSize.Y);
			const FMargin SliceMargin = Style.bUseGlobalSliceMargin ? Theme->Default9SliceMargin : Style.SliceMargin;
			auto ApplySpriteNineSlice = [&Style, &SliceMargin](FSlateBrush& Brush, UTexture2D* SpriteTex)
			{
				if (Style.bUse9Slice && Style.bUsePixelSliceMargin && IsValid(SpriteTex))
				{
					UUIForgeController::ApplyNineSlicePixels(
						Brush,
						SpriteTex,
						Style.SliceMarginPx.Left,
						Style.SliceMarginPx.Top,
						Style.SliceMarginPx.Right,
						Style.SliceMarginPx.Bottom);
				}
				else if (Style.bUse9Slice)
				{
					Brush.DrawAs = ESlateBrushDrawType::Box;
					Brush.Margin = SliceMargin;
				}
				else
				{
					Brush.DrawAs = ESlateBrushDrawType::Image;
					Brush.Margin = FMargin(0.0f);
				}
			};

			UWidget* SpawnedWidget = nullptr;

			switch (Kind)
			{
			case UIForgeCapturePrivate::EUIForgeSpawnWidgetKind::Panel:
			{
				UBorder* Panel = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), ElemName);
				if (IsValid(Panel))
				{
					if (IsValid(Style.IdleSprite))
					{
						FSlateBrush Brush;
						Brush.SetResourceObject(Style.IdleSprite);
						Brush.SetImageSize(FVector2D(static_cast<float>(Style.IdleSprite->GetSizeX()), static_cast<float>(Style.IdleSprite->GetSizeY())));
						ApplySpriteNineSlice(Brush, Style.IdleSprite);
						Brush.TintColor = FSlateColor(FLinearColor::White);
						Panel->SetBrush(Brush);
					}
					else if (UUIForgeThemeDataAsset::IsValidUIMaterial(Style.IdleMaterial))
					{
						Panel->SetBrushFromMaterial(Style.IdleMaterial);
					}
					else
					{
						FSlateBrush Brush;
						Brush.DrawAs = ESlateBrushDrawType::Box;
						Panel->SetBrush(Brush);
					}
					Panel->SetBrushColor(SafeTint);
					SpawnedWidget = Panel;
				}
				break;
			}
			case UIForgeCapturePrivate::EUIForgeSpawnWidgetKind::Button:
			{
				// Keep UButton empty so separate label widgets (e.g. Txt_Action) stay independently editable.
				UButton* Btn = Tree->ConstructWidget<UButton>(UButton::StaticClass(), ElemName);
				if (IsValid(Btn))
				{
					if (IsValid(Style.IdleSprite))
					{
						FSlateBrush Brush;
						Brush.SetResourceObject(Style.IdleSprite);
						Brush.SetImageSize(FVector2D(static_cast<float>(Style.IdleSprite->GetSizeX()), static_cast<float>(Style.IdleSprite->GetSizeY())));
						ApplySpriteNineSlice(Brush, Style.IdleSprite);
						Brush.TintColor = FSlateColor(SafeTint);

						FButtonStyle ButtonStyle = Btn->GetStyle();
						ButtonStyle.Normal = Brush;
						ButtonStyle.Hovered = Brush;
						ButtonStyle.Pressed = Brush;
						Btn->SetStyle(ButtonStyle);
					}
					else if (UUIForgeThemeDataAsset::IsValidUIMaterial(Style.IdleMaterial))
					{
						FSlateBrush Brush;
						Brush.SetResourceObject(Style.IdleMaterial);
						Brush.SetImageSize(EffectiveSize);
						Brush.DrawAs = ESlateBrushDrawType::Image;
						Brush.TintColor = FSlateColor(SafeTint);

						FButtonStyle ButtonStyle = Btn->GetStyle();
						ButtonStyle.Normal = Brush;
						ButtonStyle.Hovered = Brush;
						ButtonStyle.Pressed = Brush;
						Btn->SetStyle(ButtonStyle);
					}
					else
					{
						Btn->SetBackgroundColor(SafeTint);
					}
					SpawnedWidget = Btn;
				}
				break;
			}
			case UIForgeCapturePrivate::EUIForgeSpawnWidgetKind::ProgressBar:
			{
				UProgressBar* Bar = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), ElemName);
				if (IsValid(Bar))
				{
					Bar->SetPercent(0.75f);
					Bar->SetFillColorAndOpacity(SafeTint);
					if (IsValid(Style.IdleSprite))
					{
						FProgressBarStyle BarStyle = Bar->GetWidgetStyle();
						BarStyle.FillImage.SetResourceObject(Style.IdleSprite);
						BarStyle.FillImage.SetImageSize(FVector2D(static_cast<float>(Style.IdleSprite->GetSizeX()), static_cast<float>(Style.IdleSprite->GetSizeY())));
						ApplySpriteNineSlice(BarStyle.FillImage, Style.IdleSprite);
						Bar->SetWidgetStyle(BarStyle);
					}
					else if (UUIForgeThemeDataAsset::IsValidUIMaterial(Style.IdleMaterial))
					{
						FProgressBarStyle BarStyle = Bar->GetWidgetStyle();
						BarStyle.FillImage.SetResourceObject(Style.IdleMaterial);
						BarStyle.FillImage.SetImageSize(EffectiveSize);
						BarStyle.FillImage.DrawAs = ESlateBrushDrawType::Image;
						Bar->SetWidgetStyle(BarStyle);
					}
					SpawnedWidget = Bar;
				}
				break;
			}
			case UIForgeCapturePrivate::EUIForgeSpawnWidgetKind::Image:
			{
				UImage* Img = Tree->ConstructWidget<UImage>(UImage::StaticClass(), ElemName);
				if (IsValid(Img))
				{
					if (IsValid(Style.IdleSprite))
					{
						Img->SetBrushFromTexture(Style.IdleSprite, false);
						FSlateBrush Brush = Img->GetBrush();
						Brush.SetImageSize(FVector2D(static_cast<float>(Style.IdleSprite->GetSizeX()), static_cast<float>(Style.IdleSprite->GetSizeY())));
						ApplySpriteNineSlice(Brush, Style.IdleSprite);
						Img->SetBrush(Brush);
					}
					else if (UUIForgeThemeDataAsset::IsValidUIMaterial(Style.IdleMaterial))
					{
						Img->SetBrushFromMaterial(Style.IdleMaterial);
					}
					Img->SetColorAndOpacity(SafeTint);
					SpawnedWidget = Img;
				}
				break;
			}
			case UIForgeCapturePrivate::EUIForgeSpawnWidgetKind::Text:
			{
				UTextBlock* Txt = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), ElemName);
				if (IsValid(Txt))
				{
					Txt->SetText(Style.bOverrideText ? Style.TextOverride : FText::FromName(ElemName));
					const FLinearColor SafeTextColor = Style.bOverrideTextColor
						? UIForgeCapturePrivate::SanitizeLinearColor(Style.TextColor, FLinearColor::White)
						: FLinearColor::White;
					Txt->SetColorAndOpacity(FSlateColor(SafeTextColor));

					FSlateFontInfo FontInfo = Txt->GetFont();
					if (Style.bOverrideFontSize)
					{
						FontInfo.Size = static_cast<float>(FMath::Clamp(Style.FontSize, 6, 140));
					}
					if (Style.bOverrideTextOutline)
					{
						FontInfo.OutlineSettings.OutlineSize = FMath::Clamp(Style.OutlineSize, 0, 12);
						FontInfo.OutlineSettings.OutlineColor = UIForgeCapturePrivate::SanitizeLinearColor(Style.OutlineColor, FLinearColor(0.01f, 0.015f, 0.03f, 0.96f));
					}
					Txt->SetFont(FontInfo);

					if (Style.bOverrideJustification)
					{
						Txt->SetJustification(Style.TextJustification);
					}
					Txt->SetAutoWrapText(Style.bAutoWrapText);
					SpawnedWidget = Txt;
				}
				break;
			}
			}

			if (!IsValid(SpawnedWidget))
			{
				continue;
			}

			SpawnedWidget->SetVisibility(Style.bVisible ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			if (Style.bAllowOverhang)
			{
				SpawnedWidget->SetClipping(EWidgetClipping::Inherit);
			}

			const bool bIsStretchFill = Style.bOverrideAnchor && Style.AnchorPreset == EUIForgeAnchorPreset::StretchFill;
			if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(SpawnedWidget))
			{
				FAnchors Anchors(0.0f, 0.0f, 0.0f, 0.0f);
				FVector2D Alignment = FVector2D::ZeroVector;
				if (Style.bOverrideAnchor)
				{
					UIForgeCapturePrivate::ResolveCanvasAnchorPreset(Style.AnchorPreset, Anchors, Alignment);
				}
				CanvasSlot->SetAnchors(Anchors);
				CanvasSlot->SetAlignment(Alignment);

				if (bIsStretchFill)
				{
					CanvasSlot->SetOffsets(FMargin(SafeOffset.X, SafeOffset.Y, -SafeOffset.X, -SafeOffset.Y));
				}
				else
				{
					CanvasSlot->SetPosition(SafeBaseOrigin + SafeOffset);
					const bool bTextAutoSize = (Kind == UIForgeCapturePrivate::EUIForgeSpawnWidgetKind::Text)
						&& SafeSizeOverride.X <= KINDA_SMALL_NUMBER
						&& SafeSizeOverride.Y <= KINDA_SMALL_NUMBER;
					if (bTextAutoSize)
					{
						CanvasSlot->SetAutoSize(true);
					}
					else
					{
						CanvasSlot->SetAutoSize(false);
						CanvasSlot->SetSize(EffectiveSize);
					}
				}

				CanvasSlot->SetZOrder(FMath::Clamp(Style.ZOrder, -100, 1000));
			}

			// Bake PositionOffset into slot and zero it on the theme so UUIForgeController never double-offsets.
			// (StretchFill uses SafeOffset directly as margins in UUIForgeController, so preserve it there.)
			if (bBakeOffsetToSlot && !bIsStretchFill && !Style.PositionOffset.IsNearlyZero())
			{
				Style.PositionOffset = FVector2D::ZeroVector;
				bThemeModified = true;
				++BakedOffsetCount;
			}

			++SpawnedCount;
		}
	}

	if (SpawnedCount == 0)
	{
		Tx.Cancel();
		UE_LOG(LogUIForgeStudioEditor, Log, TEXT("PopulateWidgetBlueprintFromTheme: '%s' already contains all theme elements (skipped %d)."), *WidgetBP->GetName(), SkippedExisting);
		return 0;
	}

	if (bThemeModified)
	{
		Theme->MarkPackageDirty();
		Theme->OnThemeChanged.Broadcast(Theme);
	}

	UIForgeCapturePrivate::SyncMissingWidgetGuids(WidgetBP);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WidgetBP);
	FKismetEditorUtilities::CompileBlueprint(WidgetBP);
	WidgetBP->MarkPackageDirty();

	UE_LOG(LogUIForgeStudioEditor, Log, TEXT("PopulateWidgetBlueprintFromTheme: Spawned %d widget(s) in '%s' from '%s' (skipped %d existing, baked %d offset(s))."),
		SpawnedCount, *WidgetBP->GetName(), *Theme->GetName(), SkippedExisting, BakedOffsetCount);
	return SpawnedCount;
}

bool UUIForgePreviewCaptureLibrary::ResetWidgetBlueprintCanvas(UWidgetBlueprint* WidgetBP, bool bAllowPluginContent)
{
	if (!IsInGameThread() || IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return false;
	}
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree))
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("ResetWidgetBlueprintCanvas: Invalid WidgetBlueprint or WidgetTree."));
		return false;
	}
	if (!UIForgeCapturePrivate::IsMutableAuthoringPackage(WidgetBP, bAllowPluginContent))
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("ResetWidgetBlueprintCanvas: Refusing to mutate package '%s'."), *WidgetBP->GetPathName());
		return false;
	}

	FScopedTransaction Tx(NSLOCTEXT("UIForgePreviewCaptureLibrary", "ResetCanvasTx", "UI Forge: Reset Widget Blueprint Canvas"));
	WidgetBP->Modify();
	UWidgetTree* Tree = WidgetBP->WidgetTree;
	Tree->Modify();

	TArray<UWidget*> OldWidgets;
	Tree->GetAllWidgets(OldWidgets);

	// Construct the replacement root BEFORE tearing down old widgets so a construction failure leaves the tree intact.
	const FName UniqueRootName = MakeUniqueObjectName(Tree, UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	UCanvasPanel* RootCanvas = Tree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), UniqueRootName);
	if (!IsValid(RootCanvas))
	{
		Tx.Cancel();
		return false;
	}

	Tree->RootWidget = nullptr;
	for (UWidget* OldW : OldWidgets)
	{
		if (IsValid(OldW) && OldW != RootCanvas)
		{
			OldW->Modify();
			const FName OldName = OldW->GetFName();
			Tree->RemoveWidget(OldW);
			FUIForgeWidgetTreeHelper::NotifyWidgetRemoved(WidgetBP, OldName);
			// Rename inside the same outer (transactional) so exact names can be reused cleanly while preserving Ctrl+Z Undo.
			OldW->Rename(*MakeUniqueObjectName(Tree, OldW->GetClass(), TEXT("UIF_Removed")).ToString(), Tree, REN_DontCreateRedirectors);
		}
	}

	// Ensure the fresh root owns the canonical "RootCanvas" name once old widgets are renamed away.
	if (RootCanvas->GetFName() != FName(TEXT("RootCanvas")))
	{
		RootCanvas->Rename(TEXT("RootCanvas"), Tree, REN_DontCreateRedirectors);
	}
	Tree->RootWidget = RootCanvas;

	FUIForgeWidgetTreeHelper::SyncMissingWidgetGuids(WidgetBP);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WidgetBP);
	WidgetBP->MarkPackageDirty();
	return true;
}

UWidget* UUIForgePreviewCaptureLibrary::AddCanvasWidgetToBlueprint(
	UWidgetBlueprint* WidgetBP,
	FName WidgetName,
	const FString& Kind,
	FVector2D Position,
	FVector2D Size,
	int32 ZOrder,
	FLinearColor Color,
	const FString& TextValue,
	int32 FontSize,
	float NumericValue,
	bool bFlag,
	float CornerRadius,
	bool bAllowPluginContent)
{
	if (!IsInGameThread() || IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return nullptr;
	}
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree) || WidgetName.IsNone())
	{
		return nullptr;
	}
	if (!UIForgeCapturePrivate::IsMutableAuthoringPackage(WidgetBP, bAllowPluginContent))
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("AddCanvasWidgetToBlueprint: Refusing to mutate package '%s'."), *WidgetBP->GetPathName());
		return nullptr;
	}
	if (!FUIForgeWidgetTreeHelper::IsValidBlueprintWidgetName(WidgetName.ToString()))
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("AddCanvasWidgetToBlueprint: Invalid widget name '%s'."), *WidgetName.ToString());
		return nullptr;
	}

	const FString CleanKind = Kind.TrimStartAndEnd().ToLower();
	const bool bKnownKind = (CleanKind == TEXT("image") || CleanKind == TEXT("border") || CleanKind == TEXT("panel")
		|| CleanKind == TEXT("button") || CleanKind == TEXT("text") || CleanKind == TEXT("bar") || CleanKind == TEXT("progressbar")
		|| CleanKind == TEXT("slider") || CleanKind == TEXT("checkbox") || CleanKind == TEXT("textinput") || CleanKind == TEXT("editabletextbox"));
	if (!bKnownKind)
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("AddCanvasWidgetToBlueprint: Unknown kind '%s'."), *Kind);
		return nullptr;
	}

	UWidgetTree* Tree = WidgetBP->WidgetTree;
	if (IsValid(Tree->FindWidget(WidgetName)) || StaticFindObjectFast(UObject::StaticClass(), Tree, WidgetName) != nullptr)
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("AddCanvasWidgetToBlueprint: Name '%s' already exists in '%s'."), *WidgetName.ToString(), *WidgetBP->GetName());
		return nullptr;
	}

	const FLinearColor SafeColor = UIForgeCapturePrivate::SanitizeLinearColor(Color, FLinearColor::White);
	const FVector2D SafePos(
		FMath::IsFinite(Position.X) ? FMath::Clamp(Position.X, -8000.0f, 8000.0f) : 0.0f,
		FMath::IsFinite(Position.Y) ? FMath::Clamp(Position.Y, -8000.0f, 8000.0f) : 0.0f);
	const FVector2D SafeSize(
		FMath::IsFinite(Size.X) ? FMath::Clamp(Size.X, 1.0f, 4096.0f) : 100.0f,
		FMath::IsFinite(Size.Y) ? FMath::Clamp(Size.Y, 1.0f, 4096.0f) : 40.0f);
	const float SafeNumeric = FMath::IsFinite(NumericValue) ? NumericValue : 0.0f;
	const float SafeCorner = FMath::IsFinite(CornerRadius) ? FMath::Clamp(CornerRadius, 0.0f, 512.0f) : 0.0f;

	FScopedTransaction Tx(NSLOCTEXT("UIForgePreviewCaptureLibrary", "AddCanvasWidgetTx", "UI Forge: Add Canvas Widget"));
	WidgetBP->Modify();
	Tree->Modify();

	UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(Tree->RootWidget);
	if (!IsValid(RootCanvas))
	{
		RootCanvas = UIForgeCapturePrivate::FindOrCreateRootCanvas(Tree);
	}
	if (!IsValid(RootCanvas))
	{
		Tx.Cancel();
		return nullptr;
	}
	RootCanvas->Modify();

	UWidget* NewWidget = nullptr;

	if (CleanKind == TEXT("image"))
	{
		NewWidget = Tree->ConstructWidget<UImage>(UImage::StaticClass(), WidgetName);
	}
	else if (CleanKind == TEXT("border") || CleanKind == TEXT("panel"))
	{
		UBorder* Bdr = Tree->ConstructWidget<UBorder>(UBorder::StaticClass(), WidgetName);
		if (IsValid(Bdr))
		{
			FSlateBrush Brush;
			if (SafeCorner > 0.0f)
			{
				Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
				Brush.OutlineSettings.CornerRadii = FVector4(SafeCorner, SafeCorner, SafeCorner, SafeCorner);
				Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
				Brush.OutlineSettings.Width = 0.0f;
			}
			else
			{
				Brush.DrawAs = ESlateBrushDrawType::Box;
			}
			Brush.TintColor = FSlateColor(SafeColor);
			Bdr->SetBrush(Brush);
			Bdr->SetBrushColor(FLinearColor::White);
			NewWidget = Bdr;
		}
	}
	else if (CleanKind == TEXT("button"))
	{
		NewWidget = Tree->ConstructWidget<UButton>(UButton::StaticClass(), WidgetName);
	}
	else if (CleanKind == TEXT("text"))
	{
		UTextBlock* TB = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), WidgetName);
		if (IsValid(TB))
		{
			TB->SetText(FText::FromString(TextValue));
			FSlateFontInfo FontInfo = TB->GetFont();
			FontInfo.Size = static_cast<float>(FMath::Clamp(FontSize, 6, 140));
			FontInfo.TypefaceFontName = bFlag ? FName(TEXT("Regular")) : FName(TEXT("Bold"));
			FontInfo.OutlineSettings.OutlineSize = (FontSize >= 24) ? 2 : 1;
			FontInfo.OutlineSettings.OutlineColor = FLinearColor(0.015f, 0.02f, 0.035f, 0.96f);
			TB->SetFont(FontInfo);
			TB->SetColorAndOpacity(FSlateColor(SafeColor));
			TB->SetShadowOffset(FVector2D(0.0f, 2.0f));
			TB->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.85f));
			const int32 JustInt = FMath::Clamp(FMath::RoundToInt(SafeNumeric), 0, 2);
			const ETextJustify::Type Just = (JustInt == 1) ? ETextJustify::Center : ((JustInt == 2) ? ETextJustify::Right : ETextJustify::Left);
			TB->SetJustification(Just);
			TB->SetAutoWrapText(SafeCorner > 0.5f);
			NewWidget = TB;
		}
	}
	else if (CleanKind == TEXT("bar") || CleanKind == TEXT("progressbar"))
	{
		UProgressBar* PB = Tree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), WidgetName);
		if (IsValid(PB))
		{
			FProgressBarStyle BarStyle = PB->GetWidgetStyle();
			FSlateBrush DarkBg;
			DarkBg.DrawAs = ESlateBrushDrawType::Box;
			DarkBg.TintColor = FSlateColor(FLinearColor(0.03f, 0.038f, 0.062f, 0.96f));
			BarStyle.SetBackgroundImage(DarkBg);
			PB->SetWidgetStyle(BarStyle);
			PB->SetPercent(FMath::Clamp(SafeNumeric, 0.0f, 1.0f));
			NewWidget = PB;
		}
	}
	else if (CleanKind == TEXT("slider"))
	{
		USlider* Sld = Tree->ConstructWidget<USlider>(USlider::StaticClass(), WidgetName);
		if (IsValid(Sld))
		{
			Sld->SetMinValue(0.0f);
			Sld->SetMaxValue(1.0f);
			Sld->SetValue(FMath::Clamp(SafeNumeric, 0.0f, 1.0f));
			NewWidget = Sld;
		}
	}
	else if (CleanKind == TEXT("checkbox"))
	{
		UCheckBox* CB = Tree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass(), WidgetName);
		if (IsValid(CB))
		{
			CB->SetIsChecked(bFlag);
			NewWidget = CB;
		}
	}
	else if (CleanKind == TEXT("textinput") || CleanKind == TEXT("editabletextbox"))
	{
		UEditableTextBox* Inp = Tree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), WidgetName);
		if (IsValid(Inp))
		{
			Inp->SetText(FText::FromString(TextValue));
			Inp->SetHintText(FText::FromString(TEXT("Enter text...")));
			NewWidget = Inp;
		}
	}

	if (!IsValid(NewWidget))
	{
		Tx.Cancel();
		return nullptr;
	}

	if (UCanvasPanelSlot* CanvasSlot = RootCanvas->AddChildToCanvas(NewWidget))
	{
		CanvasSlot->SetAnchors(FAnchors(0.0f, 0.0f, 0.0f, 0.0f));
		CanvasSlot->SetAlignment(FVector2D(0.0f, 0.0f));
		CanvasSlot->SetPosition(SafePos);
		CanvasSlot->SetSize(SafeSize);
		CanvasSlot->SetZOrder(ZOrder);
		CanvasSlot->SetAutoSize(false);
	}

	FUIForgeWidgetTreeHelper::SyncMissingWidgetGuids(WidgetBP);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WidgetBP);
	WidgetBP->MarkPackageDirty();
	return NewWidget;
}

bool UUIForgePreviewCaptureLibrary::CaptureWidgetBlueprintWithThemeToPNG(
	UWidgetBlueprint* WidgetBP,
	UUIForgeThemeDataAsset* Theme,
	const FString& OutputPNGPath,
	int32 Width,
	int32 Height)
{
	if (!IsInGameThread() || IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized())
	{
		return false;
	}

	if (Width < 16 || Width > 2048 || Height < 16 || Height > 2048)
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("CaptureWidgetBlueprintWithThemeToPNG: Dimensions %dx%d out of 16..2048 range."), Width, Height);
		return false;
	}

	FString SafeOutputPath;
	if (!IsValid(WidgetBP) || !UIForgeCapturePrivate::SanitizeOutputPNGPath(OutputPNGPath, SafeOutputPath))
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("CaptureWidgetBlueprintWithThemeToPNG: Invalid WidgetBP or unsafe PNG path '%s'."), *OutputPNGPath);
		return false;
	}

	UClass* GenClass = WidgetBP->GeneratedClass.Get();
	if (!IsValid(GenClass) || !GenClass->IsChildOf(UUserWidget::StaticClass())
		|| GenClass->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists))
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("CaptureWidgetBlueprintWithThemeToPNG: '%s' has no valid concrete UUserWidget GeneratedClass."), *WidgetBP->GetName());
		return false;
	}

	UWorld* World = UIForgeCapturePrivate::ResolveEditorOrGameWorld();
	if (!IsValid(World) || World->bIsTearingDown)
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("CaptureWidgetBlueprintWithThemeToPNG: No valid editor/game world."));
		return false;
	}

	// Flush async texture & shader compilation BEFORE CreateWidget/ApplyUIForgeTheme so 9-slices and FontMaterials render complete on Capture #1.
	UIForgeCapturePrivate::FlushPendingCompilation();

	TStrongObjectPtr<UUserWidget> Widget(CreateWidget<UUserWidget>(World, GenClass));
	if (!Widget.IsValid())
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("CaptureWidgetBlueprintWithThemeToPNG: CreateWidget failed for '%s'."), *WidgetBP->GetName());
		return false;
	}

	// Realize Slate widget before ticking so GetCachedGeometry() is valid if needed.
	Widget->TakeWidget();

	TStrongObjectPtr<UUIForgeController> Ctrl;
	if (IsValid(Theme))
	{
		Ctrl.Reset(UUIForgeBlueprintLibrary::ApplyUIForgeTheme(Widget.Get(), Theme, true));
		if (Ctrl.IsValid())
		{
			Ctrl->Tick(0.25f);
		}
	}

	// Flush again AFTER ApplyUIForgeTheme assigns FontMaterial/MD_UI overlay shaders so Capture #1 never renders black fallback shaders.
	UIForgeCapturePrivate::FlushPendingCompilation();

	const bool bOk = CaptureUserWidgetToPNG(Widget.Get(), SafeOutputPath, Width, Height);

	if (Ctrl.IsValid())
	{
		Ctrl->Unbind();
		Ctrl.Reset();
	}
	Widget->MarkAsGarbage();
	return bOk;
}
