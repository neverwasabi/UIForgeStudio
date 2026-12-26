// Open-source under the MIT License. See LICENSE.

#include "UIForgeMCPEditorSubsystem.h"
#include "AssetRegistry/ARFilter.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Texture2D.h"
#include "HttpPath.h"
#include "HttpServerModule.h"
#include "HttpServerRequest.h"
#include "HttpServerResponse.h"
#include "IHttpRouter.h"
#include "IPAddress.h"
#include "MaterialTypes.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Char.h"
#include "Misc/DateTime.h"
#include "Misc/PackageName.h"
#include "ScopedTransaction.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Sound/SoundBase.h"
#include "UIForgeEditorSettings.h"
#include "UIForgeStudioEditorModule.h"
#include "UIForgeStudioHelpers.h"
#include "UIForgeThemeDataAsset.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "WidgetBlueprint.h"

namespace UIForgeMCPPrivate
{
	constexpr int32 MaxJsonBodyBytes = 1024 * 1024; // 1 MiB cap
	constexpr int32 MaxBatchOps = 256;
	constexpr int32 MaxFXLayersPerElement = 16;
	constexpr int32 MaxRequestLogs = 100;

	float SanitizeFiniteClamp(double Value, float Fallback, float MinVal, float MaxVal)
	{
		const float FloatVal = static_cast<float>(Value);
		if (!FMath::IsFinite(FloatVal))
		{
			return FMath::Clamp(Fallback, MinVal, MaxVal);
		}
		return FMath::Clamp(FloatVal, MinVal, MaxVal);
	}

	bool IsValidIdentifierName(const FString& NameStr)
	{
		if (NameStr.IsEmpty() || NameStr.Len() > 128)
		{
			return false;
		}

		for (const TCHAR Ch : NameStr)
		{
			const bool bAllowed = FChar::IsAlnum(Ch) || Ch == TEXT('_') || Ch == TEXT('-') || Ch == TEXT(' ');
			if (!bAllowed)
			{
				return false;
			}
		}

		return !FName(*NameStr).IsNone();
	}

	FString FindHeaderValueCaseInsensitive(const TMap<FString, TArray<FString>>& Headers, const FString& TargetName)
	{
		for (const TPair<FString, TArray<FString>>& Pair : Headers)
		{
			if (Pair.Key.Equals(TargetName, ESearchCase::IgnoreCase) && Pair.Value.Num() > 0)
			{
				return Pair.Value[0];
			}
		}
		return FString();
	}

	bool IsAllowedLoopbackHostHeader(const FString& HostHeader)
	{
		if (HostHeader.IsEmpty())
		{
			return true;
		}

		const FString Trimmed = HostHeader.TrimStartAndEnd();
		if (Trimmed.StartsWith(TEXT("[::1]")))
		{
			const FString Rest = Trimmed.Mid(5);
			return Rest.IsEmpty() || Rest.StartsWith(TEXT(":"));
		}

		FString HostOnly = Trimmed;
		int32 ColonIdx = INDEX_NONE;
		if (Trimmed.FindChar(TEXT(':'), ColonIdx))
		{
			HostOnly = Trimmed.Left(ColonIdx);
		}

		return HostOnly.Equals(TEXT("127.0.0.1"), ESearchCase::IgnoreCase)
			|| HostOnly.Equals(TEXT("localhost"), ESearchCase::IgnoreCase);
	}

	TSharedPtr<FJsonObject> Vector2DToJson(const FVector2D& Vec)
	{
		TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();
		Obj->SetNumberField(TEXT("x"), Vec.X);
		Obj->SetNumberField(TEXT("y"), Vec.Y);
		return Obj;
	}

	bool JsonToVector2D(const TSharedPtr<FJsonValue>& Val, FVector2D& OutVec, float MinVal, float MaxVal)
	{
		if (!Val.IsValid())
		{
			return false;
		}
		if (Val->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject>& Obj = Val->AsObject();
			double X = OutVec.X;
			double Y = OutVec.Y;
			Obj->TryGetNumberField(TEXT("x"), X);
			Obj->TryGetNumberField(TEXT("y"), Y);
			OutVec = FVector2D(
				SanitizeFiniteClamp(X, OutVec.X, MinVal, MaxVal),
				SanitizeFiniteClamp(Y, OutVec.Y, MinVal, MaxVal));
			return true;
		}
		if (Val->Type == EJson::Array)
		{
			const TArray<TSharedPtr<FJsonValue>>& Arr = Val->AsArray();
			if (Arr.Num() >= 2)
			{
				double X = OutVec.X, Y = OutVec.Y;
				if (Arr[0].IsValid()) { Arr[0]->TryGetNumber(X); }
				if (Arr[1].IsValid()) { Arr[1]->TryGetNumber(Y); }
				OutVec = FVector2D(
					SanitizeFiniteClamp(X, OutVec.X, MinVal, MaxVal),
					SanitizeFiniteClamp(Y, OutVec.Y, MinVal, MaxVal));
				return true;
			}
		}
		return false;
	}

	TSharedPtr<FJsonObject> ColorToJson(const FLinearColor& Color)
	{
		TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();
		Obj->SetNumberField(TEXT("r"), Color.R);
		Obj->SetNumberField(TEXT("g"), Color.G);
		Obj->SetNumberField(TEXT("b"), Color.B);
		Obj->SetNumberField(TEXT("a"), Color.A);
		return Obj;
	}

	bool JsonToColor(const TSharedPtr<FJsonValue>& Val, FLinearColor& OutColor)
	{
		if (!Val.IsValid())
		{
			return false;
		}
		if (Val->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject>& Obj = Val->AsObject();
			double R = OutColor.R, G = OutColor.G, B = OutColor.B, A = OutColor.A;
			Obj->TryGetNumberField(TEXT("r"), R);
			Obj->TryGetNumberField(TEXT("g"), G);
			Obj->TryGetNumberField(TEXT("b"), B);
			Obj->TryGetNumberField(TEXT("a"), A);
			OutColor = FLinearColor(
				SanitizeFiniteClamp(R, OutColor.R, 0.0f, 10.0f),
				SanitizeFiniteClamp(G, OutColor.G, 0.0f, 10.0f),
				SanitizeFiniteClamp(B, OutColor.B, 0.0f, 10.0f),
				SanitizeFiniteClamp(A, OutColor.A, 0.0f, 1.0f));
			return true;
		}
		if (Val->Type == EJson::Array)
		{
			const TArray<TSharedPtr<FJsonValue>>& Arr = Val->AsArray();
			if (Arr.Num() >= 3)
			{
				double R = OutColor.R, G = OutColor.G, B = OutColor.B, A = OutColor.A;
				if (Arr[0].IsValid()) { Arr[0]->TryGetNumber(R); }
				if (Arr[1].IsValid()) { Arr[1]->TryGetNumber(G); }
				if (Arr[2].IsValid()) { Arr[2]->TryGetNumber(B); }
				if (Arr.Num() >= 4 && Arr[3].IsValid()) { Arr[3]->TryGetNumber(A); }
				OutColor = FLinearColor(
					SanitizeFiniteClamp(R, OutColor.R, 0.0f, 10.0f),
					SanitizeFiniteClamp(G, OutColor.G, 0.0f, 10.0f),
					SanitizeFiniteClamp(B, OutColor.B, 0.0f, 10.0f),
					SanitizeFiniteClamp(A, OutColor.A, 0.0f, 1.0f));
				return true;
			}
		}
		return false;
	}

	TSharedPtr<FJsonObject> MarginToJson(const FMargin& Margin)
	{
		TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();
		Obj->SetNumberField(TEXT("left"), Margin.Left);
		Obj->SetNumberField(TEXT("top"), Margin.Top);
		Obj->SetNumberField(TEXT("right"), Margin.Right);
		Obj->SetNumberField(TEXT("bottom"), Margin.Bottom);
		return Obj;
	}

	bool JsonToMargin(const TSharedPtr<FJsonValue>& Val, FMargin& OutMargin)
	{
		if (!Val.IsValid())
		{
			return false;
		}
		if (Val->Type == EJson::Number)
		{
			OutMargin = FMargin(SanitizeFiniteClamp(Val->AsNumber(), 0.0f, 0.0f, 1.0f));
			return true;
		}
		if (Val->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject>& Obj = Val->AsObject();
			double L = OutMargin.Left, T = OutMargin.Top, R = OutMargin.Right, B = OutMargin.Bottom;
			Obj->TryGetNumberField(TEXT("left"), L);
			Obj->TryGetNumberField(TEXT("top"), T);
			Obj->TryGetNumberField(TEXT("right"), R);
			Obj->TryGetNumberField(TEXT("bottom"), B);
			OutMargin = FMargin(
				SanitizeFiniteClamp(L, OutMargin.Left, 0.0f, 1.0f),
				SanitizeFiniteClamp(T, OutMargin.Top, 0.0f, 1.0f),
				SanitizeFiniteClamp(R, OutMargin.Right, 0.0f, 1.0f),
				SanitizeFiniteClamp(B, OutMargin.Bottom, 0.0f, 1.0f));
			return true;
		}
		if (Val->Type == EJson::Array)
		{
			const TArray<TSharedPtr<FJsonValue>>& Arr = Val->AsArray();
			if (Arr.Num() == 2)
			{
				double L = OutMargin.Left, T = OutMargin.Top;
				if (Arr[0].IsValid()) { Arr[0]->TryGetNumber(L); }
				if (Arr[1].IsValid()) { Arr[1]->TryGetNumber(T); }
				OutMargin = FMargin(
					SanitizeFiniteClamp(L, OutMargin.Left, 0.0f, 1.0f),
					SanitizeFiniteClamp(T, OutMargin.Top, 0.0f, 1.0f));
				return true;
			}
			if (Arr.Num() >= 4)
			{
				double L = OutMargin.Left, T = OutMargin.Top, R = OutMargin.Right, B = OutMargin.Bottom;
				if (Arr[0].IsValid()) { Arr[0]->TryGetNumber(L); }
				if (Arr[1].IsValid()) { Arr[1]->TryGetNumber(T); }
				if (Arr[2].IsValid()) { Arr[2]->TryGetNumber(R); }
				if (Arr[3].IsValid()) { Arr[3]->TryGetNumber(B); }
				OutMargin = FMargin(
					SanitizeFiniteClamp(L, OutMargin.Left, 0.0f, 1.0f),
					SanitizeFiniteClamp(T, OutMargin.Top, 0.0f, 1.0f),
					SanitizeFiniteClamp(R, OutMargin.Right, 0.0f, 1.0f),
					SanitizeFiniteClamp(B, OutMargin.Bottom, 0.0f, 1.0f));
				return true;
			}
		}
		return false;
	}

	FString AssetPathOrEmpty(const UObject* Obj)
	{
		return IsValid(Obj) ? Obj->GetPathName() : FString();
	}

	FString AnchorPresetToString(EUIForgeAnchorPreset Preset)
	{
		if (const UEnum* EnumPtr = StaticEnum<EUIForgeAnchorPreset>())
		{
			return EnumPtr->GetNameStringByValue(static_cast<int64>(Preset));
		}
		return TEXT("TopLeft");
	}

	bool StringToAnchorPreset(const FString& InStr, EUIForgeAnchorPreset& OutPreset)
	{
		if (const UEnum* EnumPtr = StaticEnum<EUIForgeAnchorPreset>())
		{
			const int64 FoundVal = EnumPtr->GetValueByNameString(InStr, EGetByNameFlags::None);
			if (FoundVal != INDEX_NONE)
			{
				OutPreset = static_cast<EUIForgeAnchorPreset>(FoundVal);
				return true;
			}
		}
		return false;
	}

	bool StringToGenrePack(const FString& InStr, EUIForgeGenrePack& OutGenre)
	{
		if (const UEnum* EnumPtr = StaticEnum<EUIForgeGenrePack>())
		{
			const int64 FoundVal = EnumPtr->GetValueByNameString(InStr, EGetByNameFlags::None);
			if (FoundVal != INDEX_NONE)
			{
				OutGenre = static_cast<EUIForgeGenrePack>(FoundVal);
				return true;
			}
		}
		return false;
	}

	TSharedPtr<FJsonObject> MotionRecipeToJson(const FUIForgeCustomMotionRecipe& Recipe)
	{
		TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();
		Obj->SetStringField(TEXT("preset_id"), Recipe.PresetId.ToString());
		Obj->SetStringField(TEXT("display_name"), Recipe.DisplayName);
		Obj->SetStringField(TEXT("description"), Recipe.Description);
		Obj->SetStringField(TEXT("prompt"), Recipe.Prompt);
		Obj->SetNumberField(TEXT("cycle_sec"), Recipe.CycleSec);

		TArray<TSharedPtr<FJsonValue>> TermsArr;
		for (const FUIForgeCustomMotionTerm& Term : Recipe.Terms)
		{
			TSharedPtr<FJsonObject> TObj = MakeShared<FJsonObject>();
			TObj->SetStringField(TEXT("channel"), FUIForgePresetCatalog::MotionChannelToString(Term.Channel));
			TObj->SetStringField(TEXT("wave"), FUIForgePresetCatalog::MotionWaveToString(Term.Wave));
			TObj->SetNumberField(TEXT("freq"), Term.Freq);
			TObj->SetNumberField(TEXT("amp"), Term.Amp);
			TObj->SetNumberField(TEXT("phase"), Term.Phase);
			TObj->SetNumberField(TEXT("decay"), Term.Decay);
			TermsArr.Add(MakeShared<FJsonValueObject>(TObj));
		}
		Obj->SetArrayField(TEXT("terms"), TermsArr);
		return Obj;
	}

	TSharedPtr<FJsonObject> OverlayPresetToJson(const FUIForgeCustomOverlayPreset& Preset)
	{
		TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();
		Obj->SetStringField(TEXT("preset_id"), Preset.PresetId.ToString());
		Obj->SetStringField(TEXT("display_name"), Preset.DisplayName);
		Obj->SetStringField(TEXT("description"), Preset.Description);
		Obj->SetStringField(TEXT("prompt"), Preset.Prompt);
		Obj->SetStringField(TEXT("material_path"), Preset.MaterialPath);
		Obj->SetObjectField(TEXT("color"), ColorToJson(Preset.Color));
		Obj->SetObjectField(TEXT("padding"), Vector2DToJson(Preset.Padding));
		Obj->SetNumberField(TEXT("speed"), Preset.Speed);
		Obj->SetNumberField(TEXT("intensity"), Preset.Intensity);
		Obj->SetNumberField(TEXT("opacity"), Preset.Opacity);
		Obj->SetNumberField(TEXT("scale"), Preset.Scale);
		Obj->SetNumberField(TEXT("feather"), Preset.Feather);
		Obj->SetNumberField(TEXT("z_offset"), Preset.ZOffset);
		return Obj;
	}

	FString TextJustifyToString(ETextJustify::Type Justify)
	{
		switch (Justify)
		{
		case ETextJustify::Center: return TEXT("Center");
		case ETextJustify::Right:  return TEXT("Right");
		case ETextJustify::Left:
		default:                   return TEXT("Left");
		}
	}

	bool StringToTextJustify(const FString& InStr, TEnumAsByte<ETextJustify::Type>& OutJustify)
	{
		if (InStr.Equals(TEXT("Left"), ESearchCase::IgnoreCase))   { OutJustify = ETextJustify::Left; return true; }
		if (InStr.Equals(TEXT("Center"), ESearchCase::IgnoreCase)) { OutJustify = ETextJustify::Center; return true; }
		if (InStr.Equals(TEXT("Right"), ESearchCase::IgnoreCase))  { OutJustify = ETextJustify::Right; return true; }
		return false;
	}

	TSharedPtr<FJsonObject> FXLayerToJson(const FUIForgeFXLayer& Layer)
	{
		TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();
		Obj->SetStringField(TEXT("LayerName"), Layer.LayerName.ToString());
		Obj->SetBoolField(TEXT("bEnabled"), Layer.bEnabled);
		Obj->SetStringField(TEXT("LayerType"), FUIForgePresetCatalog::FXLayerTypeToString(Layer.LayerType));
		Obj->SetStringField(TEXT("Material"), AssetPathOrEmpty(Layer.Material));
		Obj->SetStringField(TEXT("Sprite"), AssetPathOrEmpty(Layer.Sprite));
		Obj->SetStringField(TEXT("BlendMode"), FUIForgePresetCatalog::FXBlendModeToString(Layer.BlendMode));
		Obj->SetNumberField(TEXT("Opacity"), Layer.Opacity);
		Obj->SetNumberField(TEXT("Speed"), Layer.Speed);
		Obj->SetNumberField(TEXT("Intensity"), Layer.Intensity);
		Obj->SetObjectField(TEXT("TintColor"), ColorToJson(Layer.TintColor));
		Obj->SetNumberField(TEXT("ZOffset"), Layer.ZOffset);
		if (Layer.LayerType == EUIForgeFXLayerType::CustomMotion || Layer.CustomMotionRecipe.Terms.Num() > 0)
		{
			Obj->SetObjectField(TEXT("CustomMotionRecipe"), MotionRecipeToJson(Layer.CustomMotionRecipe));
		}
		return Obj;
	}

	TSharedPtr<FJsonObject> ElementStyleToJson(const FUIForgeElementStyle& Style)
	{
		TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();
		Obj->SetBoolField(TEXT("bVisible"), Style.bVisible);
		Obj->SetBoolField(TEXT("bOverrideAnchor"), Style.bOverrideAnchor);
		Obj->SetStringField(TEXT("AnchorPreset"), AnchorPresetToString(Style.AnchorPreset));
		Obj->SetObjectField(TEXT("PositionOffset"), Vector2DToJson(Style.PositionOffset));
		Obj->SetObjectField(TEXT("SizeOverride"), Vector2DToJson(Style.SizeOverride));
		Obj->SetObjectField(TEXT("Scale2D"), Vector2DToJson(Style.Scale2D));
		Obj->SetNumberField(TEXT("RotationAngle"), Style.RotationAngle);
		Obj->SetBoolField(TEXT("bOverrideZOrder"), Style.bOverrideZOrder);
		Obj->SetNumberField(TEXT("ZOrder"), Style.ZOrder);
		Obj->SetBoolField(TEXT("bAllowOverhang"), Style.bAllowOverhang);
		Obj->SetObjectField(TEXT("TintColor"), ColorToJson(Style.TintColor));
		Obj->SetNumberField(TEXT("HueShift"), Style.HueShift);
		Obj->SetNumberField(TEXT("Saturation"), Style.Saturation);
		Obj->SetNumberField(TEXT("Brightness"), Style.Brightness);
		Obj->SetStringField(TEXT("IdleSprite"), AssetPathOrEmpty(Style.IdleSprite));
		Obj->SetStringField(TEXT("HoveredSprite"), AssetPathOrEmpty(Style.HoveredSprite));
		Obj->SetStringField(TEXT("PressedSprite"), AssetPathOrEmpty(Style.PressedSprite));
		Obj->SetStringField(TEXT("DisabledSprite"), AssetPathOrEmpty(Style.DisabledSprite));
		Obj->SetStringField(TEXT("ActiveSprite"), AssetPathOrEmpty(Style.ActiveSprite));
		Obj->SetStringField(TEXT("ActiveHoveredSprite"), AssetPathOrEmpty(Style.ActiveHoveredSprite));
		Obj->SetStringField(TEXT("ActivePressedSprite"), AssetPathOrEmpty(Style.ActivePressedSprite));
		Obj->SetStringField(TEXT("ActiveDisabledSprite"), AssetPathOrEmpty(Style.ActiveDisabledSprite));
		Obj->SetBoolField(TEXT("bUse9Slice"), Style.bUse9Slice);
		Obj->SetBoolField(TEXT("bUseGlobalSliceMargin"), Style.bUseGlobalSliceMargin);
		Obj->SetObjectField(TEXT("SliceMargin"), MarginToJson(Style.SliceMargin));
		Obj->SetStringField(TEXT("IdleMaterial"), AssetPathOrEmpty(Style.IdleMaterial));
		Obj->SetStringField(TEXT("HoveredMaterial"), AssetPathOrEmpty(Style.HoveredMaterial));
		Obj->SetStringField(TEXT("PressedMaterial"), AssetPathOrEmpty(Style.PressedMaterial));
		Obj->SetStringField(TEXT("ActiveMaterial"), AssetPathOrEmpty(Style.ActiveMaterial));
		Obj->SetBoolField(TEXT("bEnableMaterialAnimation"), Style.bEnableMaterialAnimation);
		Obj->SetNumberField(TEXT("AnimSpeedMultiplier"), Style.AnimSpeedMultiplier);
		Obj->SetBoolField(TEXT("bOverrideShaderFX"), Style.bOverrideShaderFX);
		Obj->SetNumberField(TEXT("WaveAmplitude"), Style.WaveAmplitude);
		Obj->SetNumberField(TEXT("GlowIntensity"), Style.GlowIntensity);
		Obj->SetBoolField(TEXT("bLocked"), Style.bLocked);
		Obj->SetBoolField(TEXT("bOverrideJuice"), Style.bOverrideJuice);
		Obj->SetNumberField(TEXT("HoverScale"), Style.HoverScale);
		Obj->SetNumberField(TEXT("PressScale"), Style.PressScale);
		Obj->SetNumberField(TEXT("IdlePulseAmplitude"), Style.IdlePulseAmplitude);
		Obj->SetNumberField(TEXT("IdlePulseSpeed"), Style.IdlePulseSpeed);
		Obj->SetBoolField(TEXT("bOverrideText"), Style.bOverrideText);
		Obj->SetStringField(TEXT("TextOverride"), Style.TextOverride.ToString());
		Obj->SetBoolField(TEXT("bOverrideTextColor"), Style.bOverrideTextColor);
		Obj->SetObjectField(TEXT("TextColor"), ColorToJson(Style.TextColor));
		Obj->SetBoolField(TEXT("bOverrideFontSize"), Style.bOverrideFontSize);
		Obj->SetNumberField(TEXT("FontSize"), Style.FontSize);
		Obj->SetBoolField(TEXT("bOverrideTextOutline"), Style.bOverrideTextOutline);
		Obj->SetNumberField(TEXT("OutlineSize"), Style.OutlineSize);
		Obj->SetObjectField(TEXT("OutlineColor"), ColorToJson(Style.OutlineColor));
		Obj->SetBoolField(TEXT("bOverrideJustification"), Style.bOverrideJustification);
		Obj->SetStringField(TEXT("TextJustification"), TextJustifyToString(Style.TextJustification));

		// Nested blocks: nine_slice_px, material_fx, audio, accessibility
		TSharedPtr<FJsonObject> NineSlicePxObj = MakeShared<FJsonObject>();
		NineSlicePxObj->SetBoolField(TEXT("enabled"), Style.bUsePixelSliceMargin);
		NineSlicePxObj->SetNumberField(TEXT("left_px"), Style.SliceMarginPx.Left);
		NineSlicePxObj->SetNumberField(TEXT("top_px"), Style.SliceMarginPx.Top);
		NineSlicePxObj->SetNumberField(TEXT("right_px"), Style.SliceMarginPx.Right);
		NineSlicePxObj->SetNumberField(TEXT("bottom_px"), Style.SliceMarginPx.Bottom);
		Obj->SetObjectField(TEXT("nine_slice_px"), NineSlicePxObj);

		TSharedPtr<FJsonObject> MatFXObj = MakeShared<FJsonObject>();
		MatFXObj->SetBoolField(TEXT("enabled"), Style.bUseProceduralFX);
		MatFXObj->SetNumberField(TEXT("WaveAmplitude"), Style.ProceduralFX.WaveAmplitude);
		MatFXObj->SetNumberField(TEXT("LiquidSpeed"), Style.ProceduralFX.LiquidSpeed);
		MatFXObj->SetNumberField(TEXT("GlowIntensity"), Style.ProceduralFX.GlowIntensity);
		MatFXObj->SetNumberField(TEXT("FrothDensity"), Style.ProceduralFX.FrothDensity);
		MatFXObj->SetNumberField(TEXT("BorderThickness"), Style.ProceduralFX.BorderThickness);
		MatFXObj->SetNumberField(TEXT("BevelRadius"), Style.ProceduralFX.BevelRadius);
		MatFXObj->SetObjectField(TEXT("TintColor"), ColorToJson(Style.ProceduralFX.TintColor));
		Obj->SetObjectField(TEXT("material_fx"), MatFXObj);

		TSharedPtr<FJsonObject> AudioObj = MakeShared<FJsonObject>();
		AudioObj->SetStringField(TEXT("HoveredSound"), AssetPathOrEmpty(Style.HoveredSound));
		AudioObj->SetStringField(TEXT("PressedSound"), AssetPathOrEmpty(Style.PressedSound));
		AudioObj->SetStringField(TEXT("LockedClickSound"), AssetPathOrEmpty(Style.LockedClickSound));
		Obj->SetObjectField(TEXT("audio"), AudioObj);

		TSharedPtr<FJsonObject> AccessObj = MakeShared<FJsonObject>();
		AccessObj->SetBoolField(TEXT("bEnableFocusRing"), Style.bEnableFocusRing);
		AccessObj->SetObjectField(TEXT("FocusRingColor"), ColorToJson(Style.FocusRingColor));
		AccessObj->SetBoolField(TEXT("bEnableDoubleTapGuard"), Style.bEnableDoubleTapGuard);
		AccessObj->SetNumberField(TEXT("DoubleTapCooldownSec"), Style.DoubleTapCooldownSec);
		AccessObj->SetBoolField(TEXT("bAutoWrapText"), Style.bAutoWrapText);
		AccessObj->SetBoolField(TEXT("bAutoShrinkText"), Style.bAutoShrinkText);
		Obj->SetObjectField(TEXT("accessibility"), AccessObj);

		TArray<TSharedPtr<FJsonValue>> FXArr;
		for (const FUIForgeFXLayer& Layer : Style.FXLayers)
		{
			FXArr.Add(MakeShared<FJsonValueObject>(FXLayerToJson(Layer)));
		}
		Obj->SetArrayField(TEXT("FXLayers"), FXArr);
		return Obj;
	}

	struct FThemeBackup
	{
		EUIForgeGenrePack GenrePack = EUIForgeGenrePack::General;
		FString DisplayBadge;
		TArray<FUIForgeElementGroup> ScreenGroups;
		bool bPreferSpritesOverMaterials = false;
		bool bEnableMaterialAnimations = true;
		float GlobalAnimSpeed = 1.0f;
		bool bEnableHoverPressJuice = true;
		float DefaultHoverScale = 1.055f;
		float DefaultPressScale = 0.93f;
		float JuiceInterpSpeed = 16.0f;
		FMargin Default9SliceMargin;
		TObjectPtr<UMaterialInterface> DefaultButtonMaterial = nullptr;
		TObjectPtr<UMaterialInterface> DefaultCardMaterial = nullptr;
		TObjectPtr<UMaterialInterface> DefaultProgressBarMaterial = nullptr;

		void Capture(const UUIForgeThemeDataAsset* Theme)
		{
			if (!IsValid(Theme)) { return; }
			GenrePack = Theme->GenrePack;
			DisplayBadge = Theme->DisplayBadge;
			ScreenGroups = Theme->ScreenGroups;
			bPreferSpritesOverMaterials = Theme->bPreferSpritesOverMaterials;
			bEnableMaterialAnimations = Theme->bEnableMaterialAnimations;
			GlobalAnimSpeed = Theme->GlobalAnimSpeed;
			bEnableHoverPressJuice = Theme->bEnableHoverPressJuice;
			DefaultHoverScale = Theme->DefaultHoverScale;
			DefaultPressScale = Theme->DefaultPressScale;
			JuiceInterpSpeed = Theme->JuiceInterpSpeed;
			Default9SliceMargin = Theme->Default9SliceMargin;
			DefaultButtonMaterial = Theme->DefaultButtonMaterial;
			DefaultCardMaterial = Theme->DefaultCardMaterial;
			DefaultProgressBarMaterial = Theme->DefaultProgressBarMaterial;
		}

		void Restore(UUIForgeThemeDataAsset* Theme) const
		{
			if (!IsValid(Theme)) { return; }
			Theme->GenrePack = GenrePack;
			Theme->DisplayBadge = DisplayBadge;
			Theme->ScreenGroups = ScreenGroups;
			Theme->bPreferSpritesOverMaterials = bPreferSpritesOverMaterials;
			Theme->bEnableMaterialAnimations = bEnableMaterialAnimations;
			Theme->GlobalAnimSpeed = GlobalAnimSpeed;
			Theme->bEnableHoverPressJuice = bEnableHoverPressJuice;
			Theme->DefaultHoverScale = DefaultHoverScale;
			Theme->DefaultPressScale = DefaultPressScale;
			Theme->JuiceInterpSpeed = JuiceInterpSpeed;
			Theme->Default9SliceMargin = Default9SliceMargin;
			Theme->DefaultButtonMaterial = DefaultButtonMaterial;
			Theme->DefaultCardMaterial = DefaultCardMaterial;
			Theme->DefaultProgressBarMaterial = DefaultProgressBarMaterial;
		}
	};

	bool ValidateOptionalMaterialPath(const TSharedPtr<FJsonObject>& Obj, const TCHAR* FieldName, bool (*PathCheck)(const FString&), FString (*NormalizeFn)(const FString&), TObjectPtr<UMaterialInterface>& OutMat, bool& bOutSpecified, FString& OutErr)
	{
		const TSharedPtr<FJsonValue> FieldVal = Obj->TryGetField(FieldName);
		bOutSpecified = FieldVal.IsValid();
		if (!bOutSpecified)
		{
			return true;
		}
		if (FieldVal->Type == EJson::Null)
		{
			OutMat = nullptr;
			return true;
		}
		if (FieldVal->Type != EJson::String)
		{
			OutErr = FString::Printf(TEXT("Field '%s' must be a string asset path or null."), FieldName);
			return false;
		}
		const FString PathStr = FieldVal->AsString();
		if (PathStr.IsEmpty())
		{
			OutMat = nullptr;
			return true;
		}
		if (!PathCheck(PathStr))
		{
			OutErr = FString::Printf(TEXT("Unsafe asset path for '%s': %s"), FieldName, *PathStr);
			return false;
		}
		UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *NormalizeFn(PathStr));
		if (!UUIForgeThemeDataAsset::IsValidUIMaterial(Mat))
		{
			OutErr = FString::Printf(TEXT("Material '%s' for '%s' is invalid or not in MaterialDomain MD_UI."), *PathStr, FieldName);
			return false;
		}
		OutMat = Mat;
		return true;
	}

	bool ValidateOptionalTexturePath(const TSharedPtr<FJsonObject>& Obj, const TCHAR* FieldName, bool (*PathCheck)(const FString&), FString (*NormalizeFn)(const FString&), TObjectPtr<UTexture2D>& OutTex, bool& bOutSpecified, FString& OutErr)
	{
		const TSharedPtr<FJsonValue> FieldVal = Obj->TryGetField(FieldName);
		bOutSpecified = FieldVal.IsValid();
		if (!bOutSpecified)
		{
			return true;
		}
		if (FieldVal->Type == EJson::Null)
		{
			OutTex = nullptr;
			return true;
		}
		if (FieldVal->Type != EJson::String)
		{
			OutErr = FString::Printf(TEXT("Field '%s' must be a string asset path or null."), FieldName);
			return false;
		}
		const FString PathStr = FieldVal->AsString();
		if (PathStr.IsEmpty())
		{
			OutTex = nullptr;
			return true;
		}
		if (!PathCheck(PathStr))
		{
			OutErr = FString::Printf(TEXT("Unsafe asset path for '%s': %s"), FieldName, *PathStr);
			return false;
		}
		UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *NormalizeFn(PathStr));
		if (!IsValid(Tex))
		{
			OutErr = FString::Printf(TEXT("Texture2D not found for '%s': %s"), FieldName, *PathStr);
			return false;
		}
		OutTex = Tex;
		return true;
	}

	bool ValidateOptionalSoundPath(const TSharedPtr<FJsonObject>& Obj, const TCHAR* FieldName, bool (*PathCheck)(const FString&), FString (*NormalizeFn)(const FString&), TObjectPtr<USoundBase>& OutSound, bool& bOutSpecified, FString& OutErr)
	{
		const TSharedPtr<FJsonValue> FieldVal = Obj->TryGetField(FieldName);
		bOutSpecified = FieldVal.IsValid();
		if (!bOutSpecified)
		{
			return true;
		}
		if (FieldVal->Type == EJson::Null)
		{
			OutSound = nullptr;
			return true;
		}
		if (FieldVal->Type != EJson::String)
		{
			OutErr = FString::Printf(TEXT("Field '%s' must be a string asset path or null."), FieldName);
			return false;
		}
		const FString PathStr = FieldVal->AsString();
		if (PathStr.IsEmpty())
		{
			OutSound = nullptr;
			return true;
		}
		if (!PathCheck(PathStr))
		{
			OutErr = FString::Printf(TEXT("Unsafe asset path for '%s': %s"), FieldName, *PathStr);
			return false;
		}
		USoundBase* Sound = LoadObject<USoundBase>(nullptr, *NormalizeFn(PathStr));
		if (!IsValid(Sound))
		{
			OutErr = FString::Printf(TEXT("USoundBase not found for '%s': %s"), FieldName, *PathStr);
			return false;
		}
		OutSound = Sound;
		return true;
	}

	FString SummarizeStyleKeys(const TSharedPtr<FJsonObject>& Obj)
	{
		if (!Obj.IsValid())
		{
			return FString();
		}
		TArray<FString> Keys;
		Keys.Reserve(Obj->Values.Num());
		for (const auto& Pair : Obj->Values)
		{
			Keys.Add(FString(*Pair.Key));
		}
		Keys.Sort();
		return FString::Join(Keys, TEXT(", "));
	}
}

void UUIForgeMCPEditorSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UUIForgeEditorSettings* Settings = GetMutableDefault<UUIForgeEditorSettings>())
	{
		SettingsChangedHandle = Settings->OnSettingChanged().AddUObject(this, &UUIForgeMCPEditorSubsystem::OnSettingsChanged);
	}

	if (!IsRunningCommandlet())
	{
		const UUIForgeEditorSettings* Settings = GetDefault<UUIForgeEditorSettings>();
		if (Settings && Settings->bEnableMCPBridge)
		{
			StartBridge();
		}
	}
}

void UUIForgeMCPEditorSubsystem::Deinitialize()
{
	StopBridge();
	RollbackPendingBatch();

	if (SettingsChangedHandle.IsValid())
	{
		if (UUIForgeEditorSettings* Settings = GetMutableDefault<UUIForgeEditorSettings>())
		{
			Settings->OnSettingChanged().Remove(SettingsChangedHandle);
		}
		SettingsChangedHandle.Reset();
	}

	Super::Deinitialize();
}

void UUIForgeMCPEditorSubsystem::OnSettingsChanged(UObject* SettingsObject, FPropertyChangedEvent& PropertyChangedEvent)
{
	if (IsRunningCommandlet())
	{
		return;
	}

	StopBridge();

	const UUIForgeEditorSettings* Settings = GetDefault<UUIForgeEditorSettings>();
	if (Settings && Settings->bEnableMCPBridge)
	{
		StartBridge();
	}
}

void UUIForgeMCPEditorSubsystem::StartBridge()
{
	if (IsRunningCommandlet())
	{
		return;
	}

	StopBridge();

	const UUIForgeEditorSettings* Settings = GetDefault<UUIForgeEditorSettings>();
	const int32 Port = Settings ? FMath::Clamp(Settings->MCPBridgePort, 1024, 65535) : 19880;

	FHttpServerModule& HttpServerModule = FHttpServerModule::Get();
	TSharedPtr<IHttpRouter> Router = HttpServerModule.GetHttpRouter(static_cast<uint32>(Port), true);
	if (!Router.IsValid())
	{
		UE_LOG(LogUIForgeStudioEditor, Warning, TEXT("Failed to bind UI Forge MCP HTTP bridge on port %d."), Port);
		return;
	}

	ActiveRouter = Router;
	BoundPort = Port;

	auto BindRoute = [this, &Router](const TCHAR* Path, EHttpServerRequestVerbs Verb, auto MemberFunc)
	{
		FHttpRouteHandle Handle = Router->BindRoute(
			FHttpPath(Path),
			Verb,
			FHttpRequestHandler::CreateUObject(this, MemberFunc));
		if (Handle.IsValid())
		{
			RouteHandles.Add(Handle);
		}
	};

	BindRoute(TEXT("/uiforge/v1/ping"), EHttpServerRequestVerbs::VERB_GET, &UUIForgeMCPEditorSubsystem::HandlePing);
	BindRoute(TEXT("/uiforge/v1/catalog"), EHttpServerRequestVerbs::VERB_GET, &UUIForgeMCPEditorSubsystem::HandleCatalog);
	BindRoute(TEXT("/uiforge/v1/themes"), EHttpServerRequestVerbs::VERB_GET, &UUIForgeMCPEditorSubsystem::HandleListThemes);
	BindRoute(TEXT("/uiforge/v1/presets"), EHttpServerRequestVerbs::VERB_GET, &UUIForgeMCPEditorSubsystem::HandleListPresets);
	BindRoute(TEXT("/uiforge/v1/inspect_theme"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleInspectTheme);
	BindRoute(TEXT("/uiforge/v1/scan_widget"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleScanWidget);
	BindRoute(TEXT("/uiforge/v1/set_element_style"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleSetElementStyle);
	BindRoute(TEXT("/uiforge/v1/set_global_settings"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleSetGlobalSettings);
	BindRoute(TEXT("/uiforge/v1/save_theme"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleSaveTheme);

	// Batch, FX layers & quick preset endpoints
	BindRoute(TEXT("/uiforge/v1/batch"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleBatch);
	BindRoute(TEXT("/uiforge/v1/commit_batch"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleCommitBatch);
	BindRoute(TEXT("/uiforge/v1/rollback_batch"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleRollbackBatch);
	BindRoute(TEXT("/uiforge/v1/add_fx_layer"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleAddFXLayer);
	BindRoute(TEXT("/uiforge/v1/remove_fx_layer"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleRemoveFXLayer);
	BindRoute(TEXT("/uiforge/v1/apply_quick_preset"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleApplyQuickPreset);

	// Custom motion presets, overlay presets & UI project routes
	BindRoute(TEXT("/uiforge/v1/presets/motion"), EHttpServerRequestVerbs::VERB_GET, &UUIForgeMCPEditorSubsystem::HandleGetMotionPresets);
	BindRoute(TEXT("/uiforge/v1/presets/motion"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleAddMotionPresets);
	BindRoute(TEXT("/uiforge/v1/presets/motion/request"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleRequestMotionPresets);
	BindRoute(TEXT("/uiforge/v1/presets/overlay"), EHttpServerRequestVerbs::VERB_GET, &UUIForgeMCPEditorSubsystem::HandleGetOverlayPresets);
	BindRoute(TEXT("/uiforge/v1/presets/overlay"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleAddOverlayPresets);
	BindRoute(TEXT("/uiforge/v1/presets/overlay/request"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleRequestOverlayPresets);
	BindRoute(TEXT("/uiforge/v1/projects"), EHttpServerRequestVerbs::VERB_GET, &UUIForgeMCPEditorSubsystem::HandleListProjects);

	// UE 5.5 HTTPServerModule requires StartAllListeners() to activate the loopback router bound above.
	HttpServerModule.StartAllListeners();
	bBridgeRunning = true;

	AppendLog(TEXT("BRIDGE"), TEXT("STARTED"), FString::Printf(TEXT("Listening on 127.0.0.1:%d"), BoundPort));
	UE_LOG(LogUIForgeStudioEditor, Log, TEXT("UI Forge Studio MCP HTTP bridge listening on 127.0.0.1:%d (/uiforge/v1/*)."), BoundPort);
	OnBridgeStateChanged.Broadcast();
}

void UUIForgeMCPEditorSubsystem::StopBridge()
{
	if (ActiveRouter.IsValid())
	{
		for (const FHttpRouteHandle& Handle : RouteHandles)
		{
			if (Handle.IsValid())
			{
				ActiveRouter->UnbindRoute(Handle);
			}
		}
	}

	RouteHandles.Empty();
	ActiveRouter.Reset();
	const bool bWasRunning = bBridgeRunning;
	BoundPort = 0;
	bBridgeRunning = false;
	if (bWasRunning)
	{
		AppendLog(TEXT("BRIDGE"), TEXT("STOPPED"), TEXT("HTTP bridge stopped"));
		OnBridgeStateChanged.Broadcast();
	}
}

void UUIForgeMCPEditorSubsystem::ClearRequestLogs()
{
	RecentLogs.Reset();
	OnBridgeStateChanged.Broadcast();
}

void UUIForgeMCPEditorSubsystem::AppendLog(const FString& Path, const FString& Status, const FString& Detail, bool bIsError, bool bIsDryRun)
{
	FUIForgeBridgeLogEntry Entry;
	Entry.Timestamp = FDateTime::Now().ToString(TEXT("%H:%M:%S"));
	Entry.Path = Path;
	Entry.Status = Status;
	Entry.Detail = Detail;
	Entry.bIsError = bIsError;
	Entry.bIsDryRun = bIsDryRun;
	RecentLogs.Insert(MoveTemp(Entry), 0);
	if (RecentLogs.Num() > UIForgeMCPPrivate::MaxRequestLogs)
	{
		RecentLogs.SetNum(UIForgeMCPPrivate::MaxRequestLogs);
	}
}

void UUIForgeMCPEditorSubsystem::StageSinglePendingOp(const FString& ThemePath, const FString& TxName, const FUIForgePendingBatchOp& Op)
{
	PendingBatchId = FString::Printf(TEXT("batch_%u"), NextBatchSeq++);
	PendingBatchThemePath = ThemePath;
	PendingBatchTransactionName = TxName;
	PendingBatchOps.Reset();
	PendingBatchOps.Add(Op);
	AppendLog(TEXT("DRY_RUN"), TEXT("STAGED"), FString::Printf(TEXT("%s: %s"), *PendingBatchId, *Op.Summary), false, true);
	OnBridgeStateChanged.Broadcast();
}

bool UUIForgeMCPEditorSubsystem::CommitPendingBatch(FString& OutError, int32& OutAppliedCount)
{
	OutAppliedCount = 0;
	if (!HasPendingBatch())
	{
		OutError = TEXT("No pending dry-run batch staged.");
		return false;
	}

	if (!IsSafeContentAssetPath(PendingBatchThemePath))
	{
		OutError = FString::Printf(TEXT("Unsafe pending theme path: %s"), *PendingBatchThemePath);
		RollbackPendingBatch();
		return false;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(PendingBatchThemePath));
	if (!IsValid(Theme))
	{
		OutError = FString::Printf(TEXT("Theme asset not found: %s"), *PendingBatchThemePath);
		return false;
	}

	const FString TxLabel = PendingBatchTransactionName.IsEmpty()
		? TEXT("UI Forge MCP: Commit Batch")
		: PendingBatchTransactionName;
	UIForgeMCPPrivate::FThemeBackup Backup;
	Backup.Capture(Theme);
	FScopedTransaction Transaction(FText::FromString(TxLabel));
	Theme->Modify();

	const TArray<FUIForgePendingBatchOp> OpsToApply = PendingBatchOps;
	for (const FUIForgePendingBatchOp& Op : OpsToApply)
	{
		FString OpErr;
		if (!ApplyValidatedOpToTheme(Theme, Op, OpErr))
		{
			Backup.Restore(Theme);
			Transaction.Cancel();
			OutAppliedCount = 0;
			OutError = OpErr;
			AppendLog(TEXT("/uiforge/v1/commit_batch"), TEXT("ERROR"), OpErr, true, false);
			OnBridgeStateChanged.Broadcast();
			return false;
		}
		OutAppliedCount++;
	}

	// Clear pending state BEFORE broadcasting OnThemeChanged to prevent re-entrant double commits.
	const FString CommittedId = PendingBatchId;
	PendingBatchId.Reset();
	PendingBatchThemePath.Reset();
	PendingBatchTransactionName.Reset();
	PendingBatchOps.Reset();

	Theme->MarkPackageDirty();
	Theme->OnThemeChanged.Broadcast(Theme);

	AppendLog(TEXT("/uiforge/v1/commit_batch"), TEXT("COMMITTED"),
		FString::Printf(TEXT("%s (%d ops)"), *CommittedId, OutAppliedCount), false, false);
	OnBridgeStateChanged.Broadcast();
	return true;
}

void UUIForgeMCPEditorSubsystem::RollbackPendingBatch()
{
	if (!PendingBatchId.IsEmpty() || PendingBatchOps.Num() > 0)
	{
		const FString OldId = PendingBatchId;
		PendingBatchId.Reset();
		PendingBatchThemePath.Reset();
		PendingBatchTransactionName.Reset();
		PendingBatchOps.Reset();
		AppendLog(TEXT("/uiforge/v1/rollback_batch"), TEXT("DISCARDED"), FString::Printf(TEXT("Discarded %s"), *OldId), false, false);
		OnBridgeStateChanged.Broadcast();
	}
}

void UUIForgeMCPEditorSubsystem::ClearPendingMotionRequests()
{
	if (PendingMotionRequests.Num() > 0)
	{
		PendingMotionRequests.Reset();
		OnCustomMotionPresetsChanged.Broadcast();
	}
}

void UUIForgeMCPEditorSubsystem::EnqueueMotionRequest(const FString& Prompt, int32 Count, FString& OutRequestId, FString& OutFullPrompt)
{
	const int32 SafeCount = FMath::Clamp(Count, 1, 12);
	const FString SafePrompt = Prompt.TrimStartAndEnd().Left(512);
	OutRequestId = FString::Printf(TEXT("motion_req_%u"), NextMotionRequestSeq++);
	OutFullPrompt = FUIForgePresetCatalog::BuildMotionAgentPrompt(SafePrompt, SafeCount);

	FUIForgeMotionRequest Req;
	Req.RequestId = OutRequestId;
	Req.Prompt = SafePrompt;
	Req.Count = SafeCount;
	Req.Timestamp = FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M:%S"));
	PendingMotionRequests.Add(MoveTemp(Req));
	if (PendingMotionRequests.Num() > 32)
	{
		PendingMotionRequests.RemoveAt(0);
	}

	AppendLog(TEXT("/uiforge/v1/presets/motion/request"), TEXT("QUEUED"),
		FString::Printf(TEXT("%s (%d preset%s)"), *OutRequestId, SafeCount, SafeCount == 1 ? TEXT("") : TEXT("s")));
	OnBridgeStateChanged.Broadcast();
}

void UUIForgeMCPEditorSubsystem::ClearPendingOverlayRequests()
{
	if (PendingOverlayRequests.Num() > 0)
	{
		PendingOverlayRequests.Reset();
		OnCustomOverlayPresetsChanged.Broadcast();
	}
}

void UUIForgeMCPEditorSubsystem::EnqueueOverlayRequest(const FString& Prompt, int32 Count, FString& OutRequestId, FString& OutFullPrompt)
{
	const int32 SafeCount = FMath::Clamp(Count, 1, 12);
	const FString SafePrompt = Prompt.TrimStartAndEnd().Left(512);
	OutRequestId = FString::Printf(TEXT("overlay_req_%u"), NextOverlayRequestSeq++);
	OutFullPrompt = FUIForgePresetCatalog::BuildOverlayAgentPrompt(SafePrompt, SafeCount);

	FUIForgeMotionRequest Req;
	Req.RequestId = OutRequestId;
	Req.Prompt = SafePrompt;
	Req.Count = SafeCount;
	Req.Timestamp = FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M:%S"));
	PendingOverlayRequests.Add(MoveTemp(Req));
	if (PendingOverlayRequests.Num() > 32)
	{
		PendingOverlayRequests.RemoveAt(0);
	}

	AppendLog(TEXT("/uiforge/v1/presets/overlay/request"), TEXT("QUEUED"),
		FString::Printf(TEXT("%s (%d preset%s)"), *OutRequestId, SafeCount, SafeCount == 1 ? TEXT("") : TEXT("s")));
	OnBridgeStateChanged.Broadcast();
}

bool UUIForgeMCPEditorSubsystem::IsLoopbackRequest(const FHttpServerRequest& Request)
{
	if (!Request.PeerAddress.IsValid())
	{
		return false;
	}

	const FString IpStr = Request.PeerAddress->ToString(false);
	const bool bIsLoopbackIp = IpStr == TEXT("127.0.0.1")
		|| IpStr == TEXT("::1")
		|| IpStr == TEXT("[::1]")
		|| IpStr == TEXT("::ffff:127.0.0.1");
	if (!bIsLoopbackIp)
	{
		return false;
	}

	const FString Origin = UIForgeMCPPrivate::FindHeaderValueCaseInsensitive(Request.Headers, TEXT("Origin"));
	if (!Origin.TrimStartAndEnd().IsEmpty())
	{
		return false;
	}

	const FString Host = UIForgeMCPPrivate::FindHeaderValueCaseInsensitive(Request.Headers, TEXT("Host"));
	if (!UIForgeMCPPrivate::IsAllowedLoopbackHostHeader(Host))
	{
		return false;
	}

	return true;
}

bool UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath(const FString& Path)
{
	if (Path.IsEmpty() || Path.Len() > 512)
	{
		return false;
	}

	if (Path.Contains(TEXT("..")) || Path.Contains(TEXT("\\")) || Path.Contains(TEXT("//")) || Path.EndsWith(TEXT("/")))
	{
		return false;
	}

	if (!Path.StartsWith(TEXT("/Game/")) && !Path.StartsWith(TEXT("/UIForgeStudio/")))
	{
		return false;
	}

	static const FString ForbiddenChars = TEXT(":?'\"#*; &=");
	for (const TCHAR Ch : Path)
	{
		if (Ch < 0x20 || Ch == 0x7F || FChar::IsWhitespace(Ch))
		{
			return false;
		}
		int32 DummyIdx = INDEX_NONE;
		if (ForbiddenChars.FindChar(Ch, DummyIdx))
		{
			return false;
		}
	}

	TArray<FString> Segments;
	Path.ParseIntoArray(Segments, TEXT("/"), true);
	for (const FString& Seg : Segments)
	{
		if (FUIForgePresetCatalog::IsWindowsReservedName(Seg))
		{
			return false;
		}
	}

	const int32 LastSlashIdx = Path.Find(TEXT("/"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
	const int32 DotIdx = Path.Find(TEXT("."), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
	if (DotIdx != INDEX_NONE)
	{
		if (DotIdx <= LastSlashIdx)
		{
			return false;
		}

		const FString PackagePart = Path.Left(DotIdx);
		const FString AssetPart = Path.Mid(DotIdx + 1);
		if (AssetPart.IsEmpty() || AssetPart.Contains(TEXT(".")))
		{
			return false;
		}

		if (!FPackageName::IsValidLongPackageName(PackagePart))
		{
			return false;
		}

		return AssetPart == FPackageName::GetLongPackageAssetName(PackagePart);
	}

	return FPackageName::IsValidLongPackageName(Path);
}

FString UUIForgeMCPEditorSubsystem::NormalizeObjectPath(const FString& AssetOrObjectPath)
{
	const int32 LastSlashIdx = AssetOrObjectPath.Find(TEXT("/"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
	const int32 DotIdx = AssetOrObjectPath.Find(TEXT("."), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
	if (DotIdx != INDEX_NONE && DotIdx > LastSlashIdx)
	{
		return AssetOrObjectPath;
	}

	const FString AssetName = LastSlashIdx != INDEX_NONE ? AssetOrObjectPath.Mid(LastSlashIdx + 1) : AssetOrObjectPath;
	return FString::Printf(TEXT("%s.%s"), *AssetOrObjectPath, *AssetName);
}

bool UUIForgeMCPEditorSubsystem::ParseJsonBody(const FHttpServerRequest& Request, TSharedPtr<FJsonObject>& OutJson, FString& OutError)
{
	if (Request.Body.Num() == 0)
	{
		OutError = TEXT("Request body is empty; expected JSON object.");
		return false;
	}
	if (Request.Body.Num() > UIForgeMCPPrivate::MaxJsonBodyBytes)
	{
		OutError = TEXT("Request body exceeds 1 MiB limit.");
		return false;
	}

	FUTF8ToTCHAR Converter(reinterpret_cast<const ANSICHAR*>(Request.Body.GetData()), Request.Body.Num());
	const FString BodyStr(Converter.Length(), Converter.Get());
	if (BodyStr.TrimStartAndEnd().IsEmpty())
	{
		OutError = TEXT("Request body is empty; expected JSON object.");
		return false;
	}

	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(BodyStr);
	if (!FJsonSerializer::Deserialize(Reader, OutJson) || !OutJson.IsValid())
	{
		OutError = TEXT("Invalid JSON payload.");
		return false;
	}

	return true;
}

bool UUIForgeMCPEditorSubsystem::IsDryRunRequested(const FHttpServerRequest& Request, const TSharedPtr<FJsonObject>& Body)
{
	if (const FString* QP = Request.QueryParams.Find(TEXT("dry_run")))
	{
		if (*QP == TEXT("1") || QP->Equals(TEXT("true"), ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	bool bDryRun = false;
	if (Body.IsValid() && Body->TryGetBoolField(TEXT("dry_run"), bDryRun))
	{
		return bDryRun;
	}
	return false;
}

void UUIForgeMCPEditorSubsystem::SendJsonResponse(const FHttpResultCallback& OnComplete, EHttpServerResponseCodes Code, const TSharedPtr<FJsonObject>& JsonObj)
{
	FString OutText;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutText);
	FJsonSerializer::Serialize(JsonObj.ToSharedRef(), Writer);

	TUniquePtr<FHttpServerResponse> Response = FHttpServerResponse::Create(OutText, TEXT("application/json; charset=utf-8"));
	Response->Code = Code;
	OnComplete(MoveTemp(Response));
}

void UUIForgeMCPEditorSubsystem::SendJsonError(const FHttpResultCallback& OnComplete, EHttpServerResponseCodes Code, const FString& ErrorMessage)
{
	TSharedPtr<FJsonObject> ErrObj = MakeShared<FJsonObject>();
	ErrObj->SetBoolField(TEXT("ok"), false);
	ErrObj->SetStringField(TEXT("error"), ErrorMessage);
	SendJsonResponse(OnComplete, Code, ErrObj);
}

bool UUIForgeMCPEditorSubsystem::GuardLoopbackAndLog(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	const FString ReqPath = Request.RelativePath.GetPath();
	if (!IsLoopbackRequest(Request))
	{
		AppendLog(ReqPath, TEXT("403"), TEXT("Rejected non-loopback or cross-origin request"), true, false);
		OnBridgeStateChanged.Broadcast();
		SendJsonError(OnComplete, EHttpServerResponseCodes::Forbidden, TEXT("Forbidden: UI Forge MCP bridge accepts same-origin loopback requests only."));
		return false;
	}

	const UUIForgeEditorSettings* Settings = GetDefault<UUIForgeEditorSettings>();
	if (Settings && Settings->bLogMCPRequests)
	{
		UE_LOG(LogUIForgeStudioEditor, Log, TEXT("MCP Request: %s"), *ReqPath);
	}

	return true;
}

bool UUIForgeMCPEditorSubsystem::ValidateAndBuildOp(UUIForgeThemeDataAsset* Theme, const TSharedPtr<FJsonObject>& RawOp, FUIForgePendingBatchOp& OutOp, FString& OutError) const
{
	if (!IsValid(Theme) || !RawOp.IsValid())
	{
		OutError = TEXT("Invalid theme or op object.");
		return false;
	}

	FString OpType;
	if (!RawOp->TryGetStringField(TEXT("op"), OpType) || OpType.IsEmpty())
	{
		OutError = TEXT("Op missing 'op' field.");
		return false;
	}
	OutOp.OpType = OpType;
	OutOp.Payload = RawOp;

	FString GroupStr = TEXT("Default");
	if (RawOp->TryGetStringField(TEXT("group_name"), GroupStr) && !GroupStr.IsEmpty())
	{
		if (!UIForgeMCPPrivate::IsValidIdentifierName(GroupStr))
		{
			OutError = FString::Printf(TEXT("Invalid 'group_name': %s"), *GroupStr);
			return false;
		}
	}
	OutOp.GroupName = GroupStr.IsEmpty() ? TEXT("Default") : GroupStr;

	if (OpType == TEXT("set_global_settings"))
	{
		const TSharedPtr<FJsonObject>* SettingsObjPtr = nullptr;
		if (!RawOp->TryGetObjectField(TEXT("settings"), SettingsObjPtr) || !SettingsObjPtr || !SettingsObjPtr->IsValid())
		{
			OutError = TEXT("set_global_settings requires 'settings' object.");
			return false;
		}
		const TSharedPtr<FJsonObject>& SObj = *SettingsObjPtr;
		TObjectPtr<UMaterialInterface> DummyMat = nullptr;
		bool bDummy = false;
		if (!UIForgeMCPPrivate::ValidateOptionalMaterialPath(SObj, TEXT("DefaultButtonMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyMat, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(SObj, TEXT("DefaultCardMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyMat, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(SObj, TEXT("DefaultProgressBarMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyMat, bDummy, OutError))
		{
			return false;
		}
		FString GenreStr;
		if (SObj->TryGetStringField(TEXT("GenrePack"), GenreStr) && !GenreStr.IsEmpty())
		{
			EUIForgeGenrePack Parsed;
			if (!UIForgeMCPPrivate::StringToGenrePack(GenreStr, Parsed))
			{
				OutError = FString::Printf(TEXT("Invalid GenrePack '%s'."), *GenreStr);
				return false;
			}
		}
		if (SObj->HasField(TEXT("Default9SliceMargin")))
		{
			FMargin TmpMargin;
			if (!UIForgeMCPPrivate::JsonToMargin(SObj->TryGetField(TEXT("Default9SliceMargin")), TmpMargin))
			{
				OutError = TEXT("Invalid 'Default9SliceMargin'; expected number, [h,v], [l,t,r,b], or {left,top,right,bottom}.");
				return false;
			}
		}
		OutOp.BeforeText = FString::Printf(TEXT("AnimSpeed=%.2f Badge=%s"), Theme->GlobalAnimSpeed, *Theme->DisplayBadge);
		OutOp.AfterText = FString::Printf(TEXT("Update global: %s"), *UIForgeMCPPrivate::SummarizeStyleKeys(SObj));
		OutOp.Summary = FString::Printf(TEXT("set_global_settings (%s)"), *UIForgeMCPPrivate::SummarizeStyleKeys(SObj));
		return true;
	}

	// All remaining ops require a valid element_name
	FString ElemStr;
	if (!RawOp->TryGetStringField(TEXT("element_name"), ElemStr) || !UIForgeMCPPrivate::IsValidIdentifierName(ElemStr))
	{
		OutError = FString::Printf(TEXT("Op '%s' requires a valid 'element_name'."), *OpType);
		return false;
	}
	OutOp.ElementName = ElemStr;
	const FUIForgeElementStyle* Existing = Theme->FindElementStyle(FName(*ElemStr));

	if (OpType == TEXT("set_element_style"))
	{
		const TSharedPtr<FJsonObject>* StyleObjPtr = nullptr;
		if (!RawOp->TryGetObjectField(TEXT("style"), StyleObjPtr) || !StyleObjPtr || !StyleObjPtr->IsValid())
		{
			OutError = TEXT("set_element_style requires 'style' object.");
			return false;
		}
		const TSharedPtr<FJsonObject>& StyleObj = *StyleObjPtr;
		TObjectPtr<UMaterialInterface> DummyMat = nullptr;
		TObjectPtr<UTexture2D> DummyTex = nullptr;
		bool bDummy = false;
		if (!UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("IdleMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyMat, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("HoveredMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyMat, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("PressedMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyMat, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("ActiveMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyMat, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(StyleObj, TEXT("IdleSprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyTex, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(StyleObj, TEXT("HoveredSprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyTex, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(StyleObj, TEXT("PressedSprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyTex, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(StyleObj, TEXT("DisabledSprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyTex, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(StyleObj, TEXT("ActiveSprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyTex, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(StyleObj, TEXT("ActiveHoveredSprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyTex, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(StyleObj, TEXT("ActivePressedSprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyTex, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(StyleObj, TEXT("ActiveDisabledSprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyTex, bDummy, OutError))
		{
			return false;
		}
		auto RequireObjectIfPresent = [&StyleObj, &OutError](const TCHAR* Key) -> const TSharedPtr<FJsonObject>*
		{
			const TSharedPtr<FJsonValue> Field = StyleObj->TryGetField(Key);
			if (!Field.IsValid()) { return nullptr; }
			if (Field->Type != EJson::Object)
			{
				OutError = FString::Printf(TEXT("Field '%s' must be a JSON object."), Key);
				return nullptr;
			}
			const TSharedPtr<FJsonObject>* OutObj = nullptr;
			StyleObj->TryGetObjectField(Key, OutObj);
			return OutObj;
		};
		for (const TCHAR* BlockKey : { TEXT("nine_slice_px"), TEXT("material_fx"), TEXT("audio"), TEXT("accessibility") })
		{
			if (StyleObj->HasField(BlockKey))
			{
				const TSharedPtr<FJsonValue> BlockVal = StyleObj->TryGetField(BlockKey);
				if (!BlockVal.IsValid() || BlockVal->Type != EJson::Object)
				{
					OutError = FString::Printf(TEXT("Field '%s' must be a JSON object."), BlockKey);
					return false;
				}
			}
		}
		if (const TSharedPtr<FJsonObject>* AudioObjPtr = RequireObjectIfPresent(TEXT("audio")))
		{
			TObjectPtr<USoundBase> DummySnd = nullptr;
			if (!UIForgeMCPPrivate::ValidateOptionalSoundPath(*AudioObjPtr, TEXT("HoveredSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummySnd, bDummy, OutError)
				|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(*AudioObjPtr, TEXT("PressedSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummySnd, bDummy, OutError)
				|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(*AudioObjPtr, TEXT("LockedClickSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummySnd, bDummy, OutError))
			{
				return false;
			}
		}
		FString AnchorStr;
		if (StyleObj->TryGetStringField(TEXT("AnchorPreset"), AnchorStr))
		{
			EUIForgeAnchorPreset Preset;
			if (!UIForgeMCPPrivate::StringToAnchorPreset(AnchorStr, Preset))
			{
				OutError = FString::Printf(TEXT("Invalid AnchorPreset '%s'."), *AnchorStr);
				return false;
			}
		}
		FString JustStr;
		if (StyleObj->TryGetStringField(TEXT("TextJustification"), JustStr))
		{
			TEnumAsByte<ETextJustify::Type> Justify;
			if (!UIForgeMCPPrivate::StringToTextJustify(JustStr, Justify))
			{
				OutError = FString::Printf(TEXT("Invalid TextJustification '%s'. Expected Left, Center, or Right."), *JustStr);
				return false;
			}
		}
		for (const TCHAR* VecKey : { TEXT("PositionOffset"), TEXT("SizeOverride"), TEXT("Scale2D") })
		{
			if (StyleObj->HasField(VecKey))
			{
				FVector2D TmpVec = FVector2D::ZeroVector;
				if (!UIForgeMCPPrivate::JsonToVector2D(StyleObj->TryGetField(VecKey), TmpVec, -4096.0f, 4096.0f))
				{
					OutError = FString::Printf(TEXT("Invalid '%s'; expected {x,y} or [x,y]."), VecKey);
					return false;
				}
			}
		}
		for (const TCHAR* ColorKey : { TEXT("TintColor"), TEXT("TextColor"), TEXT("OutlineColor") })
		{
			if (StyleObj->HasField(ColorKey))
			{
				FLinearColor TmpColor = FLinearColor::White;
				if (!UIForgeMCPPrivate::JsonToColor(StyleObj->TryGetField(ColorKey), TmpColor))
				{
					OutError = FString::Printf(TEXT("Invalid '%s'; expected {r,g,b,a} or [r,g,b(,a)]."), ColorKey);
					return false;
				}
			}
		}
		if (StyleObj->HasField(TEXT("SliceMargin")))
		{
			FMargin TmpMargin;
			if (!UIForgeMCPPrivate::JsonToMargin(StyleObj->TryGetField(TEXT("SliceMargin")), TmpMargin))
			{
				OutError = TEXT("Invalid 'SliceMargin'; expected number, [h,v], [l,t,r,b], or {left,top,right,bottom}.");
				return false;
			}
		}
		if (const TSharedPtr<FJsonObject>* MatFXObjPtr = RequireObjectIfPresent(TEXT("material_fx")))
		{
			if ((*MatFXObjPtr)->HasField(TEXT("TintColor")))
			{
				FLinearColor TmpColor = FLinearColor::White;
				if (!UIForgeMCPPrivate::JsonToColor((*MatFXObjPtr)->TryGetField(TEXT("TintColor")), TmpColor))
				{
					OutError = TEXT("Invalid 'material_fx.TintColor'; expected {r,g,b,a} or [r,g,b(,a)].");
					return false;
				}
			}
		}
		if (const TSharedPtr<FJsonObject>* AccObjPtr = RequireObjectIfPresent(TEXT("accessibility")))
		{
			if ((*AccObjPtr)->HasField(TEXT("FocusRingColor")))
			{
				FLinearColor TmpColor = FLinearColor::White;
				if (!UIForgeMCPPrivate::JsonToColor((*AccObjPtr)->TryGetField(TEXT("FocusRingColor")), TmpColor))
				{
					OutError = TEXT("Invalid 'accessibility.FocusRingColor'; expected {r,g,b,a} or [r,g,b(,a)].");
					return false;
				}
			}
		}
		OutOp.BeforeText = Existing
			? FString::Printf(TEXT("Offset(%.0f,%.0f) Size(%.0f,%.0f) FX=%d"), Existing->PositionOffset.X, Existing->PositionOffset.Y, Existing->SizeOverride.X, Existing->SizeOverride.Y, Existing->FXLayers.Num())
			: TEXT("<new element>");
		OutOp.AfterText = FString::Printf(TEXT("Set fields: %s"), *UIForgeMCPPrivate::SummarizeStyleKeys(StyleObj));
		OutOp.Summary = FString::Printf(TEXT("set_element_style %s (%s)"), *ElemStr, *UIForgeMCPPrivate::SummarizeStyleKeys(StyleObj));
		return true;
	}

	if (OpType == TEXT("add_fx_layer"))
	{
		const TSharedPtr<FJsonObject>* LayerObjPtr = nullptr;
		if (!RawOp->TryGetObjectField(TEXT("layer"), LayerObjPtr) || !LayerObjPtr || !LayerObjPtr->IsValid())
		{
			OutError = TEXT("add_fx_layer requires 'layer' object.");
			return false;
		}
		const TSharedPtr<FJsonObject>& LObj = *LayerObjPtr;
		FString LayerName;
		if (!LObj->TryGetStringField(TEXT("LayerName"), LayerName) || !UIForgeMCPPrivate::IsValidIdentifierName(LayerName))
		{
			OutError = TEXT("add_fx_layer requires valid 'LayerName'.");
			return false;
		}
		FString TypeStr;
		if (LObj->TryGetStringField(TEXT("LayerType"), TypeStr) && !TypeStr.IsEmpty())
		{
			EUIForgeFXLayerType ParsedType;
			if (!FUIForgePresetCatalog::StringToFXLayerType(TypeStr, ParsedType))
			{
				OutError = FString::Printf(TEXT("Invalid LayerType '%s'."), *TypeStr);
				return false;
			}
		}
		FString BlendStr;
		if (LObj->TryGetStringField(TEXT("BlendMode"), BlendStr) && !BlendStr.IsEmpty())
		{
			EUIForgeFXBlendMode ParsedBlend;
			if (!FUIForgePresetCatalog::StringToFXBlendMode(BlendStr, ParsedBlend))
			{
				OutError = FString::Printf(TEXT("Invalid BlendMode '%s'."), *BlendStr);
				return false;
			}
		}
		TObjectPtr<UMaterialInterface> DummyMat = nullptr;
		TObjectPtr<UTexture2D> DummyTex = nullptr;
		bool bDummy = false;
		if (!UIForgeMCPPrivate::ValidateOptionalMaterialPath(LObj, TEXT("Material"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyMat, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(LObj, TEXT("Sprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyTex, bDummy, OutError))
		{
			return false;
		}
		if (LObj->HasField(TEXT("TintColor")))
		{
			FLinearColor TmpColor = FLinearColor::White;
			if (!UIForgeMCPPrivate::JsonToColor(LObj->TryGetField(TEXT("TintColor")), TmpColor))
			{
				OutError = TEXT("Invalid FX layer 'TintColor'; expected {r,g,b,a} or [r,g,b(,a)].");
				return false;
			}
		}
		if (LObj->HasField(TEXT("CustomMotionRecipe")))
		{
			const TSharedPtr<FJsonObject>* RecipeObjPtr = nullptr;
			if (!LObj->TryGetObjectField(TEXT("CustomMotionRecipe"), RecipeObjPtr) || !RecipeObjPtr || !RecipeObjPtr->IsValid())
			{
				OutError = TEXT("FX layer 'CustomMotionRecipe' must be a JSON object.");
				return false;
			}
			FString RecipeJson;
			TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&RecipeJson);
			FJsonSerializer::Serialize(RecipeObjPtr->ToSharedRef(), Writer);
			TArray<FUIForgeCustomMotionRecipe> ParsedRecipes;
			if (!FUIForgePresetCatalog::ParseCustomMotionPresetsJson(RecipeJson, ParsedRecipes, OutError))
			{
				return false;
			}
		}
		if (Existing)
		{
			const FName NewLayerFName(*LayerName);
			bool bReplacesExisting = false;
			for (const FUIForgeFXLayer& EL : Existing->FXLayers)
			{
				if (EL.LayerName == NewLayerFName)
				{
					bReplacesExisting = true;
					break;
				}
			}
			if (!bReplacesExisting && Existing->FXLayers.Num() >= UIForgeMCPPrivate::MaxFXLayersPerElement)
			{
				OutError = FString::Printf(TEXT("Element '%s' already has max %d FX layers."), *ElemStr, UIForgeMCPPrivate::MaxFXLayersPerElement);
				return false;
			}
		}
		OutOp.BeforeText = FString::Printf(TEXT("FXLayers=%d"), Existing ? Existing->FXLayers.Num() : 0);
		OutOp.AfterText = FString::Printf(TEXT("Add/Update layer '%s'"), *LayerName);
		OutOp.Summary = FString::Printf(TEXT("add_fx_layer %s -> '%s'"), *ElemStr, *LayerName);
		return true;
	}

	if (OpType == TEXT("remove_fx_layer"))
	{
		FString LayerName;
		if (!RawOp->TryGetStringField(TEXT("layer_name"), LayerName) || !UIForgeMCPPrivate::IsValidIdentifierName(LayerName))
		{
			OutError = TEXT("remove_fx_layer requires valid 'layer_name'.");
			return false;
		}
		OutOp.BeforeText = FString::Printf(TEXT("FXLayers=%d"), Existing ? Existing->FXLayers.Num() : 0);
		OutOp.AfterText = FString::Printf(TEXT("Remove layer '%s'"), *LayerName);
		OutOp.Summary = FString::Printf(TEXT("remove_fx_layer %s -> '%s'"), *ElemStr, *LayerName);
		return true;
	}

	if (OpType == TEXT("clear_fx_layers"))
	{
		OutOp.BeforeText = FString::Printf(TEXT("FXLayers=%d"), Existing ? Existing->FXLayers.Num() : 0);
		OutOp.AfterText = TEXT("FXLayers=0");
		OutOp.Summary = FString::Printf(TEXT("clear_fx_layers %s"), *ElemStr);
		return true;
	}

	if (OpType == TEXT("apply_quick_preset"))
	{
		FString PresetId;
		if (!RawOp->TryGetStringField(TEXT("preset_id"), PresetId) || !UIForgeMCPPrivate::IsValidIdentifierName(PresetId))
		{
			OutError = TEXT("apply_quick_preset requires valid 'preset_id'.");
			return false;
		}
		bool bFound = false;
		for (const FUIForgeQuickPreset& P : FUIForgePresetCatalog::GetQuickPresets())
		{
			if (P.PresetId == FName(*PresetId))
			{
				bFound = true;
				break;
			}
		}
		if (!bFound)
		{
			OutError = FString::Printf(TEXT("Unknown preset_id '%s'."), *PresetId);
			return false;
		}
		OutOp.BeforeText = Existing ? FString::Printf(TEXT("FXLayers=%d"), Existing->FXLayers.Num()) : TEXT("<new element>");
		OutOp.AfterText = FString::Printf(TEXT("Apply quick preset '%s'"), *PresetId);
		OutOp.Summary = FString::Printf(TEXT("apply_quick_preset %s -> '%s'"), *ElemStr, *PresetId);
		return true;
	}

	OutError = FString::Printf(TEXT("Unsupported op type '%s'."), *OpType);
	return false;
}

bool UUIForgeMCPEditorSubsystem::ApplyValidatedOpToTheme(UUIForgeThemeDataAsset* Theme, const FUIForgePendingBatchOp& Op, FString& OutError) const
{
	if (!IsValid(Theme) || !Op.Payload.IsValid())
	{
		OutError = TEXT("Invalid theme or op payload.");
		return false;
	}

	const FName GroupName = Op.GroupName.IsEmpty() ? FName(TEXT("Default")) : FName(*Op.GroupName);

	if (Op.OpType == TEXT("set_global_settings"))
	{
		const TSharedPtr<FJsonObject>* SObjPtr = nullptr;
		if (!Op.Payload->TryGetObjectField(TEXT("settings"), SObjPtr) || !SObjPtr || !SObjPtr->IsValid())
		{
			OutError = TEXT("Missing settings object.");
			return false;
		}
		const TSharedPtr<FJsonObject>& SettingsObj = *SObjPtr;
		TObjectPtr<UMaterialInterface> BtnMat = nullptr, CardMat = nullptr, BarMat = nullptr;
		bool bSetBtn = false, bSetCard = false, bSetBar = false;
		if (!UIForgeMCPPrivate::ValidateOptionalMaterialPath(SettingsObj, TEXT("DefaultButtonMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, BtnMat, bSetBtn, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(SettingsObj, TEXT("DefaultCardMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, CardMat, bSetCard, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(SettingsObj, TEXT("DefaultProgressBarMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, BarMat, bSetBar, OutError))
		{
			return false;
		}
		bool bVal = false;
		double NumVal = 0.0;
		FString StrVal;
		if (SettingsObj->TryGetStringField(TEXT("GenrePack"), StrVal))
		{
			EUIForgeGenrePack G;
			if (UIForgeMCPPrivate::StringToGenrePack(StrVal, G)) { Theme->GenrePack = G; }
		}
		if (SettingsObj->TryGetStringField(TEXT("DisplayBadge"), StrVal))
		{
			Theme->DisplayBadge = StrVal.Left(24);
		}
		if (SettingsObj->TryGetBoolField(TEXT("bPreferSpritesOverMaterials"), bVal)) { Theme->bPreferSpritesOverMaterials = bVal; }
		if (SettingsObj->TryGetBoolField(TEXT("bEnableMaterialAnimations"), bVal)) { Theme->bEnableMaterialAnimations = bVal; }
		if (SettingsObj->TryGetNumberField(TEXT("GlobalAnimSpeed"), NumVal)) { Theme->GlobalAnimSpeed = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Theme->GlobalAnimSpeed, 0.0f, 4.0f); }
		if (SettingsObj->TryGetBoolField(TEXT("bEnableHoverPressJuice"), bVal)) { Theme->bEnableHoverPressJuice = bVal; }
		if (SettingsObj->TryGetNumberField(TEXT("DefaultHoverScale"), NumVal)) { Theme->DefaultHoverScale = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Theme->DefaultHoverScale, 0.85f, 1.35f); }
		if (SettingsObj->TryGetNumberField(TEXT("DefaultPressScale"), NumVal)) { Theme->DefaultPressScale = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Theme->DefaultPressScale, 0.65f, 1.05f); }
		if (SettingsObj->TryGetNumberField(TEXT("JuiceInterpSpeed"), NumVal)) { Theme->JuiceInterpSpeed = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Theme->JuiceInterpSpeed, 1.0f, 60.0f); }
		if (SettingsObj->HasField(TEXT("Default9SliceMargin")) && !UIForgeMCPPrivate::JsonToMargin(SettingsObj->TryGetField(TEXT("Default9SliceMargin")), Theme->Default9SliceMargin))
		{
			OutError = TEXT("Invalid 'Default9SliceMargin'.");
			return false;
		}
		if (bSetBtn) { Theme->DefaultButtonMaterial = BtnMat; }
		if (bSetCard) { Theme->DefaultCardMaterial = CardMat; }
		if (bSetBar) { Theme->DefaultProgressBarMaterial = BarMat; }
		return true;
	}

	FUIForgeElementStyle* StylePtr = Theme->FindOrAddElementStyle(GroupName, FName(*Op.ElementName));
	if (!StylePtr)
	{
		OutError = TEXT("element_name resolved to NAME_None.");
		return false;
	}
	FUIForgeElementStyle& Style = *StylePtr;

	if (Op.OpType == TEXT("set_element_style"))
	{
		const TSharedPtr<FJsonObject>* StyleObjPtr = nullptr;
		if (!Op.Payload->TryGetObjectField(TEXT("style"), StyleObjPtr) || !StyleObjPtr || !StyleObjPtr->IsValid())
		{
			OutError = TEXT("Missing style object.");
			return false;
		}
		const TSharedPtr<FJsonObject>& StyleObj = *StyleObjPtr;
		TObjectPtr<UMaterialInterface> NewIdleMat = nullptr, NewHoveredMat = nullptr, NewPressedMat = nullptr, NewActiveMat = nullptr;
		TObjectPtr<UTexture2D> NewIdleSprite = nullptr, NewHoveredSprite = nullptr, NewPressedSprite = nullptr, NewDisabledSprite = nullptr;
		TObjectPtr<UTexture2D> NewActiveSprite = nullptr, NewActiveHoveredSprite = nullptr, NewActivePressedSprite = nullptr, NewActiveDisabledSprite = nullptr;
		bool bSetIM = false, bSetHM = false, bSetPM = false, bSetAM = false;
		bool bSetIS = false, bSetHS = false, bSetPS = false, bSetDS = false;
		bool bSetAS = false, bSetAHS = false, bSetAPS = false, bSetADS = false;
		if (!UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("IdleMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewIdleMat, bSetIM, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("HoveredMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewHoveredMat, bSetHM, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("PressedMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewPressedMat, bSetPM, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("ActiveMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewActiveMat, bSetAM, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(StyleObj, TEXT("IdleSprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewIdleSprite, bSetIS, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(StyleObj, TEXT("HoveredSprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewHoveredSprite, bSetHS, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(StyleObj, TEXT("PressedSprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewPressedSprite, bSetPS, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(StyleObj, TEXT("DisabledSprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewDisabledSprite, bSetDS, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(StyleObj, TEXT("ActiveSprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewActiveSprite, bSetAS, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(StyleObj, TEXT("ActiveHoveredSprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewActiveHoveredSprite, bSetAHS, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(StyleObj, TEXT("ActivePressedSprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewActivePressedSprite, bSetAPS, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(StyleObj, TEXT("ActiveDisabledSprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewActiveDisabledSprite, bSetADS, OutError))
		{
			return false;
		}

		bool bVal = false;
		double NumVal = 0.0;
		FString StrVal;
		if (StyleObj->TryGetBoolField(TEXT("bVisible"), bVal)) { Style.bVisible = bVal; }
		if (StyleObj->TryGetBoolField(TEXT("bOverrideAnchor"), bVal)) { Style.bOverrideAnchor = bVal; }
		if (StyleObj->TryGetStringField(TEXT("AnchorPreset"), StrVal))
		{
			EUIForgeAnchorPreset Preset;
			if (UIForgeMCPPrivate::StringToAnchorPreset(StrVal, Preset)) { Style.AnchorPreset = Preset; }
		}
		if (StyleObj->HasField(TEXT("PositionOffset")) && !UIForgeMCPPrivate::JsonToVector2D(StyleObj->TryGetField(TEXT("PositionOffset")), Style.PositionOffset, -4000.0f, 4000.0f)) { OutError = TEXT("Invalid 'PositionOffset'."); return false; }
		if (StyleObj->HasField(TEXT("SizeOverride")) && !UIForgeMCPPrivate::JsonToVector2D(StyleObj->TryGetField(TEXT("SizeOverride")), Style.SizeOverride, 0.0f, 4096.0f)) { OutError = TEXT("Invalid 'SizeOverride'."); return false; }
		if (StyleObj->HasField(TEXT("Scale2D")) && !UIForgeMCPPrivate::JsonToVector2D(StyleObj->TryGetField(TEXT("Scale2D")), Style.Scale2D, 0.1f, 4.0f)) { OutError = TEXT("Invalid 'Scale2D'."); return false; }
		if (StyleObj->TryGetNumberField(TEXT("RotationAngle"), NumVal)) { Style.RotationAngle = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.RotationAngle, -360.0f, 360.0f); }
		if (StyleObj->TryGetBoolField(TEXT("bOverrideZOrder"), bVal)) { Style.bOverrideZOrder = bVal; }
		if (StyleObj->TryGetNumberField(TEXT("ZOrder"), NumVal)) { Style.ZOrder = FMath::RoundToInt(UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, static_cast<float>(Style.ZOrder), -100.0f, 1000.0f)); }
		if (StyleObj->TryGetBoolField(TEXT("bAllowOverhang"), bVal)) { Style.bAllowOverhang = bVal; }
		if (StyleObj->HasField(TEXT("TintColor")) && !UIForgeMCPPrivate::JsonToColor(StyleObj->TryGetField(TEXT("TintColor")), Style.TintColor)) { OutError = TEXT("Invalid 'TintColor'."); return false; }
		if (StyleObj->TryGetNumberField(TEXT("HueShift"), NumVal)) { Style.HueShift = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.HueShift, -180.0f, 180.0f); }
		if (StyleObj->TryGetNumberField(TEXT("Saturation"), NumVal)) { Style.Saturation = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.Saturation, 0.0f, 2.0f); }
		if (StyleObj->TryGetNumberField(TEXT("Brightness"), NumVal)) { Style.Brightness = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.Brightness, 0.2f, 2.0f); }
		if (bSetIS) { Style.IdleSprite = NewIdleSprite; }
		if (bSetHS) { Style.HoveredSprite = NewHoveredSprite; }
		if (bSetPS) { Style.PressedSprite = NewPressedSprite; }
		if (bSetDS) { Style.DisabledSprite = NewDisabledSprite; }
		if (bSetAS) { Style.ActiveSprite = NewActiveSprite; }
		if (bSetAHS) { Style.ActiveHoveredSprite = NewActiveHoveredSprite; }
		if (bSetAPS) { Style.ActivePressedSprite = NewActivePressedSprite; }
		if (bSetADS) { Style.ActiveDisabledSprite = NewActiveDisabledSprite; }
		if (StyleObj->TryGetBoolField(TEXT("bUse9Slice"), bVal)) { Style.bUse9Slice = bVal; }
		if (StyleObj->TryGetBoolField(TEXT("bUseGlobalSliceMargin"), bVal)) { Style.bUseGlobalSliceMargin = bVal; }
		if (StyleObj->HasField(TEXT("SliceMargin")) && !UIForgeMCPPrivate::JsonToMargin(StyleObj->TryGetField(TEXT("SliceMargin")), Style.SliceMargin)) { OutError = TEXT("Invalid 'SliceMargin'."); return false; }
		if (bSetIM) { Style.IdleMaterial = NewIdleMat; }
		if (bSetHM) { Style.HoveredMaterial = NewHoveredMat; }
		if (bSetPM) { Style.PressedMaterial = NewPressedMat; }
		if (bSetAM) { Style.ActiveMaterial = NewActiveMat; }
		if (StyleObj->TryGetBoolField(TEXT("bEnableMaterialAnimation"), bVal)) { Style.bEnableMaterialAnimation = bVal; }
		if (StyleObj->TryGetNumberField(TEXT("AnimSpeedMultiplier"), NumVal)) { Style.AnimSpeedMultiplier = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.AnimSpeedMultiplier, 0.0f, 4.0f); }
		if (StyleObj->TryGetBoolField(TEXT("bOverrideShaderFX"), bVal)) { Style.bOverrideShaderFX = bVal; }
		if (StyleObj->TryGetNumberField(TEXT("WaveAmplitude"), NumVal)) { Style.WaveAmplitude = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.WaveAmplitude, 0.0f, 0.25f); }
		if (StyleObj->TryGetNumberField(TEXT("GlowIntensity"), NumVal)) { Style.GlowIntensity = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.GlowIntensity, 0.0f, 5.0f); }
		if (StyleObj->TryGetBoolField(TEXT("bLocked"), bVal)) { Style.bLocked = bVal; }
		if (StyleObj->TryGetBoolField(TEXT("bOverrideJuice"), bVal)) { Style.bOverrideJuice = bVal; }
		if (StyleObj->TryGetNumberField(TEXT("HoverScale"), NumVal)) { Style.HoverScale = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.HoverScale, 0.85f, 1.35f); }
		if (StyleObj->TryGetNumberField(TEXT("PressScale"), NumVal)) { Style.PressScale = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.PressScale, 0.65f, 1.05f); }
		if (StyleObj->TryGetNumberField(TEXT("IdlePulseAmplitude"), NumVal)) { Style.IdlePulseAmplitude = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.IdlePulseAmplitude, 0.0f, 0.25f); }
		if (StyleObj->TryGetNumberField(TEXT("IdlePulseSpeed"), NumVal)) { Style.IdlePulseSpeed = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.IdlePulseSpeed, 0.0f, 15.0f); }
		if (StyleObj->TryGetBoolField(TEXT("bOverrideText"), bVal)) { Style.bOverrideText = bVal; }
		if (StyleObj->TryGetStringField(TEXT("TextOverride"), StrVal)) { Style.TextOverride = FText::FromString(StrVal.Left(512)); }
		if (StyleObj->TryGetBoolField(TEXT("bOverrideTextColor"), bVal)) { Style.bOverrideTextColor = bVal; }
		if (StyleObj->HasField(TEXT("TextColor")) && !UIForgeMCPPrivate::JsonToColor(StyleObj->TryGetField(TEXT("TextColor")), Style.TextColor)) { OutError = TEXT("Invalid 'TextColor'."); return false; }
		if (StyleObj->TryGetBoolField(TEXT("bOverrideFontSize"), bVal)) { Style.bOverrideFontSize = bVal; }
		if (StyleObj->TryGetNumberField(TEXT("FontSize"), NumVal)) { Style.FontSize = FMath::RoundToInt(UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, static_cast<float>(Style.FontSize), 6.0f, 140.0f)); }
		if (StyleObj->TryGetBoolField(TEXT("bOverrideTextOutline"), bVal)) { Style.bOverrideTextOutline = bVal; }
		if (StyleObj->TryGetNumberField(TEXT("OutlineSize"), NumVal)) { Style.OutlineSize = FMath::RoundToInt(UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, static_cast<float>(Style.OutlineSize), 0.0f, 12.0f)); }
		if (StyleObj->HasField(TEXT("OutlineColor")) && !UIForgeMCPPrivate::JsonToColor(StyleObj->TryGetField(TEXT("OutlineColor")), Style.OutlineColor)) { OutError = TEXT("Invalid 'OutlineColor'."); return false; }
		if (StyleObj->TryGetBoolField(TEXT("bOverrideJustification"), bVal)) { Style.bOverrideJustification = bVal; }
		if (StyleObj->TryGetStringField(TEXT("TextJustification"), StrVal))
		{
			TEnumAsByte<ETextJustify::Type> Justify;
			if (!UIForgeMCPPrivate::StringToTextJustify(StrVal, Justify)) { OutError = TEXT("Invalid 'TextJustification'."); return false; }
			Style.TextJustification = Justify;
		}

		// Nested blocks: nine_slice_px, material_fx, audio, accessibility
		const TSharedPtr<FJsonObject>* NineSlicePxPtr = nullptr;
		if (StyleObj->TryGetObjectField(TEXT("nine_slice_px"), NineSlicePxPtr) && NineSlicePxPtr && NineSlicePxPtr->IsValid())
		{
			const TSharedPtr<FJsonObject>& NSObj = *NineSlicePxPtr;
			if (NSObj->TryGetBoolField(TEXT("enabled"), bVal))
			{
				Style.bUsePixelSliceMargin = bVal;
				if (bVal) { Style.bUse9Slice = true; }
			}
			if (NSObj->TryGetNumberField(TEXT("left_px"), NumVal))   { Style.SliceMarginPx.Left = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.SliceMarginPx.Left, 0.0f, 2048.0f); }
			if (NSObj->TryGetNumberField(TEXT("top_px"), NumVal))    { Style.SliceMarginPx.Top = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.SliceMarginPx.Top, 0.0f, 2048.0f); }
			if (NSObj->TryGetNumberField(TEXT("right_px"), NumVal))  { Style.SliceMarginPx.Right = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.SliceMarginPx.Right, 0.0f, 2048.0f); }
			if (NSObj->TryGetNumberField(TEXT("bottom_px"), NumVal)) { Style.SliceMarginPx.Bottom = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.SliceMarginPx.Bottom, 0.0f, 2048.0f); }
		}

		const TSharedPtr<FJsonObject>* MatFXPtr = nullptr;
		if (StyleObj->TryGetObjectField(TEXT("material_fx"), MatFXPtr) && MatFXPtr && MatFXPtr->IsValid())
		{
			const TSharedPtr<FJsonObject>& FXObj = *MatFXPtr;
			if (FXObj->TryGetBoolField(TEXT("enabled"), bVal)) { Style.bUseProceduralFX = bVal; }
			if (FXObj->TryGetNumberField(TEXT("WaveAmplitude"), NumVal))   { Style.ProceduralFX.WaveAmplitude = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.ProceduralFX.WaveAmplitude, 0.0f, 0.25f); }
			if (FXObj->TryGetNumberField(TEXT("LiquidSpeed"), NumVal))     { Style.ProceduralFX.LiquidSpeed = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.ProceduralFX.LiquidSpeed, 0.0f, 8.0f); }
			if (FXObj->TryGetNumberField(TEXT("GlowIntensity"), NumVal))   { Style.ProceduralFX.GlowIntensity = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.ProceduralFX.GlowIntensity, 0.0f, 5.0f); }
			if (FXObj->TryGetNumberField(TEXT("FrothDensity"), NumVal))    { Style.ProceduralFX.FrothDensity = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.ProceduralFX.FrothDensity, 0.0f, 2.0f); }
			if (FXObj->TryGetNumberField(TEXT("BorderThickness"), NumVal)) { Style.ProceduralFX.BorderThickness = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.ProceduralFX.BorderThickness, 0.0f, 12.0f); }
			if (FXObj->TryGetNumberField(TEXT("BevelRadius"), NumVal))     { Style.ProceduralFX.BevelRadius = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.ProceduralFX.BevelRadius, 0.0f, 64.0f); }
			if (FXObj->HasField(TEXT("TintColor")) && !UIForgeMCPPrivate::JsonToColor(FXObj->TryGetField(TEXT("TintColor")), Style.ProceduralFX.TintColor)) { OutError = TEXT("Invalid 'material_fx.TintColor'."); return false; }
		}

		const TSharedPtr<FJsonObject>* AudioPtr = nullptr;
		if (StyleObj->TryGetObjectField(TEXT("audio"), AudioPtr) && AudioPtr && AudioPtr->IsValid())
		{
			const TSharedPtr<FJsonObject>& AObj = *AudioPtr;
			TObjectPtr<USoundBase> NewHoverSnd = nullptr, NewPressSnd = nullptr, NewLockSnd = nullptr;
			bool bSetHSnd = false, bSetPSnd = false, bSetLSnd = false;
			if (!UIForgeMCPPrivate::ValidateOptionalSoundPath(AObj, TEXT("HoveredSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewHoverSnd, bSetHSnd, OutError)
				|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(AObj, TEXT("PressedSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewPressSnd, bSetPSnd, OutError)
				|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(AObj, TEXT("LockedClickSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewLockSnd, bSetLSnd, OutError))
			{
				return false;
			}
			if (bSetHSnd) { Style.HoveredSound = NewHoverSnd; }
			if (bSetPSnd) { Style.PressedSound = NewPressSnd; }
			if (bSetLSnd) { Style.LockedClickSound = NewLockSnd; }
		}

		const TSharedPtr<FJsonObject>* AccessPtr = nullptr;
		if (StyleObj->TryGetObjectField(TEXT("accessibility"), AccessPtr) && AccessPtr && AccessPtr->IsValid())
		{
			const TSharedPtr<FJsonObject>& AccObj = *AccessPtr;
			if (AccObj->TryGetBoolField(TEXT("bEnableFocusRing"), bVal)) { Style.bEnableFocusRing = bVal; }
			if (AccObj->HasField(TEXT("FocusRingColor")) && !UIForgeMCPPrivate::JsonToColor(AccObj->TryGetField(TEXT("FocusRingColor")), Style.FocusRingColor)) { OutError = TEXT("Invalid 'accessibility.FocusRingColor'."); return false; }
			if (AccObj->TryGetBoolField(TEXT("bEnableDoubleTapGuard"), bVal)) { Style.bEnableDoubleTapGuard = bVal; }
			if (AccObj->TryGetNumberField(TEXT("DoubleTapCooldownSec"), NumVal)) { Style.DoubleTapCooldownSec = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.DoubleTapCooldownSec, 0.05f, 2.0f); }
			if (AccObj->TryGetBoolField(TEXT("bAutoWrapText"), bVal)) { Style.bAutoWrapText = bVal; }
			if (AccObj->TryGetBoolField(TEXT("bAutoShrinkText"), bVal)) { Style.bAutoShrinkText = bVal; }
		}
		return true;
	}

	if (Op.OpType == TEXT("add_fx_layer"))
	{
		const TSharedPtr<FJsonObject>* LObjPtr = nullptr;
		if (!Op.Payload->TryGetObjectField(TEXT("layer"), LObjPtr) || !LObjPtr || !LObjPtr->IsValid())
		{
			OutError = TEXT("Missing layer object.");
			return false;
		}
		const TSharedPtr<FJsonObject>& LObj = *LObjPtr;
		FString LayerNameStr;
		LObj->TryGetStringField(TEXT("LayerName"), LayerNameStr);
		const FName LayerName(*LayerNameStr);

		FUIForgeFXLayer* TargetLayer = nullptr;
		for (FUIForgeFXLayer& Existing : Style.FXLayers)
		{
			if (Existing.LayerName == LayerName)
			{
				TargetLayer = &Existing;
				break;
			}
		}
		if (!TargetLayer)
		{
			if (Style.FXLayers.Num() >= UIForgeMCPPrivate::MaxFXLayersPerElement)
			{
				OutError = FString::Printf(TEXT("Element '%s' already has max %d FX layers."), *Op.ElementName, UIForgeMCPPrivate::MaxFXLayersPerElement);
				return false;
			}
			TargetLayer = &Style.FXLayers.AddDefaulted_GetRef();
			TargetLayer->LayerName = LayerName;
		}

		bool bVal = false;
		double NumVal = 0.0;
		FString StrVal;
		if (LObj->TryGetBoolField(TEXT("bEnabled"), bVal)) { TargetLayer->bEnabled = bVal; }
		if (LObj->TryGetStringField(TEXT("LayerType"), StrVal)) { FUIForgePresetCatalog::StringToFXLayerType(StrVal, TargetLayer->LayerType); }
		if (LObj->TryGetStringField(TEXT("BlendMode"), StrVal)) { FUIForgePresetCatalog::StringToFXBlendMode(StrVal, TargetLayer->BlendMode); }
		if (LObj->TryGetNumberField(TEXT("Opacity"), NumVal)) { TargetLayer->Opacity = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, TargetLayer->Opacity, 0.0f, 1.0f); }
		if (LObj->TryGetNumberField(TEXT("Speed"), NumVal)) { TargetLayer->Speed = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, TargetLayer->Speed, 0.0f, 8.0f); }
		if (LObj->TryGetNumberField(TEXT("Intensity"), NumVal)) { TargetLayer->Intensity = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, TargetLayer->Intensity, 0.0f, 5.0f); }
		if (LObj->HasField(TEXT("TintColor")) && !UIForgeMCPPrivate::JsonToColor(LObj->TryGetField(TEXT("TintColor")), TargetLayer->TintColor)) { OutError = TEXT("Invalid FX layer 'TintColor'."); return false; }
		if (LObj->TryGetNumberField(TEXT("ZOffset"), NumVal)) { TargetLayer->ZOffset = FMath::RoundToInt(UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, static_cast<float>(TargetLayer->ZOffset), -10.0f, 50.0f)); }
		if (LObj->HasField(TEXT("CustomMotionRecipe")))
		{
			const TSharedPtr<FJsonObject>* RecipeObjPtr = nullptr;
			if (!LObj->TryGetObjectField(TEXT("CustomMotionRecipe"), RecipeObjPtr) || !RecipeObjPtr || !RecipeObjPtr->IsValid())
			{
				OutError = TEXT("FX layer 'CustomMotionRecipe' must be a JSON object.");
				return false;
			}
			FString RecipeJson;
			TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&RecipeJson);
			FJsonSerializer::Serialize(RecipeObjPtr->ToSharedRef(), Writer);
			TArray<FUIForgeCustomMotionRecipe> ParsedRecipes;
			if (!FUIForgePresetCatalog::ParseCustomMotionPresetsJson(RecipeJson, ParsedRecipes, OutError) || ParsedRecipes.Num() == 0)
			{
				return false;
			}
			TargetLayer->CustomMotionRecipe = ParsedRecipes[0];
			TargetLayer->LayerType = EUIForgeFXLayerType::CustomMotion;
		}

		TObjectPtr<UMaterialInterface> LayerMat = nullptr;
		TObjectPtr<UTexture2D> LayerTex = nullptr;
		bool bSetMat = false, bSetTex = false;
		if (!UIForgeMCPPrivate::ValidateOptionalMaterialPath(LObj, TEXT("Material"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, LayerMat, bSetMat, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalTexturePath(LObj, TEXT("Sprite"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, LayerTex, bSetTex, OutError))
		{
			return false;
		}
		if (bSetMat) { TargetLayer->Material = LayerMat; }
		if (bSetTex) { TargetLayer->Sprite = LayerTex; }
		return true;
	}

	if (Op.OpType == TEXT("remove_fx_layer"))
	{
		FString LayerNameStr;
		Op.Payload->TryGetStringField(TEXT("layer_name"), LayerNameStr);
		const FName TargetName(*LayerNameStr);
		Style.FXLayers.RemoveAll([TargetName](const FUIForgeFXLayer& L) { return L.LayerName == TargetName; });
		return true;
	}

	if (Op.OpType == TEXT("clear_fx_layers"))
	{
		Style.FXLayers.Reset();
		return true;
	}

	if (Op.OpType == TEXT("apply_quick_preset"))
	{
		FString PresetId;
		Op.Payload->TryGetStringField(TEXT("preset_id"), PresetId);
		FString Summary;
		if (!FUIForgePresetCatalog::ApplyQuickPresetToStyle(Style, FName(*PresetId), Summary))
		{
			OutError = Summary;
			return false;
		}
		return true;
	}

	OutError = FString::Printf(TEXT("Unsupported op type '%s'."), *Op.OpType);
	return false;
}

bool UUIForgeMCPEditorSubsystem::HandlePing(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("plugin"), TEXT("UIForgeStudio"));
	Resp->SetStringField(TEXT("version"), TEXT("2.8.0"));
	Resp->SetStringField(TEXT("engine"), TEXT("5.5"));
	Resp->SetNumberField(TEXT("port"), BoundPort);
	Resp->SetBoolField(TEXT("has_pending_batch"), HasPendingBatch());
	Resp->SetNumberField(TEXT("pending_op_count"), PendingBatchOps.Num());
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleCatalog(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	// Populate plugin asset caches once (zero per-request full AssetRegistry rescan).
	if (!bCatalogCacheValid)
	{
		FUIForgePresetCatalog::DiscoverMaterialsByScope(EUIForgeAssetScope::Plugin, CachedCatalogMaterials, 120);
		FUIForgePresetCatalog::DiscoverTexturesByScope(EUIForgeAssetScope::Plugin, CachedCatalogTextures, 120);

		IAssetRegistry& AssetRegistry = FAssetRegistryModule::GetRegistry();
		FARFilter ThemeFilter;
		ThemeFilter.ClassPaths.Add(UUIForgeThemeDataAsset::StaticClass()->GetClassPathName());
		ThemeFilter.bRecursiveClasses = true;
		ThemeFilter.PackagePaths.Add(TEXT("/UIForgeStudio"));
		ThemeFilter.PackagePaths.Add(TEXT("/Game"));
		ThemeFilter.bRecursivePaths = true;
		TArray<FAssetData> ThemeAssets;
		AssetRegistry.GetAssets(ThemeFilter, ThemeAssets);
		CachedCatalogThemeCount = ThemeAssets.Num();
		bCatalogCacheValid = true;
	}

	const TArray<FUIForgeQuickPreset>& QuickPresets = FUIForgePresetCatalog::GetQuickPresets();
	const TArray<FUIForgeFXLayerPreset>& FXLayers = FUIForgePresetCatalog::GetFXLayerPresets();

	TSharedPtr<FJsonObject> CountsObj = MakeShared<FJsonObject>();
	CountsObj->SetNumberField(TEXT("themes"), CachedCatalogThemeCount);
	CountsObj->SetNumberField(TEXT("plugin_materials"), CachedCatalogMaterials.Num());
	CountsObj->SetNumberField(TEXT("plugin_textures"), CachedCatalogTextures.Num());
	CountsObj->SetNumberField(TEXT("quick_presets"), QuickPresets.Num());
	CountsObj->SetNumberField(TEXT("fx_layer_presets"), FXLayers.Num());

	auto MakeRoute = [](const TCHAR* Method, const TCHAR* Path, const TCHAR* Summary) -> TSharedPtr<FJsonValue>
	{
		TSharedPtr<FJsonObject> R = MakeShared<FJsonObject>();
		R->SetStringField(TEXT("method"), Method);
		R->SetStringField(TEXT("path"), Path);
		R->SetStringField(TEXT("summary"), Summary);
		return MakeShared<FJsonValueObject>(R);
	};

	TArray<TSharedPtr<FJsonValue>> RoutesArr = {
		MakeRoute(TEXT("GET"),  TEXT("/uiforge/v1/ping"),               TEXT("Health check, plugin version, bound port, and pending batch status.")),
		MakeRoute(TEXT("GET"),  TEXT("/uiforge/v1/catalog"),            TEXT("Compact discovery schema, cached plugin counts, presets, and sample MD_UI materials.")),
		MakeRoute(TEXT("GET"),  TEXT("/uiforge/v1/themes"),             TEXT("List all UUIForgeThemeDataAsset assets in /UIForgeStudio and /Game.")),
		MakeRoute(TEXT("GET"),  TEXT("/uiforge/v1/presets"),            TEXT("List MD_UI materials with scalar/vector params plus quick presets.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/inspect_theme"),      TEXT("Return full theme settings, groups, and per-element styles.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/scan_widget"),        TEXT("Discover leaf UMG widgets in a WBP_* and optionally seed them into a theme.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/set_element_style"),  TEXT("Update one element style (supports nine_slice_px, material_fx, audio, accessibility, dry_run).")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/set_global_settings"),TEXT("Update theme-wide animation, juice, sprite preference, and fallback materials.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/save_theme"),         TEXT("Save the modified theme UPackage to disk.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/add_fx_layer"),       TEXT("Add or update a stackable FX animation layer on an element (max 16).")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/remove_fx_layer"),    TEXT("Remove a named FX layer from an element.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/apply_quick_preset"), TEXT("Apply a named quick animation/material preset to an element.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/batch"),                  TEXT("Validate and apply or stage (dry_run=true) up to 256 ops in one FScopedTransaction.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/commit_batch"),           TEXT("Commit the currently staged dry-run batch atomically.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/rollback_batch"),         TEXT("Discard the currently staged dry-run batch without modifying assets.")),
		MakeRoute(TEXT("GET"),  TEXT("/uiforge/v1/presets/motion"),          TEXT("Return built-in + custom agent motion recipes and pending generation requests.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/presets/motion"),          TEXT("Validate and upsert custom motion preset JSON into Saved/UIForgeStudio/CustomMotionPresets.json.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/presets/motion/request"),  TEXT("Queue a motion preset request and return a self-contained agent prompt.")),
		MakeRoute(TEXT("GET"),  TEXT("/uiforge/v1/presets/overlay"),         TEXT("Return built-in 11 + custom agent overlay/aura presets and pending generation requests.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/presets/overlay"),         TEXT("Validate and upsert custom overlay preset JSON into Saved/UIForgeStudio/CustomOverlayPresets.json.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/presets/overlay/request"), TEXT("Queue an overlay preset request and return a self-contained agent prompt.")),
		MakeRoute(TEXT("GET"),  TEXT("/uiforge/v1/projects"),                TEXT("List UI project folders under /Game/UI/ with screens, default themes, and variant names."))
	};

	TArray<TSharedPtr<FJsonValue>> QuickArr;
	for (const FUIForgeQuickPreset& P : QuickPresets)
	{
		TSharedPtr<FJsonObject> PObj = MakeShared<FJsonObject>();
		PObj->SetStringField(TEXT("id"), P.PresetId.ToString());
		PObj->SetStringField(TEXT("name"), P.DisplayName.ToString());
		QuickArr.Add(MakeShared<FJsonValueObject>(PObj));
	}

	TArray<TSharedPtr<FJsonValue>> FXArr;
	for (const FUIForgeFXLayerPreset& FP : FXLayers)
	{
		TSharedPtr<FJsonObject> FObj = MakeShared<FJsonObject>();
		FObj->SetStringField(TEXT("id"), FP.PresetId.ToString());
		FObj->SetStringField(TEXT("type"), FUIForgePresetCatalog::FXLayerTypeToString(FP.LayerType));
		FObj->SetStringField(TEXT("blend"), FUIForgePresetCatalog::FXBlendModeToString(FP.BlendMode));
		FXArr.Add(MakeShared<FJsonValueObject>(FObj));
	}

	auto MakeStringArray = [](std::initializer_list<const TCHAR*> Items) -> TArray<TSharedPtr<FJsonValue>>
	{
		TArray<TSharedPtr<FJsonValue>> Arr;
		Arr.Reserve(static_cast<int32>(Items.size()));
		for (const TCHAR* S : Items)
		{
			Arr.Add(MakeShared<FJsonValueString>(S));
		}
		return Arr;
	};

	TSharedPtr<FJsonObject> SchemaObj = MakeShared<FJsonObject>();
	SchemaObj->SetArrayField(TEXT("nine_slice_px"), MakeStringArray({
		TEXT("enabled"), TEXT("left_px"), TEXT("top_px"), TEXT("right_px"), TEXT("bottom_px")
	}));
	SchemaObj->SetArrayField(TEXT("material_fx"), MakeStringArray({
		TEXT("enabled"), TEXT("WaveAmplitude"), TEXT("LiquidSpeed"), TEXT("GlowIntensity"),
		TEXT("FrothDensity"), TEXT("BorderThickness"), TEXT("BevelRadius"), TEXT("TintColor")
	}));
	SchemaObj->SetArrayField(TEXT("audio"), MakeStringArray({
		TEXT("HoveredSound"), TEXT("PressedSound"), TEXT("LockedClickSound")
	}));
	SchemaObj->SetArrayField(TEXT("accessibility"), MakeStringArray({
		TEXT("bEnableFocusRing"), TEXT("FocusRingColor"), TEXT("bEnableDoubleTapGuard"),
		TEXT("DoubleTapCooldownSec"), TEXT("bAutoWrapText"), TEXT("bAutoShrinkText")
	}));
	SchemaObj->SetArrayField(TEXT("sprites"), MakeStringArray({
		TEXT("IdleSprite"), TEXT("HoveredSprite"), TEXT("PressedSprite"), TEXT("DisabledSprite"),
		TEXT("ActiveSprite"), TEXT("ActiveHoveredSprite"), TEXT("ActivePressedSprite"), TEXT("ActiveDisabledSprite")
	}));
	SchemaObj->SetArrayField(TEXT("text"), MakeStringArray({
		TEXT("bOverrideText"), TEXT("TextOverride"), TEXT("bOverrideTextColor"), TEXT("TextColor"),
		TEXT("bOverrideFontSize"), TEXT("FontSize"), TEXT("bOverrideTextOutline"), TEXT("OutlineSize"),
		TEXT("OutlineColor"), TEXT("bOverrideJustification"), TEXT("TextJustification"),
		TEXT("bAutoWrapText"), TEXT("bAutoShrinkText")
	}));
	SchemaObj->SetArrayField(TEXT("color_state"), MakeStringArray({
		TEXT("TintColor"), TEXT("HueShift"), TEXT("Saturation"), TEXT("Brightness"), TEXT("bLocked")
	}));

	TArray<TSharedPtr<FJsonValue>> MatSampleArr;
	const int32 SampleCap = FMath::Min(CachedCatalogMaterials.Num(), 24);
	for (int32 i = 0; i < SampleCap; ++i)
	{
		MatSampleArr.Add(MakeShared<FJsonValueString>(CachedCatalogMaterials[i]));
	}

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("plugin"), TEXT("UIForgeStudio"));
	Resp->SetStringField(TEXT("version"), TEXT("2.8.0"));
	Resp->SetStringField(TEXT("engine"), TEXT("5.5"));
	Resp->SetNumberField(TEXT("port"), BoundPort);
	Resp->SetObjectField(TEXT("counts"), CountsObj);
	Resp->SetArrayField(TEXT("routes"), RoutesArr);
	Resp->SetArrayField(TEXT("quick_presets"), QuickArr);
	Resp->SetArrayField(TEXT("fx_layer_presets"), FXArr);
	Resp->SetObjectField(TEXT("schema"), SchemaObj);
	Resp->SetArrayField(TEXT("materials_sample"), MatSampleArr);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleListThemes(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	IAssetRegistry& AssetRegistry = FAssetRegistryModule::GetRegistry();
	FARFilter Filter;
	Filter.ClassPaths.Add(UUIForgeThemeDataAsset::StaticClass()->GetClassPathName());
	Filter.bRecursiveClasses = true;
	Filter.PackagePaths.Add(TEXT("/UIForgeStudio"));
	Filter.PackagePaths.Add(TEXT("/Game"));
	Filter.bRecursivePaths = true;

	TArray<FAssetData> Assets;
	AssetRegistry.GetAssets(Filter, Assets);

	TArray<TSharedPtr<FJsonValue>> ThemeList;
	for (const FAssetData& Data : Assets)
	{
		const FString ObjPath = Data.GetObjectPathString();
		if (!IsSafeContentAssetPath(ObjPath))
		{
			continue;
		}

		TSharedPtr<FJsonObject> Item = MakeShared<FJsonObject>();
		Item->SetStringField(TEXT("name"), Data.AssetName.ToString());
		Item->SetStringField(TEXT("package_name"), Data.PackageName.ToString());
		Item->SetStringField(TEXT("object_path"), ObjPath);
		ThemeList.Add(MakeShared<FJsonValueObject>(Item));
	}

	AppendLog(TEXT("/uiforge/v1/themes"), TEXT("200"), FString::Printf(TEXT("%d themes"), ThemeList.Num()));
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetNumberField(TEXT("count"), ThemeList.Num());
	Resp->SetArrayField(TEXT("themes"), ThemeList);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleListPresets(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	int32 Limit = 200;
	int32 Offset = 0;
	if (const FString* LimitStr = Request.QueryParams.Find(TEXT("limit")))
	{
		Limit = FMath::Clamp(FCString::Atoi(**LimitStr), 1, 200);
	}
	if (const FString* OffsetStr = Request.QueryParams.Find(TEXT("offset")))
	{
		Offset = FMath::Max(0, FCString::Atoi(**OffsetStr));
	}

	IAssetRegistry& AssetRegistry = FAssetRegistryModule::GetRegistry();
	FARFilter Filter;
	Filter.ClassPaths.Add(UMaterialInterface::StaticClass()->GetClassPathName());
	Filter.bRecursiveClasses = true;
	Filter.PackagePaths.Add(TEXT("/UIForgeStudio"));
	Filter.PackagePaths.Add(TEXT("/Game"));
	Filter.bRecursivePaths = true;

	TArray<FAssetData> Assets;
	AssetRegistry.GetAssets(Filter, Assets);
	Assets.Sort([](const FAssetData& A, const FAssetData& B)
	{
		return A.AssetName.LexicalLess(B.AssetName);
	});

	// Pre-filter via AssetRegistry MaterialDomain tag to avoid sync-loading all /Game/ materials.
	TArray<FAssetData> UIAssets;
	UIAssets.Reserve(FMath::Min(Assets.Num(), 256));
	for (const FAssetData& Data : Assets)
	{
		const FString ObjPath = Data.GetObjectPathString();
		if (!IsSafeContentAssetPath(ObjPath))
		{
			continue;
		}
		const FString Pkg = Data.PackageName.ToString();
		if (Pkg.Contains(TEXT("/Functions/")))
		{
			continue;
		}

		bool bIsUIMat = false;
		FString DomainTag;
		if (Data.GetTagValue(FName(TEXT("MaterialDomain")), DomainTag))
		{
			bIsUIMat = DomainTag.Contains(TEXT("MD_UI")) || DomainTag.Equals(TEXT("UI"), ESearchCase::IgnoreCase);
		}
		else if (Pkg.StartsWith(TEXT("/UIForgeStudio/Materials")))
		{
			bIsUIMat = true;
		}
		else if (Data.IsAssetLoaded())
		{
			if (const UMaterialInterface* LoadedMat = Cast<UMaterialInterface>(Data.GetAsset()))
			{
				bIsUIMat = UUIForgeThemeDataAsset::IsValidUIMaterial(LoadedMat);
			}
		}

		if (bIsUIMat)
		{
			UIAssets.Add(Data);
		}
	}

	const int32 TotalAvailable = UIAssets.Num();
	const int32 StartIdx = FMath::Min(Offset, TotalAvailable);
	const int32 EndIdx = FMath::Min(StartIdx + Limit, TotalAvailable);

	TArray<TSharedPtr<FJsonValue>> PresetList;
	for (int32 Idx = StartIdx; Idx < EndIdx; ++Idx)
	{
		const FAssetData& Data = UIAssets[Idx];
		const FString ObjPath = Data.GetObjectPathString();

		TSharedPtr<FJsonObject> Item = MakeShared<FJsonObject>();
		Item->SetStringField(TEXT("name"), Data.AssetName.ToString());
		Item->SetStringField(TEXT("object_path"), ObjPath);
		Item->SetStringField(TEXT("class"), Data.AssetClassPath.GetAssetName().ToString());

		// Include parameter names only when already loaded or inside plugin materials (no bulk /Game/ sync stalls).
		UMaterialInterface* Mat = nullptr;
		if (Data.IsAssetLoaded())
		{
			Mat = Cast<UMaterialInterface>(Data.GetAsset());
		}
		else if (Data.PackageName.ToString().StartsWith(TEXT("/UIForgeStudio/Materials")))
		{
			Mat = Cast<UMaterialInterface>(Data.GetAsset());
		}

		TArray<TSharedPtr<FJsonValue>> ScalarNames;
		TArray<TSharedPtr<FJsonValue>> VectorNames;
		if (UUIForgeThemeDataAsset::IsValidUIMaterial(Mat))
		{
			TArray<FMaterialParameterInfo> ScalarInfos;
			TArray<FGuid> ScalarIds;
			Mat->GetAllScalarParameterInfo(ScalarInfos, ScalarIds);
			for (const FMaterialParameterInfo& Info : ScalarInfos)
			{
				ScalarNames.Add(MakeShared<FJsonValueString>(Info.Name.ToString()));
			}

			TArray<FMaterialParameterInfo> VectorInfos;
			TArray<FGuid> VectorIds;
			Mat->GetAllVectorParameterInfo(VectorInfos, VectorIds);
			for (const FMaterialParameterInfo& Info : VectorInfos)
			{
				VectorNames.Add(MakeShared<FJsonValueString>(Info.Name.ToString()));
			}
		}
		Item->SetArrayField(TEXT("scalar_params"), ScalarNames);
		Item->SetArrayField(TEXT("vector_params"), VectorNames);
		PresetList.Add(MakeShared<FJsonValueObject>(Item));
	}

	TArray<TSharedPtr<FJsonValue>> QuickPresetArr;
	for (const FUIForgeQuickPreset& P : FUIForgePresetCatalog::GetQuickPresets())
	{
		TSharedPtr<FJsonObject> PObj = MakeShared<FJsonObject>();
		PObj->SetStringField(TEXT("id"), P.PresetId.ToString());
		PObj->SetStringField(TEXT("name"), P.DisplayName.ToString());
		PObj->SetStringField(TEXT("description"), P.Description.ToString());
		QuickPresetArr.Add(MakeShared<FJsonValueObject>(PObj));
	}

	AppendLog(TEXT("/uiforge/v1/presets"), TEXT("200"), FString::Printf(TEXT("%d/%d materials, %d quick presets"), PresetList.Num(), TotalAvailable, QuickPresetArr.Num()));
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetNumberField(TEXT("count"), PresetList.Num());
	Resp->SetNumberField(TEXT("total"), TotalAvailable);
	Resp->SetNumberField(TEXT("offset"), StartIdx);
	Resp->SetNumberField(TEXT("limit"), Limit);
	Resp->SetArrayField(TEXT("presets"), PresetList);
	Resp->SetArrayField(TEXT("quick_presets"), QuickPresetArr);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleInspectTheme(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	TSharedPtr<FJsonObject> Body;
	FString ParseErr;
	if (!ParseJsonBody(Request, Body, ParseErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ParseErr);
		return true;
	}

	FString ThemePath;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsSafeContentAssetPath(ThemePath))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'theme_path'. Must be a valid /Game/ or /UIForgeStudio/ asset path."));
		return true;
	}

	const FString NormalizedPath = NormalizeObjectPath(ThemePath);
	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizedPath);
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *NormalizedPath));
		return true;
	}

	TSharedPtr<FJsonObject> SettingsObj = MakeShared<FJsonObject>();
	SettingsObj->SetStringField(TEXT("GenrePack"), FUIForgePresetCatalog::GenreToString(Theme->GenrePack));
	SettingsObj->SetStringField(TEXT("DisplayBadge"), Theme->DisplayBadge);
	SettingsObj->SetBoolField(TEXT("bPreferSpritesOverMaterials"), Theme->bPreferSpritesOverMaterials);
	SettingsObj->SetBoolField(TEXT("bEnableMaterialAnimations"), Theme->bEnableMaterialAnimations);
	SettingsObj->SetNumberField(TEXT("GlobalAnimSpeed"), Theme->GlobalAnimSpeed);
	SettingsObj->SetBoolField(TEXT("bEnableHoverPressJuice"), Theme->bEnableHoverPressJuice);
	SettingsObj->SetNumberField(TEXT("DefaultHoverScale"), Theme->DefaultHoverScale);
	SettingsObj->SetNumberField(TEXT("DefaultPressScale"), Theme->DefaultPressScale);
	SettingsObj->SetNumberField(TEXT("JuiceInterpSpeed"), Theme->JuiceInterpSpeed);
	SettingsObj->SetObjectField(TEXT("Default9SliceMargin"), UIForgeMCPPrivate::MarginToJson(Theme->Default9SliceMargin));
	SettingsObj->SetStringField(TEXT("DefaultButtonMaterial"), UIForgeMCPPrivate::AssetPathOrEmpty(Theme->DefaultButtonMaterial));
	SettingsObj->SetStringField(TEXT("DefaultCardMaterial"), UIForgeMCPPrivate::AssetPathOrEmpty(Theme->DefaultCardMaterial));
	SettingsObj->SetStringField(TEXT("DefaultProgressBarMaterial"), UIForgeMCPPrivate::AssetPathOrEmpty(Theme->DefaultProgressBarMaterial));

	TArray<TSharedPtr<FJsonValue>> GroupsArray;
	for (const FUIForgeElementGroup& Group : Theme->ScreenGroups)
	{
		TSharedPtr<FJsonObject> GroupObj = MakeShared<FJsonObject>();
		GroupObj->SetStringField(TEXT("group_name"), Group.GroupName.ToString());

		TSharedPtr<FJsonObject> ElementsObj = MakeShared<FJsonObject>();
		for (const TPair<FName, FUIForgeElementStyle>& Pair : Group.Elements)
		{
			ElementsObj->SetObjectField(Pair.Key.ToString(), UIForgeMCPPrivate::ElementStyleToJson(Pair.Value));
		}
		GroupObj->SetObjectField(TEXT("elements"), ElementsObj);
		GroupsArray.Add(MakeShared<FJsonValueObject>(GroupObj));
	}

	AppendLog(TEXT("/uiforge/v1/inspect_theme"), TEXT("200"), Theme->GetName());
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("theme_path"), Theme->GetPathName());
	Resp->SetObjectField(TEXT("settings"), SettingsObj);
	Resp->SetArrayField(TEXT("groups"), GroupsArray);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleScanWidget(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	TSharedPtr<FJsonObject> Body;
	FString ParseErr;
	if (!ParseJsonBody(Request, Body, ParseErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ParseErr);
		return true;
	}

	FString WidgetPath;
	if (!Body->TryGetStringField(TEXT("widget_path"), WidgetPath) || !IsSafeContentAssetPath(WidgetPath))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'widget_path'."));
		return true;
	}

	FString ThemePath;
	const bool bHasThemePath = Body->TryGetStringField(TEXT("theme_path"), ThemePath) && !ThemePath.IsEmpty();
	if (bHasThemePath && !IsSafeContentAssetPath(ThemePath))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid 'theme_path'."));
		return true;
	}

	FString GroupNameStr = TEXT("Default");
	if (Body->TryGetStringField(TEXT("group_name"), GroupNameStr) && !GroupNameStr.IsEmpty())
	{
		if (!UIForgeMCPPrivate::IsValidIdentifierName(GroupNameStr))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid 'group_name'. Use <=128 printable alphanumeric, '_', '-', or space characters."));
			return true;
		}
	}
	const FName GroupName = GroupNameStr.IsEmpty() ? FName(TEXT("Default")) : FName(*GroupNameStr);

	UWidgetBlueprint* WidgetBP = LoadObject<UWidgetBlueprint>(nullptr, *NormalizeObjectPath(WidgetPath));
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("WidgetBlueprint or WidgetTree not found: %s"), *WidgetPath));
		return true;
	}

	UUIForgeThemeDataAsset* Theme = nullptr;
	if (bHasThemePath)
	{
		Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
		if (!IsValid(Theme))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
			return true;
		}
	}

	TArray<TSharedPtr<FJsonValue>> DiscoveredWidgets;
	TArray<FName> DiscoveredNames;

	WidgetBP->WidgetTree->ForEachWidget([&DiscoveredWidgets, &DiscoveredNames](UWidget* Widget)
	{
		if (!IsValid(Widget))
		{
			return;
		}

		const bool bRelevant = Widget->IsA<UButton>()
			|| Widget->IsA<UBorder>()
			|| Widget->IsA<UImage>()
			|| Widget->IsA<UProgressBar>()
			|| Widget->IsA<UTextBlock>();
		if (!bRelevant)
		{
			return;
		}

		const FName Name = Widget->GetFName();
		if (Name.IsNone())
		{
			return;
		}

		const FString NameStr = Name.ToString();
		if (NameStr.StartsWith(TEXT("Size_")) || NameStr.StartsWith(TEXT("LabelSize_")) || NameStr.StartsWith(TEXT("UIF_FXOverlay_")))
		{
			return;
		}

		DiscoveredNames.AddUnique(Name);

		TSharedPtr<FJsonObject> Item = MakeShared<FJsonObject>();
		Item->SetStringField(TEXT("name"), NameStr);
		Item->SetStringField(TEXT("class"), Widget->GetClass()->GetName());
		DiscoveredWidgets.Add(MakeShared<FJsonValueObject>(Item));
	});

	if (IsValid(Theme) && DiscoveredNames.Num() > 0)
	{
		FScopedTransaction Transaction(NSLOCTEXT("UIForgeStudio", "MCPScanWidget", "UI Forge MCP: Scan Widget Into Theme"));
		Theme->Modify();

		for (const FName& ElemName : DiscoveredNames)
		{
			Theme->FindOrAddElementStyle(GroupName, ElemName);
		}

		Theme->MarkPackageDirty();
		Theme->OnThemeChanged.Broadcast(Theme);
	}

	AppendLog(TEXT("/uiforge/v1/scan_widget"), TEXT("200"), FString::Printf(TEXT("%s (%d widgets)"), *WidgetBP->GetName(), DiscoveredWidgets.Num()));
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("widget_path"), WidgetBP->GetPathName());
	Resp->SetNumberField(TEXT("count"), DiscoveredWidgets.Num());
	Resp->SetArrayField(TEXT("elements"), DiscoveredWidgets);
	if (IsValid(Theme))
	{
		Resp->SetStringField(TEXT("updated_theme"), Theme->GetPathName());
		Resp->SetStringField(TEXT("group_name"), GroupName.ToString());
	}
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleSetElementStyle(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	TSharedPtr<FJsonObject> Body;
	FString ParseErr;
	if (!ParseJsonBody(Request, Body, ParseErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ParseErr);
		return true;
	}

	FString ThemePath;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsSafeContentAssetPath(ThemePath))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'theme_path'."));
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}

	Body->SetStringField(TEXT("op"), TEXT("set_element_style"));
	FUIForgePendingBatchOp Op;
	FString ValErr;
	if (!ValidateAndBuildOp(Theme, Body, Op, ValErr))
	{
		AppendLog(TEXT("/uiforge/v1/set_element_style"), TEXT("400"), ValErr, true);
		OnBridgeStateChanged.Broadcast();
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}

	if (IsDryRunRequested(Request, Body))
	{
		StageSinglePendingOp(Theme->GetPathName(), TEXT("UI Forge MCP: Set Element Style"), Op);
		TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
		Resp->SetBoolField(TEXT("ok"), true);
		Resp->SetBoolField(TEXT("dry_run"), true);
		Resp->SetStringField(TEXT("batch_id"), PendingBatchId);
		Resp->SetStringField(TEXT("summary"), Op.Summary);
		Resp->SetStringField(TEXT("before"), Op.BeforeText);
		Resp->SetStringField(TEXT("after"), Op.AfterText);
		SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
		return true;
	}

	UIForgeMCPPrivate::FThemeBackup Backup;
	Backup.Capture(Theme);
	FScopedTransaction Transaction(NSLOCTEXT("UIForgeStudio", "MCPSetElementStyle", "UI Forge MCP: Set Element Style"));
	Theme->Modify();
	if (!ApplyValidatedOpToTheme(Theme, Op, ValErr))
	{
		Backup.Restore(Theme);
		Transaction.Cancel();
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}
	Theme->MarkPackageDirty();
	Theme->OnThemeChanged.Broadcast(Theme);

	AppendLog(TEXT("/uiforge/v1/set_element_style"), TEXT("200"), Op.Summary);
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("theme_path"), Theme->GetPathName());
	Resp->SetStringField(TEXT("element_name"), Op.ElementName);
	if (const FUIForgeElementStyle* Updated = Theme->FindElementStyle(FName(*Op.ElementName)))
	{
		Resp->SetObjectField(TEXT("style"), UIForgeMCPPrivate::ElementStyleToJson(*Updated));
	}
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleSetGlobalSettings(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	TSharedPtr<FJsonObject> Body;
	FString ParseErr;
	if (!ParseJsonBody(Request, Body, ParseErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ParseErr);
		return true;
	}

	FString ThemePath;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsSafeContentAssetPath(ThemePath))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'theme_path'."));
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}

	Body->SetStringField(TEXT("op"), TEXT("set_global_settings"));
	FUIForgePendingBatchOp Op;
	FString ValErr;
	if (!ValidateAndBuildOp(Theme, Body, Op, ValErr))
	{
		AppendLog(TEXT("/uiforge/v1/set_global_settings"), TEXT("400"), ValErr, true);
		OnBridgeStateChanged.Broadcast();
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}

	if (IsDryRunRequested(Request, Body))
	{
		StageSinglePendingOp(Theme->GetPathName(), TEXT("UI Forge MCP: Set Global Theme Settings"), Op);
		TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
		Resp->SetBoolField(TEXT("ok"), true);
		Resp->SetBoolField(TEXT("dry_run"), true);
		Resp->SetStringField(TEXT("batch_id"), PendingBatchId);
		Resp->SetStringField(TEXT("summary"), Op.Summary);
		Resp->SetStringField(TEXT("before"), Op.BeforeText);
		Resp->SetStringField(TEXT("after"), Op.AfterText);
		SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
		return true;
	}

	UIForgeMCPPrivate::FThemeBackup Backup;
	Backup.Capture(Theme);
	FScopedTransaction Transaction(NSLOCTEXT("UIForgeStudio", "MCPSetGlobalSettings", "UI Forge MCP: Set Global Theme Settings"));
	Theme->Modify();
	if (!ApplyValidatedOpToTheme(Theme, Op, ValErr))
	{
		Backup.Restore(Theme);
		Transaction.Cancel();
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}
	Theme->MarkPackageDirty();
	Theme->OnThemeChanged.Broadcast(Theme);

	AppendLog(TEXT("/uiforge/v1/set_global_settings"), TEXT("200"), Op.Summary);
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("theme_path"), Theme->GetPathName());
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleSaveTheme(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	TSharedPtr<FJsonObject> Body;
	FString ParseErr;
	if (!ParseJsonBody(Request, Body, ParseErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ParseErr);
		return true;
	}

	FString ThemePath;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsSafeContentAssetPath(ThemePath))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'theme_path'."));
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}

	UPackage* Package = Theme->GetOutermost();
	if (!IsValid(Package) || Package == GetTransientPackage() || Package->HasAnyFlags(RF_Transient) || !FPackageName::IsValidLongPackageName(Package->GetName()))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Theme asset has no valid saveable UPackage."));
		return true;
	}

	const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	SaveArgs.bSlowTask = false;

	const bool bSaved = UPackage::SavePackage(Package, Theme, *Filename, SaveArgs);
	if (!bSaved)
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::ServerError, FString::Printf(TEXT("Failed to save package to: %s"), *Filename));
		return true;
	}

	AppendLog(TEXT("/uiforge/v1/save_theme"), TEXT("200"), Theme->GetName());
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("theme_path"), Theme->GetPathName());
	Resp->SetStringField(TEXT("saved_file"), Filename);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleBatch(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	TSharedPtr<FJsonObject> Body;
	FString ParseErr;
	if (!ParseJsonBody(Request, Body, ParseErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ParseErr);
		return true;
	}

	FString ThemePath;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath))
	{
		Body->TryGetStringField(TEXT("theme"), ThemePath);
	}
	if (!IsSafeContentAssetPath(ThemePath))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'theme_path'/'theme'."));
		return true;
	}

	const TArray<TSharedPtr<FJsonValue>>* OpsArrayPtr = nullptr;
	if (!Body->TryGetArrayField(TEXT("ops"), OpsArrayPtr) || !OpsArrayPtr || OpsArrayPtr->Num() == 0)
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Batch requires a non-empty 'ops' array."));
		return true;
	}
	if (OpsArrayPtr->Num() > UIForgeMCPPrivate::MaxBatchOps)
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, FString::Printf(TEXT("Batch exceeds max %d ops."), UIForgeMCPPrivate::MaxBatchOps));
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}

	FString TxName = TEXT("UI Forge MCP: Batch Edit");
	Body->TryGetStringField(TEXT("transaction_name"), TxName);
	if (TxName.IsEmpty() || TxName.Len() > 128)
	{
		TxName = TEXT("UI Forge MCP: Batch Edit");
	}

	TArray<FUIForgePendingBatchOp> ValidatedOps;
	ValidatedOps.Reserve(OpsArrayPtr->Num());
	TArray<TSharedPtr<FJsonValue>> OpsJson;
	TArray<TSharedPtr<FJsonValue>> DiffJson;
	TMap<FName, TSet<FName>> SimulatedFXLayers;

	for (int32 Idx = 0; Idx < OpsArrayPtr->Num(); ++Idx)
	{
		const TSharedPtr<FJsonValue>& Val = (*OpsArrayPtr)[Idx];
		if (!Val.IsValid() || Val->Type != EJson::Object)
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, FString::Printf(TEXT("Op[%d] is not a JSON object."), Idx));
			return true;
		}
		FUIForgePendingBatchOp Op;
		FString OpErr;
		if (!ValidateAndBuildOp(Theme, Val->AsObject(), Op, OpErr))
		{
			const FString Msg = FString::Printf(TEXT("Op[%d] validation failed: %s"), Idx, *OpErr);
			AppendLog(TEXT("/uiforge/v1/batch"), TEXT("400"), Msg, true);
			OnBridgeStateChanged.Broadcast();
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, Msg);
			return true;
		}

		// Simulate cumulative FX layer counts across batch ops so dry-run rejects >16 layers up front.
		if (!Op.ElementName.IsEmpty() && (Op.OpType == TEXT("add_fx_layer") || Op.OpType == TEXT("remove_fx_layer") || Op.OpType == TEXT("clear_fx_layers")))
		{
			const FName ElemKey(*Op.ElementName);
			if (!SimulatedFXLayers.Contains(ElemKey))
			{
				TSet<FName>& InitialSet = SimulatedFXLayers.Add(ElemKey);
				if (const FUIForgeElementStyle* CurStyle = Theme->FindElementStyle(ElemKey))
				{
					for (const FUIForgeFXLayer& EL : CurStyle->FXLayers)
					{
						InitialSet.Add(EL.LayerName);
					}
				}
			}
			TSet<FName>& SimSet = SimulatedFXLayers[ElemKey];
			if (Op.OpType == TEXT("clear_fx_layers"))
			{
				SimSet.Reset();
			}
			else if (Op.OpType == TEXT("remove_fx_layer"))
			{
				FString LayerName;
				if (Op.Payload.IsValid() && Op.Payload->TryGetStringField(TEXT("layer_name"), LayerName))
				{
					SimSet.Remove(FName(*LayerName));
				}
			}
			else if (Op.OpType == TEXT("add_fx_layer"))
			{
				const TSharedPtr<FJsonObject>* LObjPtr = nullptr;
				FString LayerName;
				if (Op.Payload.IsValid() && Op.Payload->TryGetObjectField(TEXT("layer"), LObjPtr) && LObjPtr && LObjPtr->IsValid())
				{
					(*LObjPtr)->TryGetStringField(TEXT("LayerName"), LayerName);
				}
				const FName NewLayerKey(*LayerName);
				if (!SimSet.Contains(NewLayerKey) && SimSet.Num() >= UIForgeMCPPrivate::MaxFXLayersPerElement)
				{
					const FString Msg = FString::Printf(TEXT("Op[%d] validation failed: Element '%s' exceeds max %d FX layers."), Idx, *Op.ElementName, UIForgeMCPPrivate::MaxFXLayersPerElement);
					AppendLog(TEXT("/uiforge/v1/batch"), TEXT("400"), Msg, true);
					OnBridgeStateChanged.Broadcast();
					SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, Msg);
					return true;
				}
				SimSet.Add(NewLayerKey);
			}
		}

		OpsJson.Add(MakeShared<FJsonValueString>(Op.Summary));
		TSharedPtr<FJsonObject> DiffObj = MakeShared<FJsonObject>();
		DiffObj->SetNumberField(TEXT("index"), Idx);
		DiffObj->SetStringField(TEXT("op"), Op.OpType);
		DiffObj->SetStringField(TEXT("element"), Op.ElementName);
		DiffObj->SetStringField(TEXT("before"), Op.BeforeText);
		DiffObj->SetStringField(TEXT("after"), Op.AfterText);
		DiffJson.Add(MakeShared<FJsonValueObject>(DiffObj));
		ValidatedOps.Add(MoveTemp(Op));
	}

	if (IsDryRunRequested(Request, Body))
	{
		PendingBatchId = FString::Printf(TEXT("batch_%u"), NextBatchSeq++);
		PendingBatchThemePath = Theme->GetPathName();
		PendingBatchTransactionName = TxName;
		PendingBatchOps = MoveTemp(ValidatedOps);
		AppendLog(TEXT("/uiforge/v1/batch"), TEXT("STAGED"),
			FString::Printf(TEXT("%s (%d ops dry-run)"), *PendingBatchId, PendingBatchOps.Num()), false, true);
		OnBridgeStateChanged.Broadcast();

		TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
		Resp->SetBoolField(TEXT("ok"), true);
		Resp->SetBoolField(TEXT("dry_run"), true);
		Resp->SetStringField(TEXT("batch_id"), PendingBatchId);
		Resp->SetStringField(TEXT("theme_path"), PendingBatchThemePath);
		Resp->SetArrayField(TEXT("ops"), OpsJson);
		Resp->SetArrayField(TEXT("diff"), DiffJson);
		SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
		return true;
	}

	UIForgeMCPPrivate::FThemeBackup Backup;
	Backup.Capture(Theme);
	FScopedTransaction Transaction(FText::FromString(TxName));
	Theme->Modify();
	for (int32 Idx = 0; Idx < ValidatedOps.Num(); ++Idx)
	{
		FString ApplyErr;
		if (!ApplyValidatedOpToTheme(Theme, ValidatedOps[Idx], ApplyErr))
		{
			Backup.Restore(Theme);
			Transaction.Cancel();
			SendJsonError(OnComplete, EHttpServerResponseCodes::ServerError, FString::Printf(TEXT("Op[%d] failed: %s"), Idx, *ApplyErr));
			return true;
		}
	}
	Theme->MarkPackageDirty();
	Theme->OnThemeChanged.Broadcast(Theme);

	AppendLog(TEXT("/uiforge/v1/batch"), TEXT("200"), FString::Printf(TEXT("Applied %d ops (%s)"), ValidatedOps.Num(), *TxName));
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetBoolField(TEXT("dry_run"), false);
	Resp->SetNumberField(TEXT("applied_count"), ValidatedOps.Num());
	Resp->SetStringField(TEXT("theme_path"), Theme->GetPathName());
	Resp->SetArrayField(TEXT("ops"), OpsJson);
	Resp->SetArrayField(TEXT("diff"), DiffJson);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleCommitBatch(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	if (Request.Body.Num() > 0)
	{
		TSharedPtr<FJsonObject> Body;
		FString ParseErr;
		if (!ParseJsonBody(Request, Body, ParseErr))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ParseErr);
			return true;
		}
		FString ExpectedBatchId;
		if (Body->TryGetStringField(TEXT("batch_id"), ExpectedBatchId) && !ExpectedBatchId.IsEmpty())
		{
			if (!HasPendingBatch() || ExpectedBatchId != PendingBatchId)
			{
				SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
					FString::Printf(TEXT("Stale or mismatched batch_id '%s' (pending: '%s')."), *ExpectedBatchId, *PendingBatchId));
				return true;
			}
		}
	}

	FString CommitErr;
	int32 AppliedCount = 0;
	if (!CommitPendingBatch(CommitErr, AppliedCount))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, CommitErr);
		return true;
	}

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetNumberField(TEXT("applied_count"), AppliedCount);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleRollbackBatch(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	const bool bHadBatch = HasPendingBatch();
	RollbackPendingBatch();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetBoolField(TEXT("discarded"), bHadBatch);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleAddFXLayer(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	TSharedPtr<FJsonObject> Body;
	FString ParseErr;
	if (!ParseJsonBody(Request, Body, ParseErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ParseErr);
		return true;
	}

	FString ThemePath;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsSafeContentAssetPath(ThemePath))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'theme_path'."));
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}

	Body->SetStringField(TEXT("op"), TEXT("add_fx_layer"));
	FUIForgePendingBatchOp Op;
	FString ValErr;
	if (!ValidateAndBuildOp(Theme, Body, Op, ValErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}

	if (IsDryRunRequested(Request, Body))
	{
		StageSinglePendingOp(Theme->GetPathName(), TEXT("UI Forge MCP: Add FX Layer"), Op);
		TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
		Resp->SetBoolField(TEXT("ok"), true);
		Resp->SetBoolField(TEXT("dry_run"), true);
		Resp->SetStringField(TEXT("batch_id"), PendingBatchId);
		Resp->SetStringField(TEXT("summary"), Op.Summary);
		SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
		return true;
	}

	UIForgeMCPPrivate::FThemeBackup Backup;
	Backup.Capture(Theme);
	FScopedTransaction Transaction(NSLOCTEXT("UIForgeStudio", "MCPAddFXLayer", "UI Forge MCP: Add FX Layer"));
	Theme->Modify();
	if (!ApplyValidatedOpToTheme(Theme, Op, ValErr))
	{
		Backup.Restore(Theme);
		Transaction.Cancel();
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}
	Theme->MarkPackageDirty();
	Theme->OnThemeChanged.Broadcast(Theme);

	AppendLog(TEXT("/uiforge/v1/add_fx_layer"), TEXT("200"), Op.Summary);
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("theme_path"), Theme->GetPathName());
	Resp->SetStringField(TEXT("element_name"), Op.ElementName);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleRemoveFXLayer(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	TSharedPtr<FJsonObject> Body;
	FString ParseErr;
	if (!ParseJsonBody(Request, Body, ParseErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ParseErr);
		return true;
	}

	FString ThemePath;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsSafeContentAssetPath(ThemePath))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'theme_path'."));
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}

	Body->SetStringField(TEXT("op"), TEXT("remove_fx_layer"));
	FUIForgePendingBatchOp Op;
	FString ValErr;
	if (!ValidateAndBuildOp(Theme, Body, Op, ValErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}

	if (IsDryRunRequested(Request, Body))
	{
		StageSinglePendingOp(Theme->GetPathName(), TEXT("UI Forge MCP: Remove FX Layer"), Op);
		TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
		Resp->SetBoolField(TEXT("ok"), true);
		Resp->SetBoolField(TEXT("dry_run"), true);
		Resp->SetStringField(TEXT("batch_id"), PendingBatchId);
		Resp->SetStringField(TEXT("summary"), Op.Summary);
		SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
		return true;
	}

	UIForgeMCPPrivate::FThemeBackup Backup;
	Backup.Capture(Theme);
	FScopedTransaction Transaction(NSLOCTEXT("UIForgeStudio", "MCPRemoveFXLayer", "UI Forge MCP: Remove FX Layer"));
	Theme->Modify();
	if (!ApplyValidatedOpToTheme(Theme, Op, ValErr))
	{
		Backup.Restore(Theme);
		Transaction.Cancel();
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}
	Theme->MarkPackageDirty();
	Theme->OnThemeChanged.Broadcast(Theme);

	AppendLog(TEXT("/uiforge/v1/remove_fx_layer"), TEXT("200"), Op.Summary);
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("theme_path"), Theme->GetPathName());
	Resp->SetStringField(TEXT("element_name"), Op.ElementName);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleApplyQuickPreset(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	TSharedPtr<FJsonObject> Body;
	FString ParseErr;
	if (!ParseJsonBody(Request, Body, ParseErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ParseErr);
		return true;
	}

	FString ThemePath;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsSafeContentAssetPath(ThemePath))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'theme_path'."));
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}

	Body->SetStringField(TEXT("op"), TEXT("apply_quick_preset"));
	FUIForgePendingBatchOp Op;
	FString ValErr;
	if (!ValidateAndBuildOp(Theme, Body, Op, ValErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}

	if (IsDryRunRequested(Request, Body))
	{
		StageSinglePendingOp(Theme->GetPathName(), TEXT("UI Forge MCP: Apply Quick Preset"), Op);
		TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
		Resp->SetBoolField(TEXT("ok"), true);
		Resp->SetBoolField(TEXT("dry_run"), true);
		Resp->SetStringField(TEXT("batch_id"), PendingBatchId);
		Resp->SetStringField(TEXT("summary"), Op.Summary);
		SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
		return true;
	}

	UIForgeMCPPrivate::FThemeBackup Backup;
	Backup.Capture(Theme);
	FScopedTransaction Transaction(NSLOCTEXT("UIForgeStudio", "MCPApplyQuickPreset", "UI Forge MCP: Apply Quick Preset"));
	Theme->Modify();
	if (!ApplyValidatedOpToTheme(Theme, Op, ValErr))
	{
		Backup.Restore(Theme);
		Transaction.Cancel();
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}
	Theme->MarkPackageDirty();
	Theme->OnThemeChanged.Broadcast(Theme);

	AppendLog(TEXT("/uiforge/v1/apply_quick_preset"), TEXT("200"), Op.Summary);
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("theme_path"), Theme->GetPathName());
	Resp->SetStringField(TEXT("element_name"), Op.ElementName);
	if (const FUIForgeElementStyle* Updated = Theme->FindElementStyle(FName(*Op.ElementName)))
	{
		Resp->SetObjectField(TEXT("style"), UIForgeMCPPrivate::ElementStyleToJson(*Updated));
	}
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleGetMotionPresets(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	TArray<TSharedPtr<FJsonValue>> BuiltInArr;
	for (const FUIForgeFXLayerPreset& P : FUIForgePresetCatalog::GetFXLayerPresets())
	{
		TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();
		Obj->SetStringField(TEXT("id"), P.PresetId.ToString());
		Obj->SetStringField(TEXT("name"), P.DisplayName.ToString());
		Obj->SetStringField(TEXT("description"), P.Description.ToString());
		Obj->SetStringField(TEXT("type"), FUIForgePresetCatalog::FXLayerTypeToString(P.LayerType));
		BuiltInArr.Add(MakeShared<FJsonValueObject>(Obj));
	}

	TArray<FUIForgeCustomMotionRecipe> CustomRecipes;
	FUIForgePresetCatalog::LoadCustomMotionPresets(CustomRecipes);
	TArray<TSharedPtr<FJsonValue>> CustomArr;
	for (const FUIForgeCustomMotionRecipe& Recipe : CustomRecipes)
	{
		CustomArr.Add(MakeShared<FJsonValueObject>(UIForgeMCPPrivate::MotionRecipeToJson(Recipe)));
	}

	TArray<TSharedPtr<FJsonValue>> PendingArr;
	for (const FUIForgeMotionRequest& Req : PendingMotionRequests)
	{
		TSharedPtr<FJsonObject> RObj = MakeShared<FJsonObject>();
		RObj->SetStringField(TEXT("request_id"), Req.RequestId);
		RObj->SetStringField(TEXT("prompt"), Req.Prompt);
		RObj->SetNumberField(TEXT("count"), Req.Count);
		RObj->SetStringField(TEXT("timestamp"), Req.Timestamp);
		PendingArr.Add(MakeShared<FJsonValueObject>(RObj));
	}

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetArrayField(TEXT("built_in"), BuiltInArr);
	Resp->SetArrayField(TEXT("custom"), CustomArr);
	Resp->SetArrayField(TEXT("pending_requests"), PendingArr);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleRequestMotionPresets(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	TSharedPtr<FJsonObject> Body;
	FString ParseErr;
	if (!ParseJsonBody(Request, Body, ParseErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ParseErr);
		return true;
	}

	FString Prompt;
	if (!Body->TryGetStringField(TEXT("prompt"), Prompt) || Prompt.TrimStartAndEnd().IsEmpty())
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Missing or empty 'prompt' string."));
		return true;
	}

	double CountVal = 3.0;
	Body->TryGetNumberField(TEXT("count"), CountVal);
	const int32 Count = FMath::RoundToInt(UIForgeMCPPrivate::SanitizeFiniteClamp(CountVal, 3.0f, 1.0f, 12.0f));

	FString RequestId;
	FString FullPrompt;
	EnqueueMotionRequest(Prompt, Count, RequestId, FullPrompt);

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("request_id"), RequestId);
	Resp->SetNumberField(TEXT("count"), Count);
	Resp->SetStringField(TEXT("agent_prompt"), FullPrompt);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleAddMotionPresets(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	if (Request.Body.Num() == 0)
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Request body is empty; expected motion preset JSON."));
		return true;
	}
	if (Request.Body.Num() > UIForgeMCPPrivate::MaxJsonBodyBytes)
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Request body exceeds 1 MiB limit."));
		return true;
	}

	FUTF8ToTCHAR Converter(reinterpret_cast<const ANSICHAR*>(Request.Body.GetData()), Request.Body.Num());
	const FString RawBody(Converter.Length(), Converter.Get());

	TArray<FUIForgeCustomMotionRecipe> Incoming;
	FString ParseErr;
	if (!FUIForgePresetCatalog::ParseCustomMotionPresetsJson(RawBody, Incoming, ParseErr))
	{
		AppendLog(TEXT("/uiforge/v1/presets/motion"), TEXT("400"), ParseErr, true);
		OnBridgeStateChanged.Broadcast();
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ParseErr);
		return true;
	}

	int32 Added = 0;
	int32 Updated = 0;
	FString SaveErr;
	if (!FUIForgePresetCatalog::UpsertCustomMotionPresets(Incoming, Added, Updated, SaveErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::ServerError, SaveErr);
		return true;
	}

	const int32 ClearedRequests = PendingMotionRequests.Num();
	PendingMotionRequests.Reset();

	AppendLog(TEXT("/uiforge/v1/presets/motion"), TEXT("200"),
		FString::Printf(TEXT("Added %d, updated %d custom motion preset(s), cleared %d pending request(s)"), Added, Updated, ClearedRequests));
	OnBridgeStateChanged.Broadcast();
	OnCustomMotionPresetsChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetNumberField(TEXT("added"), Added);
	Resp->SetNumberField(TEXT("updated"), Updated);
	Resp->SetNumberField(TEXT("count"), Incoming.Num());
	Resp->SetNumberField(TEXT("cleared_requests"), ClearedRequests);
	Resp->SetStringField(TEXT("file"), FUIForgePresetCatalog::GetCustomMotionPresetsFilePath());
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleGetOverlayPresets(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	TArray<TSharedPtr<FJsonValue>> BuiltInArr;
	for (const FUIForgeOverlayPresetInfo& P : FUIForgePresetCatalog::GetOverlayFXPresets())
	{
		TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();
		Obj->SetStringField(TEXT("id"), P.PresetId.ToString());
		Obj->SetStringField(TEXT("name"), P.DisplayName);
		Obj->SetStringField(TEXT("description"), P.Description);
		Obj->SetStringField(TEXT("material_path"), P.MaterialPath);
		Obj->SetObjectField(TEXT("color"), UIForgeMCPPrivate::ColorToJson(P.DefaultColor));
		Obj->SetObjectField(TEXT("padding"), UIForgeMCPPrivate::Vector2DToJson(P.DefaultPadding));
		Obj->SetNumberField(TEXT("speed"), P.DefaultSpeed);
		Obj->SetNumberField(TEXT("intensity"), P.DefaultIntensity);
		Obj->SetNumberField(TEXT("scale"), P.DefaultScale);
		Obj->SetNumberField(TEXT("feather"), P.DefaultFeather);
		Obj->SetNumberField(TEXT("opacity"), P.DefaultOpacity);
		BuiltInArr.Add(MakeShared<FJsonValueObject>(Obj));
	}

	TArray<FUIForgeCustomOverlayPreset> CustomPresets;
	FUIForgePresetCatalog::LoadCustomOverlayPresets(CustomPresets);
	TArray<TSharedPtr<FJsonValue>> CustomArr;
	for (const FUIForgeCustomOverlayPreset& Preset : CustomPresets)
	{
		CustomArr.Add(MakeShared<FJsonValueObject>(UIForgeMCPPrivate::OverlayPresetToJson(Preset)));
	}

	TArray<TSharedPtr<FJsonValue>> PendingArr;
	for (const FUIForgeMotionRequest& Req : PendingOverlayRequests)
	{
		TSharedPtr<FJsonObject> RObj = MakeShared<FJsonObject>();
		RObj->SetStringField(TEXT("request_id"), Req.RequestId);
		RObj->SetStringField(TEXT("prompt"), Req.Prompt);
		RObj->SetNumberField(TEXT("count"), Req.Count);
		RObj->SetStringField(TEXT("timestamp"), Req.Timestamp);
		PendingArr.Add(MakeShared<FJsonValueObject>(RObj));
	}

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetArrayField(TEXT("built_in"), BuiltInArr);
	Resp->SetArrayField(TEXT("custom"), CustomArr);
	Resp->SetArrayField(TEXT("pending_requests"), PendingArr);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleRequestOverlayPresets(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	TSharedPtr<FJsonObject> Body;
	FString ParseErr;
	if (!ParseJsonBody(Request, Body, ParseErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ParseErr);
		return true;
	}

	FString Prompt;
	if (!Body->TryGetStringField(TEXT("prompt"), Prompt) || Prompt.TrimStartAndEnd().IsEmpty())
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Missing or empty 'prompt' string."));
		return true;
	}

	double CountVal = 3.0;
	Body->TryGetNumberField(TEXT("count"), CountVal);
	const int32 Count = FMath::RoundToInt(UIForgeMCPPrivate::SanitizeFiniteClamp(CountVal, 3.0f, 1.0f, 12.0f));

	FString RequestId;
	FString FullPrompt;
	EnqueueOverlayRequest(Prompt, Count, RequestId, FullPrompt);

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("request_id"), RequestId);
	Resp->SetNumberField(TEXT("count"), Count);
	Resp->SetStringField(TEXT("agent_prompt"), FullPrompt);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleAddOverlayPresets(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	if (Request.Body.Num() == 0)
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Request body is empty; expected overlay preset JSON."));
		return true;
	}
	if (Request.Body.Num() > UIForgeMCPPrivate::MaxJsonBodyBytes)
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Request body exceeds 1 MiB limit."));
		return true;
	}

	FUTF8ToTCHAR Converter(reinterpret_cast<const ANSICHAR*>(Request.Body.GetData()), Request.Body.Num());
	const FString RawBody(Converter.Length(), Converter.Get());

	TArray<FUIForgeCustomOverlayPreset> Incoming;
	FString ParseErr;
	if (!FUIForgePresetCatalog::ParseCustomOverlayPresetsJson(RawBody, Incoming, ParseErr))
	{
		AppendLog(TEXT("/uiforge/v1/presets/overlay"), TEXT("400"), ParseErr, true);
		OnBridgeStateChanged.Broadcast();
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ParseErr);
		return true;
	}

	int32 Added = 0;
	int32 Updated = 0;
	FString SaveErr;
	if (!FUIForgePresetCatalog::UpsertCustomOverlayPresets(Incoming, Added, Updated, SaveErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::ServerError, SaveErr);
		return true;
	}

	const int32 ClearedRequests = PendingOverlayRequests.Num();
	PendingOverlayRequests.Reset();

	AppendLog(TEXT("/uiforge/v1/presets/overlay"), TEXT("200"),
		FString::Printf(TEXT("Added %d, updated %d custom overlay preset(s), cleared %d pending request(s)"), Added, Updated, ClearedRequests));
	OnBridgeStateChanged.Broadcast();
	OnCustomOverlayPresetsChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetNumberField(TEXT("added"), Added);
	Resp->SetNumberField(TEXT("updated"), Updated);
	Resp->SetNumberField(TEXT("count"), Incoming.Num());
	Resp->SetNumberField(TEXT("cleared_requests"), ClearedRequests);
	Resp->SetStringField(TEXT("file"), FUIForgePresetCatalog::GetCustomOverlayPresetsFilePath());
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleListProjects(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	TArray<FUIForgeProjectInfo> Projects;
	FUIForgePresetCatalog::ListUIProjects(Projects);

	TArray<TSharedPtr<FJsonValue>> ProjArr;
	for (const FUIForgeProjectInfo& P : Projects)
	{
		TSharedPtr<FJsonObject> PObj = MakeShared<FJsonObject>();
		PObj->SetStringField(TEXT("name"), P.Name);
		PObj->SetStringField(TEXT("root_path"), P.RootPath);

		auto ToJsonStrArr = [](const TArray<FString>& Arr)
		{
			TArray<TSharedPtr<FJsonValue>> Out;
			for (const FString& S : Arr) { Out.Add(MakeShared<FJsonValueString>(S)); }
			return Out;
		};
		PObj->SetArrayField(TEXT("screen_wbps"), ToJsonStrArr(P.ScreenWBPs));
		PObj->SetArrayField(TEXT("default_themes"), ToJsonStrArr(P.DefaultThemes));
		PObj->SetArrayField(TEXT("variants"), ToJsonStrArr(P.VariantNames));
		ProjArr.Add(MakeShared<FJsonValueObject>(PObj));
	}

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetNumberField(TEXT("count"), ProjArr.Num());
	Resp->SetArrayField(TEXT("projects"), ProjArr);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}
