// Open-source under the MIT License. See LICENSE.

#include "UIForgeStudioHelpers.h"
#include <atomic>
#include "AssetRegistry/ARFilter.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "AssetToolsModule.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/SafeZone.h"
#include "Components/SafeZoneSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/Widget.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Blueprint.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "IAssetTools.h"
#include "K2Node_CallFunction.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Materials/MaterialInterface.h"
#include "Math/RandomStream.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Runtime/Launch/Resources/Version.h"
#include "ScopedTransaction.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "UIForgeController.h"
#include "UIForgeEditorSettings.h"
#include "UIForgeThemeDataAsset.h"
#include "UIForgeWidgetTreeHelper.h"
#include "UObject/SavePackage.h"
#include "WidgetBlueprint.h"

namespace UIForgeHelpersPrivate
{
	float Safe01(float V)
	{
		return FMath::IsFinite(V) ? FMath::Clamp(V, 0.0f, 1.0f) : 0.0f;
	}

	bool IsRelevantLeafWidget(const UWidget* Widget)
	{
		if (!IsValid(Widget))
		{
			return false;
		}
		const FString NameStr = Widget->GetName();
		if (NameStr.StartsWith(TEXT("Size_")) || NameStr.StartsWith(TEXT("LabelSize_")) || NameStr.StartsWith(TEXT("UIF_FXOverlay_")) || NameStr.StartsWith(TEXT("UIF_SliderFill_")))
		{
			return false;
		}
		return Widget->IsA<UButton>()
			|| Widget->IsA<UBorder>()
			|| Widget->IsA<UImage>()
			|| Widget->IsA<UProgressBar>()
			|| Widget->IsA<UTextBlock>();
	}

	UMaterialInterface* SafeLoadUIMat(const TCHAR* ObjectPath)
	{
		if (!ObjectPath || *ObjectPath == TEXT('\0'))
		{
			return nullptr;
		}
		UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, ObjectPath);
		return UUIForgeThemeDataAsset::IsValidUIMaterial(Mat) ? Mat : nullptr;
	}

	UMaterialInterface* SafeLoadUIMatNoWarn(const TCHAR* ObjectPath)
	{
		if (!ObjectPath || *ObjectPath == TEXT('\0'))
		{
			return nullptr;
		}
		const FString PathStr(ObjectPath);
		const FString PackagePath = FPackageName::ObjectPathToPackageName(PathStr);
		if (!FPackageName::IsValidLongPackageName(PackagePath))
		{
			return nullptr;
		}
		if (UMaterialInterface* Found = FindObject<UMaterialInterface>(nullptr, ObjectPath))
		{
			return UUIForgeThemeDataAsset::IsValidUIMaterial(Found) ? Found : nullptr;
		}
		if (!FPackageName::DoesPackageExist(PackagePath))
		{
			return nullptr;
		}
		UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, ObjectPath);
		return UUIForgeThemeDataAsset::IsValidUIMaterial(Mat) ? Mat : nullptr;
	}

	UTexture2D* SafeLoadTex(const TCHAR* ObjectPath)
	{
		if (!ObjectPath || *ObjectPath == TEXT('\0'))
		{
			return nullptr;
		}
		const FString PathStr(ObjectPath);
		const FString PackagePath = FPackageName::ObjectPathToPackageName(PathStr);
		if (!FPackageName::IsValidLongPackageName(PackagePath))
		{
			return nullptr;
		}
		if (UTexture2D* Found = FindObject<UTexture2D>(nullptr, ObjectPath))
		{
			return Found;
		}
		if (!FPackageName::DoesPackageExist(PackagePath))
		{
			return nullptr;
		}
		return LoadObject<UTexture2D>(nullptr, ObjectPath);
	}

	float ClampTermAmpForChannel(EUIForgeMotionChannel Channel, float RawAmp)
	{
		if (!FMath::IsFinite(RawAmp))
		{
			return 0.0f;
		}
		switch (Channel)
		{
		case EUIForgeMotionChannel::TranslateX:
		case EUIForgeMotionChannel::TranslateY:
			return FMath::Clamp(RawAmp, -200.0f, 200.0f);
		case EUIForgeMotionChannel::ScaleX:
		case EUIForgeMotionChannel::ScaleY:
			return FMath::Clamp(RawAmp, -1.0f, 1.0f);
		case EUIForgeMotionChannel::RotateDeg:
			return FMath::Clamp(RawAmp, -180.0f, 180.0f);
		case EUIForgeMotionChannel::Opacity:
			return FMath::Clamp(RawAmp, -1.0f, 1.0f);
		default:
			return 0.0f;
		}
	}

	bool ParseSingleMotionRecipe(const TSharedPtr<FJsonObject>& Obj, FUIForgeCustomMotionRecipe& OutRecipe, FString& OutError)
	{
		if (!Obj.IsValid())
		{
			OutError = TEXT("Motion recipe entry must be a JSON object.");
			return false;
		}

		FString RawId;
		if (!Obj->TryGetStringField(TEXT("preset_id"), RawId))
		{
			Obj->TryGetStringField(TEXT("PresetId"), RawId);
		}
		if (RawId.IsEmpty())
		{
			Obj->TryGetStringField(TEXT("id"), RawId);
		}
		const FString SafeId = FUIForgePresetCatalog::SanitizeSafePackageName(RawId, TEXT(""));
		if (SafeId.IsEmpty())
		{
			OutError = TEXT("Motion recipe is missing a valid 'preset_id' / 'id'.");
			return false;
		}
		OutRecipe.PresetId = FName(*SafeId);

		if (!Obj->TryGetStringField(TEXT("display_name"), OutRecipe.DisplayName))
		{
			if (!Obj->TryGetStringField(TEXT("DisplayName"), OutRecipe.DisplayName))
			{
				Obj->TryGetStringField(TEXT("name"), OutRecipe.DisplayName);
			}
		}
		if (OutRecipe.DisplayName.IsEmpty())
		{
			OutRecipe.DisplayName = SafeId;
		}
		OutRecipe.DisplayName = OutRecipe.DisplayName.Left(64);

		if (!Obj->TryGetStringField(TEXT("description"), OutRecipe.Description))
		{
			Obj->TryGetStringField(TEXT("Description"), OutRecipe.Description);
		}
		OutRecipe.Description = OutRecipe.Description.Left(256);

		if (!Obj->TryGetStringField(TEXT("prompt"), OutRecipe.Prompt))
		{
			Obj->TryGetStringField(TEXT("Prompt"), OutRecipe.Prompt);
		}
		OutRecipe.Prompt = OutRecipe.Prompt.Left(512);

		double CycleSecVal = 2.0;
		if (!Obj->TryGetNumberField(TEXT("cycle_sec"), CycleSecVal))
		{
			if (!Obj->TryGetNumberField(TEXT("CycleSec"), CycleSecVal))
			{
				CycleSecVal = 2.0;
			}
		}
		OutRecipe.CycleSec = FMath::IsFinite(static_cast<float>(CycleSecVal))
			? FMath::Clamp(static_cast<float>(CycleSecVal), 0.1f, 30.0f)
			: 2.0f;

		const TArray<TSharedPtr<FJsonValue>>* TermsArr = nullptr;
		if (!Obj->TryGetArrayField(TEXT("terms"), TermsArr) && !Obj->TryGetArrayField(TEXT("Terms"), TermsArr))
		{
			OutError = FString::Printf(TEXT("Motion recipe '%s' is missing 'terms' array."), *SafeId);
			return false;
		}
		if (!TermsArr || TermsArr->Num() == 0)
		{
			OutError = FString::Printf(TEXT("Motion recipe '%s' has an empty 'terms' array."), *SafeId);
			return false;
		}

		OutRecipe.Terms.Reset();
		const int32 MaxTerms = FMath::Min(TermsArr->Num(), 32);
		for (int32 Idx = 0; Idx < MaxTerms; ++Idx)
		{
			const TSharedPtr<FJsonValue>& TermVal = (*TermsArr)[Idx];
			if (!TermVal.IsValid() || TermVal->Type != EJson::Object)
			{
				OutError = FString::Printf(TEXT("Recipe '%s' term[%d] must be a JSON object."), *SafeId, Idx);
				return false;
			}
			const TSharedPtr<FJsonObject> TermObj = TermVal->AsObject();

			FString ChannelStr;
			if (!TermObj->TryGetStringField(TEXT("channel"), ChannelStr))
			{
				TermObj->TryGetStringField(TEXT("Channel"), ChannelStr);
			}
			EUIForgeMotionChannel Channel = EUIForgeMotionChannel::TranslateY;
			if (!FUIForgePresetCatalog::StringToMotionChannel(ChannelStr, Channel))
			{
				OutError = FString::Printf(TEXT("Recipe '%s' term[%d] has invalid channel '%s'."), *SafeId, Idx, *ChannelStr);
				return false;
			}

			FString WaveStr;
			if (!TermObj->TryGetStringField(TEXT("wave"), WaveStr))
			{
				TermObj->TryGetStringField(TEXT("Wave"), WaveStr);
			}
			EUIForgeMotionWave Wave = EUIForgeMotionWave::Sin;
			if (!FUIForgePresetCatalog::StringToMotionWave(WaveStr, Wave))
			{
				OutError = FString::Printf(TEXT("Recipe '%s' term[%d] has invalid wave '%s'."), *SafeId, Idx, *WaveStr);
				return false;
			}

			double FreqVal = 1.0, AmpVal = 0.0, PhaseVal = 0.0, DecayVal = 0.0;
			if (!TermObj->TryGetNumberField(TEXT("freq"), FreqVal)) { TermObj->TryGetNumberField(TEXT("Freq"), FreqVal); }
			if (!TermObj->TryGetNumberField(TEXT("amp"), AmpVal)) { TermObj->TryGetNumberField(TEXT("Amp"), AmpVal); }
			if (!TermObj->TryGetNumberField(TEXT("phase"), PhaseVal)) { TermObj->TryGetNumberField(TEXT("Phase"), PhaseVal); }
			if (!TermObj->TryGetNumberField(TEXT("decay"), DecayVal)) { TermObj->TryGetNumberField(TEXT("Decay"), DecayVal); }

			FUIForgeCustomMotionTerm Term;
			Term.Channel = Channel;
			Term.Wave = Wave;
			Term.Freq = FMath::IsFinite(static_cast<float>(FreqVal)) ? FMath::Clamp(static_cast<float>(FreqVal), 0.0f, 20.0f) : 1.0f;
			Term.Amp = ClampTermAmpForChannel(Channel, static_cast<float>(AmpVal));
			Term.Phase = FMath::IsFinite(static_cast<float>(PhaseVal)) ? FMath::Clamp(static_cast<float>(PhaseVal), -100.0f, 100.0f) : 0.0f;
			Term.Decay = FMath::IsFinite(static_cast<float>(DecayVal)) ? FMath::Clamp(static_cast<float>(DecayVal), 0.0f, 20.0f) : 0.0f;
			OutRecipe.Terms.Add(Term);
		}

		return true;
	}

	TSharedPtr<FJsonObject> MotionRecipeToJsonObject(const FUIForgeCustomMotionRecipe& Recipe)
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

	float ClampFiniteFloat(double Value, float Fallback, float MinVal, float MaxVal)
	{
		const float FVal = static_cast<float>(Value);
		if (!FMath::IsFinite(FVal))
		{
			return FMath::Clamp(Fallback, MinVal, MaxVal);
		}
		return FMath::Clamp(FVal, MinVal, MaxVal);
	}

	bool IsSafeOverlayMaterialPath(const FString& RawPath)
	{
		if (RawPath.IsEmpty() || RawPath.Len() > 512)
		{
			return false;
		}
		if (RawPath.Contains(TEXT("..")) || RawPath.Contains(TEXT("\\")) || RawPath.Contains(TEXT("//"))
			|| RawPath.Contains(TEXT("/Engine/Transient")) || RawPath.EndsWith(TEXT("/")))
		{
			return false;
		}
		if (!RawPath.StartsWith(TEXT("/UIForgeStudio/")) && !RawPath.StartsWith(TEXT("/Game/")))
		{
			return false;
		}

		static const FString ForbiddenChars = TEXT(":?'\"#*; &=");
		for (const TCHAR Ch : RawPath)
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
		RawPath.ParseIntoArray(Segments, TEXT("/"), true);
		for (const FString& Seg : Segments)
		{
			if (FUIForgePresetCatalog::IsWindowsReservedName(Seg))
			{
				return false;
			}
		}

		const int32 LastSlashIdx = RawPath.Find(TEXT("/"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
		const int32 DotIdx = RawPath.Find(TEXT("."), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
		if (DotIdx != INDEX_NONE)
		{
			if (DotIdx <= LastSlashIdx)
			{
				return false;
			}
			const FString PackagePart = RawPath.Left(DotIdx);
			const FString AssetPart = RawPath.Mid(DotIdx + 1);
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

		return FPackageName::IsValidLongPackageName(RawPath);
	}

	FString NormalizeOverlayObjectPath(const FString& AssetOrObjectPath)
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

	bool ParseJsonColorFlexible(const TSharedPtr<FJsonValue>& Val, FLinearColor& OutColor)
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
				ClampFiniteFloat(R, OutColor.R, 0.0f, 10.0f),
				ClampFiniteFloat(G, OutColor.G, 0.0f, 10.0f),
				ClampFiniteFloat(B, OutColor.B, 0.0f, 10.0f),
				ClampFiniteFloat(A, OutColor.A, 0.0f, 1.0f));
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
					ClampFiniteFloat(R, OutColor.R, 0.0f, 10.0f),
					ClampFiniteFloat(G, OutColor.G, 0.0f, 10.0f),
					ClampFiniteFloat(B, OutColor.B, 0.0f, 10.0f),
					ClampFiniteFloat(A, OutColor.A, 0.0f, 1.0f));
				return true;
			}
		}
		if (Val->Type == EJson::String)
		{
			FString Hex = Val->AsString().TrimStartAndEnd();
			if (Hex.StartsWith(TEXT("#")))
			{
				Hex.RightChopInline(1);
			}
			const int32 HexLen = Hex.Len();
			if (HexLen == 3 || HexLen == 4 || HexLen == 6 || HexLen == 8)
			{
				bool bAllHex = true;
				for (const TCHAR Ch : Hex)
				{
					if (!FChar::IsHexDigit(Ch))
					{
						bAllHex = false;
						break;
					}
				}
				if (bAllHex)
				{
					OutColor = FLinearColor::FromSRGBColor(FColor::FromHex(Hex));
					return true;
				}
			}
		}
		return false;
	}

	bool ParseJsonVec2Flexible(const TSharedPtr<FJsonValue>& Val, FVector2D& OutVec, float MinVal, float MaxVal)
	{
		if (!Val.IsValid())
		{
			return false;
		}
		if (Val->Type == EJson::Number)
		{
			const float Uniform = ClampFiniteFloat(Val->AsNumber(), OutVec.X, MinVal, MaxVal);
			OutVec = FVector2D(Uniform, Uniform);
			return true;
		}
		if (Val->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject>& Obj = Val->AsObject();
			double X = OutVec.X, Y = OutVec.Y;
			Obj->TryGetNumberField(TEXT("x"), X);
			Obj->TryGetNumberField(TEXT("y"), Y);
			OutVec = FVector2D(
				ClampFiniteFloat(X, OutVec.X, MinVal, MaxVal),
				ClampFiniteFloat(Y, OutVec.Y, MinVal, MaxVal));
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
					ClampFiniteFloat(X, OutVec.X, MinVal, MaxVal),
					ClampFiniteFloat(Y, OutVec.Y, MinVal, MaxVal));
				return true;
			}
		}
		return false;
	}

	bool ParseSingleOverlayPreset(const TSharedPtr<FJsonObject>& Obj, FUIForgeCustomOverlayPreset& OutPreset, FString& OutError, bool bValidateMaterialAsset = true)
	{
		if (!Obj.IsValid())
		{
			OutError = TEXT("Overlay preset entry must be a JSON object.");
			return false;
		}

		FString RawId;
		if (!Obj->TryGetStringField(TEXT("preset_id"), RawId))
		{
			Obj->TryGetStringField(TEXT("PresetId"), RawId);
		}
		if (RawId.IsEmpty())
		{
			Obj->TryGetStringField(TEXT("id"), RawId);
		}
		const FString SafeId = FUIForgePresetCatalog::SanitizeSafePackageName(RawId, TEXT(""));
		if (SafeId.IsEmpty())
		{
			OutError = TEXT("Overlay preset is missing a valid 'preset_id' / 'id'.");
			return false;
		}
		OutPreset.PresetId = FName(*SafeId);

		if (!Obj->TryGetStringField(TEXT("display_name"), OutPreset.DisplayName))
		{
			if (!Obj->TryGetStringField(TEXT("DisplayName"), OutPreset.DisplayName))
			{
				Obj->TryGetStringField(TEXT("name"), OutPreset.DisplayName);
			}
		}
		if (OutPreset.DisplayName.IsEmpty())
		{
			OutPreset.DisplayName = SafeId;
		}
		OutPreset.DisplayName = OutPreset.DisplayName.Left(64);

		if (!Obj->TryGetStringField(TEXT("description"), OutPreset.Description))
		{
			Obj->TryGetStringField(TEXT("Description"), OutPreset.Description);
		}
		OutPreset.Description = OutPreset.Description.Left(256);

		if (!Obj->TryGetStringField(TEXT("prompt"), OutPreset.Prompt))
		{
			Obj->TryGetStringField(TEXT("Prompt"), OutPreset.Prompt);
		}
		OutPreset.Prompt = OutPreset.Prompt.Left(512);

		FString RawMatPath;
		if (!Obj->TryGetStringField(TEXT("material_path"), RawMatPath))
		{
			if (!Obj->TryGetStringField(TEXT("MaterialPath"), RawMatPath))
			{
				Obj->TryGetStringField(TEXT("material"), RawMatPath);
			}
		}
		RawMatPath = RawMatPath.TrimStartAndEnd();
		if (!IsSafeOverlayMaterialPath(RawMatPath))
		{
			OutError = FString::Printf(TEXT("Overlay preset '%s' has missing or unsafe 'material_path': '%s'."), *SafeId, *RawMatPath);
			return false;
		}
		OutPreset.MaterialPath = NormalizeOverlayObjectPath(RawMatPath);
		if (bValidateMaterialAsset)
		{
			const FString PkgPath = FPackageName::ObjectPathToPackageName(OutPreset.MaterialPath);
			UMaterialInterface* LoadedMat = FindObject<UMaterialInterface>(nullptr, *OutPreset.MaterialPath);
			if (!IsValid(LoadedMat) && FPackageName::DoesPackageExist(PkgPath))
			{
				LoadedMat = LoadObject<UMaterialInterface>(nullptr, *OutPreset.MaterialPath);
			}
			if (!IsValid(LoadedMat))
			{
				OutError = FString::Printf(TEXT("Overlay preset '%s' references missing or unloadable material_path '%s'."), *SafeId, *OutPreset.MaterialPath);
				return false;
			}
			if (!UUIForgeThemeDataAsset::IsValidUIMaterial(LoadedMat))
			{
				OutError = FString::Printf(TEXT("Overlay preset '%s' material_path '%s' is not a valid MD_UI (User Interface domain) material."), *SafeId, *OutPreset.MaterialPath);
				return false;
			}
		}

		const TSharedPtr<FJsonValue> ColorVal = Obj->HasField(TEXT("color")) ? Obj->TryGetField(TEXT("color")) : Obj->TryGetField(TEXT("Color"));
		if (ColorVal.IsValid() && !ParseJsonColorFlexible(ColorVal, OutPreset.Color))
		{
			OutError = FString::Printf(TEXT("Overlay preset '%s' has invalid 'color'; expected {r,g,b,a}, [r,g,b(,a)], or #RRGGBB(AA)."), *SafeId);
			return false;
		}

		const TSharedPtr<FJsonValue> PadVal = Obj->HasField(TEXT("padding")) ? Obj->TryGetField(TEXT("padding")) : Obj->TryGetField(TEXT("Padding"));
		if (PadVal.IsValid() && !ParseJsonVec2Flexible(PadVal, OutPreset.Padding, -256.0f, 512.0f))
		{
			OutError = FString::Printf(TEXT("Overlay preset '%s' has invalid 'padding'; expected number, [x,y], or {x,y}."), *SafeId);
			return false;
		}

		double NumVal = 0.0;
		if (Obj->TryGetNumberField(TEXT("speed"), NumVal) || Obj->TryGetNumberField(TEXT("Speed"), NumVal))
		{
			OutPreset.Speed = ClampFiniteFloat(NumVal, OutPreset.Speed, 0.0f, 8.0f);
		}
		if (Obj->TryGetNumberField(TEXT("intensity"), NumVal) || Obj->TryGetNumberField(TEXT("Intensity"), NumVal))
		{
			OutPreset.Intensity = ClampFiniteFloat(NumVal, OutPreset.Intensity, 0.0f, 5.0f);
		}
		if (Obj->TryGetNumberField(TEXT("opacity"), NumVal) || Obj->TryGetNumberField(TEXT("Opacity"), NumVal))
		{
			OutPreset.Opacity = ClampFiniteFloat(NumVal, OutPreset.Opacity, 0.0f, 1.0f);
		}
		if (Obj->TryGetNumberField(TEXT("scale"), NumVal) || Obj->TryGetNumberField(TEXT("Scale"), NumVal))
		{
			OutPreset.Scale = ClampFiniteFloat(NumVal, OutPreset.Scale, 0.05f, 16.0f);
		}
		if (Obj->TryGetNumberField(TEXT("feather"), NumVal) || Obj->TryGetNumberField(TEXT("Feather"), NumVal))
		{
			OutPreset.Feather = ClampFiniteFloat(NumVal, OutPreset.Feather, 0.0f, 1.0f);
		}
		if (Obj->TryGetNumberField(TEXT("corner_radius"), NumVal) || Obj->TryGetNumberField(TEXT("CornerRadius"), NumVal))
		{
			OutPreset.CornerRadius = ClampFiniteFloat(NumVal, OutPreset.CornerRadius, 0.0f, 0.5f);
		}
		if (Obj->TryGetNumberField(TEXT("z_offset"), NumVal) || Obj->TryGetNumberField(TEXT("ZOffset"), NumVal))
		{
			OutPreset.ZOffset = FMath::Clamp(FMath::RoundToInt(ClampFiniteFloat(NumVal, static_cast<float>(OutPreset.ZOffset), -10.0f, 10.0f)), -10, 10);
		}

		return true;
	}

	TSharedPtr<FJsonObject> OverlayPresetToJsonObject(const FUIForgeCustomOverlayPreset& Preset)
	{
		TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();
		Obj->SetStringField(TEXT("preset_id"), Preset.PresetId.ToString());
		Obj->SetStringField(TEXT("display_name"), Preset.DisplayName);
		Obj->SetStringField(TEXT("description"), Preset.Description);
		Obj->SetStringField(TEXT("prompt"), Preset.Prompt);
		Obj->SetStringField(TEXT("material_path"), Preset.MaterialPath);

		TSharedPtr<FJsonObject> ColObj = MakeShared<FJsonObject>();
		ColObj->SetNumberField(TEXT("r"), Preset.Color.R);
		ColObj->SetNumberField(TEXT("g"), Preset.Color.G);
		ColObj->SetNumberField(TEXT("b"), Preset.Color.B);
		ColObj->SetNumberField(TEXT("a"), Preset.Color.A);
		Obj->SetObjectField(TEXT("color"), ColObj);

		TSharedPtr<FJsonObject> PadObj = MakeShared<FJsonObject>();
		PadObj->SetNumberField(TEXT("x"), Preset.Padding.X);
		PadObj->SetNumberField(TEXT("y"), Preset.Padding.Y);
		Obj->SetObjectField(TEXT("padding"), PadObj);

		Obj->SetNumberField(TEXT("speed"), Preset.Speed);
		Obj->SetNumberField(TEXT("intensity"), Preset.Intensity);
		Obj->SetNumberField(TEXT("opacity"), Preset.Opacity);
		Obj->SetNumberField(TEXT("scale"), Preset.Scale);
		Obj->SetNumberField(TEXT("feather"), Preset.Feather);
		Obj->SetNumberField(TEXT("corner_radius"), Preset.CornerRadius);
		Obj->SetNumberField(TEXT("z_offset"), Preset.ZOffset);
		return Obj;
	}

	FString NormalizeFolderNoTrailingSlash(const FString& InPath)
	{
		FString Out = InPath.TrimStartAndEnd();
		Out.ReplaceInline(TEXT("\\"), TEXT("/"));
		while (Out.EndsWith(TEXT("/")))
		{
			Out.LeftChopInline(1);
		}
		return Out;
	}

	bool AddOrReplaceLayerByName(FUIForgeElementStyle& Style, const FUIForgeFXLayer& NewLayer)
	{
		for (FUIForgeFXLayer& Existing : Style.FXLayers)
		{
			if (Existing.LayerName == NewLayer.LayerName)
			{
				Existing = NewLayer;
				return true;
			}
		}
		if (Style.FXLayers.Num() < 16)
		{
			Style.FXLayers.Add(NewLayer);
			return true;
		}
		return false;
	}
}

// ============================================================================
// FUIForgeContrastAnalyzer
// ============================================================================

float FUIForgeContrastAnalyzer::ComputeRelativeLuminance(const FLinearColor& Color)
{
	// FLinearColor is already in linear space in UE; clamp safely to [0..1].
	const float R = UIForgeHelpersPrivate::Safe01(Color.R);
	const float G = UIForgeHelpersPrivate::Safe01(Color.G);
	const float B = UIForgeHelpersPrivate::Safe01(Color.B);
	return FMath::Clamp(0.2126f * R + 0.7152f * G + 0.0722f * B, 0.0f, 1.0f);
}

float FUIForgeContrastAnalyzer::ComputeContrastRatio(const FLinearColor& Foreground, const FLinearColor& Background)
{
	const float L1 = ComputeRelativeLuminance(Foreground);
	const float L2 = ComputeRelativeLuminance(Background);
	const float Bright = FMath::Max(L1, L2);
	const float Dark = FMath::Min(L1, L2);
	return (Bright + 0.05f) / (Dark + 0.05f);
}

FUIForgeContrastResult FUIForgeContrastAnalyzer::AnalyzeTextElement(
	FName ElementName,
	const UUIForgeThemeDataAsset* Theme,
	const UWidgetTree* LiveWidgetTree)
{
	FUIForgeContrastResult Result;
	Result.ElementName = ElementName;
	Result.EstimatedBgColor = FLinearColor(0.05f, 0.08f, 0.14f, 1.0f);

	const FUIForgeElementStyle* Style = IsValid(Theme) ? Theme->FindElementStyle(ElementName) : nullptr;
	const UTextBlock* LiveText = nullptr;
	if (IsValid(LiveWidgetTree))
	{
		LiveText = Cast<UTextBlock>(LiveWidgetTree->FindWidget(ElementName));
	}

	// Determine effective foreground text color and font size.
	if (Style && Style->bOverrideTextColor)
	{
		Result.TextColor = Style->TextColor;
	}
	else if (IsValid(LiveText))
	{
		const FSlateColor SlateCol = LiveText->GetColorAndOpacity();
		if (SlateCol.IsColorSpecified())
		{
			Result.TextColor = SlateCol.GetSpecifiedColor();
		}
	}

	if (Style && Style->bOverrideFontSize)
	{
		Result.FontSize = static_cast<float>(FMath::Clamp(Style->FontSize, 6, 140));
	}
	else if (IsValid(LiveText))
	{
		Result.FontSize = FMath::Clamp(LiveText->GetFont().Size, 6.0f, 140.0f);
	}

	Result.bHasOutline = (Style && Style->bOverrideTextOutline && Style->OutlineSize >= 1)
		|| (IsValid(LiveText) && LiveText->GetFont().OutlineSettings.OutlineSize >= 1);

	// Estimate background color from immediate parent panel/border/button (and theme overrides).
	bool bHasBrightFXBump = false;
	if (IsValid(LiveText))
	{
		UWidget* Parent = LiveText->GetParent();
		for (int32 Depth = 0; Depth < 3 && IsValid(Parent); ++Depth, Parent = Parent->GetParent())
		{
			if (const FUIForgeElementStyle* ParentStyle = IsValid(Theme) ? Theme->FindElementStyle(Parent->GetFName()) : nullptr)
			{
				if (ParentStyle->bVisible)
				{
					Result.EstimatedBgColor = ParentStyle->TintColor;
					if (ParentStyle->bOverrideShaderFX && (ParentStyle->WaveAmplitude > 0.01f || ParentStyle->GlowIntensity > 1.2f))
					{
						bHasBrightFXBump = true;
					}
					for (const FUIForgeFXLayer& Layer : ParentStyle->FXLayers)
					{
						if (Layer.bEnabled && Layer.Opacity > 0.25f)
						{
							bHasBrightFXBump = true;
							break;
						}
					}
					break;
				}
			}

			if (const UBorder* Border = Cast<UBorder>(Parent))
			{
				const FLinearColor BC = Border->GetBrushColor();
				if (BC.A > 0.15f)
				{
					Result.EstimatedBgColor = BC;
					break;
				}
			}
			else if (const UButton* Button = Cast<UButton>(Parent))
			{
				const FLinearColor BC = Button->GetBackgroundColor();
				if (BC.A > 0.15f)
				{
					Result.EstimatedBgColor = BC;
					break;
				}
			}
		}
	}

	if (Style)
	{
		for (const FUIForgeFXLayer& Layer : Style->FXLayers)
		{
			if (Layer.bEnabled && Layer.Opacity > 0.25f)
			{
				bHasBrightFXBump = true;
				break;
			}
		}
	}

	Result.bHasFXGlowBump = bHasBrightFXBump;
	FLinearColor EffectiveBg = Result.EstimatedBgColor;
	if (bHasBrightFXBump)
	{
		// Account for bright shader wave/sheen/foil highlights passing behind the label.
		const float Bump = 0.22f;
		EffectiveBg = FLinearColor(
			FMath::Clamp(EffectiveBg.R + Bump, 0.0f, 1.0f),
			FMath::Clamp(EffectiveBg.G + Bump, 0.0f, 1.0f),
			FMath::Clamp(EffectiveBg.B + Bump, 0.0f, 1.0f),
			1.0f);
	}

	Result.ContrastRatio = ComputeContrastRatio(Result.TextColor, EffectiveBg);
	Result.RequiredRatio = (Result.FontSize >= 18.0f) ? 3.0f : 4.5f;

	// A crisp outline (>= 2px) substantially helps legibility over animated shaders.
	const int32 OutlineSize = (Style && Style->bOverrideTextOutline)
		? Style->OutlineSize
		: (IsValid(LiveText) ? LiveText->GetFont().OutlineSettings.OutlineSize : 0);
	const bool bStrongOutline = OutlineSize >= 2;
	Result.bIsLowContrast = !bStrongOutline && (Result.ContrastRatio < Result.RequiredRatio);

	Result.Summary = FString::Printf(
		TEXT("%.1f:1 (req %.1f:1)%s%s"),
		Result.ContrastRatio,
		Result.RequiredRatio,
		bHasBrightFXBump ? TEXT(" • FX glow") : TEXT(""),
		bStrongOutline ? TEXT(" • outlined") : TEXT(""));

	return Result;
}

void FUIForgeContrastAnalyzer::AnalyzeAllTextElements(
	const UUIForgeThemeDataAsset* Theme,
	const UWidgetTree* LiveWidgetTree,
	TArray<FUIForgeContrastResult>& OutResults,
	int32& OutLowContrastCount)
{
	OutResults.Reset();
	OutLowContrastCount = 0;

	TSet<FName> SeenNames;
	if (IsValid(LiveWidgetTree))
	{
		LiveWidgetTree->ForEachWidget([&](UWidget* Widget)
		{
			if (const UTextBlock* TextBlock = Cast<UTextBlock>(Widget))
			{
				const FName Name = TextBlock->GetFName();
				if (!Name.IsNone() && !SeenNames.Contains(Name))
				{
					SeenNames.Add(Name);
					FUIForgeContrastResult R = AnalyzeTextElement(Name, Theme, LiveWidgetTree);
					if (R.bIsLowContrast)
					{
						OutLowContrastCount++;
					}
					OutResults.Add(MoveTemp(R));
				}
			}
		});
	}

	if (IsValid(Theme))
	{
		for (const FUIForgeElementGroup& Group : Theme->ScreenGroups)
		{
			for (const TPair<FName, FUIForgeElementStyle>& Pair : Group.Elements)
			{
				if (SeenNames.Contains(Pair.Key))
				{
					continue;
				}
				const FUIForgeElementStyle& S = Pair.Value;
				const bool bLooksLikeText = S.bOverrideText || S.bOverrideTextColor || S.bOverrideFontSize || S.bOverrideTextOutline
					|| Pair.Key.ToString().StartsWith(TEXT("Txt_")) || Pair.Key.ToString().StartsWith(TEXT("Label_"));
				if (!bLooksLikeText)
				{
					continue;
				}
				SeenNames.Add(Pair.Key);
				FUIForgeContrastResult R = AnalyzeTextElement(Pair.Key, Theme, LiveWidgetTree);
				if (R.bIsLowContrast)
				{
					OutLowContrastCount++;
				}
				OutResults.Add(MoveTemp(R));
			}
		}
	}
}

bool FUIForgeContrastAnalyzer::ApplyAutoOutlineFix(
	UUIForgeThemeDataAsset* Theme,
	FName ElementName,
	const FUIForgeContrastResult& Result,
	bool bBroadcast)
{
	if (!IsValid(Theme) || ElementName.IsNone())
	{
		return false;
	}

	{
		FScopedTransaction Tx(NSLOCTEXT("UIForgeStudio", "AutoOutlineFix", "UI Forge: Auto-Fix Text Contrast"));
		Theme->Modify();

		FUIForgeElementStyle* Style = Theme->FindOrAddElementStyle(TEXT("05. Text Labels"), ElementName);
		if (!Style)
		{
			Tx.Cancel();
			return false;
		}

		const float TextLum = ComputeRelativeLuminance(Result.TextColor);
		const float BgLum = ComputeRelativeLuminance(Result.EstimatedBgColor);
		Style->bOverrideTextOutline = true;
		Style->OutlineSize = 2;

		if (TextLum < 0.25f)
		{
			if (BgLum < 0.35f)
			{
				// Dark-on-dark -> brighten text and keep dark outline.
				Style->bOverrideTextColor = true;
				Style->TextColor = FLinearColor(0.95f, 0.97f, 1.0f, 1.0f);
				Style->OutlineColor = FLinearColor(0.01f, 0.015f, 0.03f, 0.98f);
			}
			else
			{
				// Dark-on-light -> crisp light outline.
				Style->OutlineColor = FLinearColor(0.96f, 0.98f, 1.0f, 0.92f);
			}
		}
		else if (BgLum > 0.65f)
		{
			// Light-on-light -> darken text OR use strong dark outline (never push toward white-on-white).
			Style->OutlineColor = FLinearColor(0.01f, 0.015f, 0.03f, 0.98f);
			if (Result.ContrastRatio < 2.2f)
			{
				Style->bOverrideTextColor = true;
				Style->TextColor = FLinearColor(0.04f, 0.06f, 0.10f, 1.0f);
				Style->OutlineColor = FLinearColor(0.96f, 0.98f, 1.0f, 0.85f);
			}
		}
		else
		{
			Style->OutlineColor = FLinearColor(0.01f, 0.015f, 0.03f, 0.98f);
			if (Result.ContrastRatio < 2.2f)
			{
				Style->bOverrideTextColor = true;
				Style->TextColor = (BgLum < 0.45f)
					? FLinearColor(0.98f, 0.99f, 1.0f, 1.0f)
					: FLinearColor(0.04f, 0.06f, 0.10f, 1.0f);
			}
		}

		Theme->MarkPackageDirty();
	}

	if (bBroadcast)
	{
		Theme->OnThemeChanged.Broadcast(Theme);
	}
	return true;
}

// ============================================================================
// FUIForgeBindingAnalyzer
// ============================================================================

FUIForgeBindingReport FUIForgeBindingAnalyzer::Analyze(
	const UWidgetBlueprint* WidgetBP,
	const UWidgetTree* LiveWidgetTree,
	const UUIForgeThemeDataAsset* Theme)
{
	FUIForgeBindingReport Report;

	// Check Blueprint variables and graphs for UUIForgeController / ApplyUIForgeTheme references.
	if (IsValid(WidgetBP))
	{
		for (const FBPVariableDescription& VarDesc : WidgetBP->NewVariables)
		{
			if (const UClass* VarClass = Cast<UClass>(VarDesc.VarType.PinSubCategoryObject.Get()))
			{
				if (VarClass->IsChildOf(UUIForgeController::StaticClass()))
				{
					Report.bHasControllerReference = true;
					break;
				}
			}
		}

		if (!Report.bHasControllerReference)
		{
			for (const UEdGraph* Graph : WidgetBP->UbergraphPages)
			{
				if (!IsValid(Graph))
				{
					continue;
				}
				for (const UEdGraphNode* Node : Graph->Nodes)
				{
					if (const UK2Node_CallFunction* CallNode = Cast<UK2Node_CallFunction>(Node))
					{
						const FString FuncName = CallNode->FunctionReference.GetMemberName().ToString();
						if (FuncName.Contains(TEXT("ApplyUIForgeTheme")) || FuncName.Contains(TEXT("SwapTheme")))
						{
							Report.bHasControllerReference = true;
							break;
						}
					}
				}
				if (Report.bHasControllerReference)
				{
					break;
				}
			}
		}
	}

	// Count leaf visual widgets vs theme entries.
	const UWidgetTree* TreeToScan = IsValid(LiveWidgetTree) ? LiveWidgetTree : (IsValid(WidgetBP) ? WidgetBP->WidgetTree.Get() : nullptr);
	if (IsValid(TreeToScan))
	{
		TreeToScan->ForEachWidget([&](UWidget* Widget)
		{
			if (!UIForgeHelpersPrivate::IsRelevantLeafWidget(Widget))
			{
				return;
			}
			const FName ElemName = Widget->GetFName();
			if (ElemName.IsNone())
			{
				return;
			}
			Report.TotalLeafCount++;
			if (IsValid(Theme) && Theme->FindElementStyle(ElemName) != nullptr)
			{
				Report.MappedCount++;
			}
			else
			{
				Report.UnmappedWidgetNames.Add(ElemName);
			}
		});
	}

	// Determine overall status.
	if (!IsValid(Theme) || Report.TotalLeafCount == 0)
	{
		Report.Status = EUIForgeBindingStatus::Unbound;
		Report.SummaryText = TEXT("UNBOUND • No active Theme / widgets");
	}
	else if (Report.MappedCount == 0)
	{
		Report.Status = EUIForgeBindingStatus::Unbound;
		Report.SummaryText = Report.bHasControllerReference
			? FString::Printf(TEXT("UNBOUND • 0/%d mapped"), Report.TotalLeafCount)
			: FString::Printf(TEXT("UNBOUND • No UUIForgeController (%d unmapped)"), Report.TotalLeafCount);
	}
	else if (Report.UnmappedWidgetNames.Num() > 0)
	{
		Report.Status = EUIForgeBindingStatus::Partial;
		Report.SummaryText = Report.bHasControllerReference
			? FString::Printf(TEXT("PARTIAL • %d unmapped (%d/%d)"),
				Report.UnmappedWidgetNames.Num(), Report.MappedCount, Report.TotalLeafCount)
			: FString::Printf(TEXT("PARTIAL • No UUIForgeController wired (%d/%d named)"),
				Report.MappedCount, Report.TotalLeafCount);
	}
	else if (!Report.bHasControllerReference)
	{
		Report.Status = EUIForgeBindingStatus::Partial;
		Report.SummaryText = FString::Printf(TEXT("PARTIAL • No UUIForgeController wired (%d/%d named)"),
			Report.MappedCount, Report.TotalLeafCount);
	}
	else
	{
		Report.Status = EUIForgeBindingStatus::Bound;
		Report.SummaryText = FString::Printf(TEXT("BOUND • %d/%d"), Report.MappedCount, Report.TotalLeafCount);
	}

	return Report;
}

// ============================================================================
// FUIForgeProChecklistAnalyzer
// ============================================================================

FUIForgeProChecklistReport FUIForgeProChecklistAnalyzer::Analyze(
	const UWidgetBlueprint* WidgetBP,
	const UWidgetTree* LiveWidgetTree,
	const UUIForgeThemeDataAsset* Theme,
	const TMap<FName, FVector2D>* LiveButtonSizes)
{
	FUIForgeProChecklistReport Report;
	Report.Items.Reserve(7);

	const UWidgetTree* TreeToScan = IsValid(LiveWidgetTree)
		? LiveWidgetTree
		: (IsValid(WidgetBP) ? WidgetBP->WidgetTree.Get() : nullptr);

	auto AddItem = [&Report](bool bPassed, const FString& Title, const FString& Detail, TArray<FName> Offenders = {})
	{
		FUIForgeChecklistItem Item;
		Item.bPassed = bPassed;
		Item.Title = Title;
		Item.Detail = Detail;
		Item.OffendingElements = MoveTemp(Offenders);
		if (bPassed)
		{
			Report.PassCount++;
		}
		Report.Items.Add(MoveTemp(Item));
	};

	// 1. 4/8px grid alignment on Theme PositionOffset values
	{
		TArray<FName> GridOffenders;
		const bool bHasTheme = IsValid(Theme);
		if (bHasTheme)
		{
			for (const FUIForgeElementGroup& Group : Theme->ScreenGroups)
			{
				for (const TPair<FName, FUIForgeElementStyle>& Pair : Group.Elements)
				{
					const FVector2D Off = Pair.Value.PositionOffset;
					if (!FMath::IsFinite(Off.X) || !FMath::IsFinite(Off.Y))
					{
						GridOffenders.AddUnique(Pair.Key);
						continue;
					}
					const bool bAlignedX = FMath::IsNearlyZero(FMath::Fmod(FMath::Abs(Off.X), 4.0f), 0.1f);
					const bool bAlignedY = FMath::IsNearlyZero(FMath::Fmod(FMath::Abs(Off.Y), 4.0f), 0.1f);
					if (!bAlignedX || !bAlignedY)
					{
						GridOffenders.AddUnique(Pair.Key);
					}
				}
			}
		}
		const bool bPass = bHasTheme && (GridOffenders.Num() == 0);
		AddItem(
			bPass,
			TEXT("4/8px Grid Alignment"),
			!bHasTheme
				? TEXT("No Theme Data Asset provided for 4px grid check.")
				: (bPass ? TEXT("All PositionOffset values align to 4px grid.") : FString::Printf(TEXT("%d element(s) off 4px grid."), GridOffenders.Num())),
			MoveTemp(GridOffenders));
	}

	// 2. USafeZone root presence in active WBP_* (or live widget tree)
	{
		const UWidget* Root = IsValid(WidgetBP) && IsValid(WidgetBP->WidgetTree)
			? WidgetBP->WidgetTree->RootWidget.Get()
			: (IsValid(LiveWidgetTree) ? LiveWidgetTree->RootWidget.Get() : nullptr);
		const bool bHasSafeZone = IsValid(Root) && Root->IsA<USafeZone>();
		AddItem(
			bHasSafeZone,
			TEXT("USafeZone Root"),
			bHasSafeZone
				? TEXT("Root widget is wrapped in USafeZone.")
				: TEXT("Use 'Wrap SafeZone' on WBP_* to protect notches & home bars."));
	}

	// 3. >= 48x48px touch targets on UButtons
	{
		TArray<FName> SmallButtons;
		TArray<FName> UnresolvedButtons;
		if (IsValid(TreeToScan))
		{
			TreeToScan->ForEachWidget([&](UWidget* W)
			{
				if (!W || !W->IsA<UButton>())
				{
					return;
				}
				const FName BtnName = W->GetFName();
				FVector2D Size = FVector2D::ZeroVector;
				if (LiveButtonSizes)
				{
					if (const FVector2D* FoundLive = LiveButtonSizes->Find(BtnName))
					{
						Size = *FoundLive;
					}
				}
				if (Size.X < 1.0f || Size.Y < 1.0f)
				{
					if (const FUIForgeElementStyle* S = IsValid(Theme) ? Theme->FindElementStyle(BtnName) : nullptr)
					{
						if (S->SizeOverride.X > 1.0f && S->SizeOverride.Y > 1.0f)
						{
							Size = S->SizeOverride;
						}
					}
				}
				if (Size.X < 1.0f || Size.Y < 1.0f)
				{
					if (const UCanvasPanelSlot* CS = Cast<UCanvasPanelSlot>(W->Slot))
					{
						Size = CS->GetSize();
					}
					else if (const USizeBox* SB = Cast<USizeBox>(W->GetParent()))
					{
						if (SB->IsWidthOverride() && SB->IsHeightOverride())
						{
							Size = FVector2D(SB->GetWidthOverride(), SB->GetHeightOverride());
						}
					}
				}
				if (Size.X < 1.0f || Size.Y < 1.0f)
				{
					UnresolvedButtons.AddUnique(BtnName);
				}
				else if (Size.X < 48.0f || Size.Y < 48.0f)
				{
					SmallButtons.AddUnique(BtnName);
				}
			});
		}
		TArray<FName> Offenders = SmallButtons;
		for (const FName& UnresName : UnresolvedButtons)
		{
			Offenders.AddUnique(UnresName);
		}
		const bool bPass = (SmallButtons.Num() == 0 && UnresolvedButtons.Num() == 0);
		FString Detail;
		if (bPass)
		{
			Detail = TEXT("All interactive buttons meet 48x48px minimum.");
		}
		else if (SmallButtons.Num() > 0 && UnresolvedButtons.Num() > 0)
		{
			Detail = FString::Printf(TEXT("%d button(s) smaller than 48x48px and %d with unresolved size."), SmallButtons.Num(), UnresolvedButtons.Num());
		}
		else if (UnresolvedButtons.Num() > 0)
		{
			Detail = FString::Printf(TEXT("%d button(s) have unresolved size (< 1px); set explicit size or measure live layout."), UnresolvedButtons.Num());
		}
		else
		{
			Detail = FString::Printf(TEXT("%d button(s) smaller than 48x48px."), SmallButtons.Num());
		}
		AddItem(
			bPass,
			TEXT("Touch Targets >= 48x48px"),
			Detail,
			MoveTemp(Offenders));
	}

	// 4. Text outline over animated FX
	{
		TArray<FName> NoOutlineOverFX;
		TArray<FUIForgeContrastResult> ContrastResults;
		int32 LowCount = 0;
		FUIForgeContrastAnalyzer::AnalyzeAllTextElements(Theme, TreeToScan, ContrastResults, LowCount);
		for (const FUIForgeContrastResult& CR : ContrastResults)
		{
			if (CR.bHasFXGlowBump && !CR.bHasOutline)
			{
				NoOutlineOverFX.AddUnique(CR.ElementName);
			}
		}
		const bool bPass = (NoOutlineOverFX.Num() == 0);
		AddItem(
			bPass,
			TEXT("FX Text Outlines"),
			bPass ? TEXT("Labels over animated FX have outlines.") : FString::Printf(TEXT("%d FX label(s) missing outline."), NoOutlineOverFX.Num()),
			MoveTemp(NoOutlineOverFX));

		// 5. WCAG contrast pass
		TArray<FName> LowContrastNames;
		for (const FUIForgeContrastResult& CR : ContrastResults)
		{
			if (CR.bIsLowContrast)
			{
				LowContrastNames.AddUnique(CR.ElementName);
			}
		}
		const bool bContrastPass = (LowContrastNames.Num() == 0);
		AddItem(
			bContrastPass,
			TEXT("WCAG Contrast Pass"),
			bContrastPass ? TEXT("All text labels meet WCAG legibility ratio.") : FString::Printf(TEXT("%d label(s) below contrast ratio."), LowContrastNames.Num()),
			MoveTemp(LowContrastNames));
	}

	// 6. UUIForgeController binding check
	{
		const FUIForgeBindingReport BindReport = FUIForgeBindingAnalyzer::Analyze(WidgetBP, TreeToScan, Theme);
		const bool bPass = (BindReport.Status == EUIForgeBindingStatus::Bound) || BindReport.bHasControllerReference;
		AddItem(
			bPass,
			TEXT("Controller Binding"),
			BindReport.SummaryText,
			BindReport.UnmappedWidgetNames);
	}

	// 7. Center Pivot (0.5, 0.5) check
	{
		TArray<FName> OffPivotWidgets;
		if (IsValid(TreeToScan))
		{
			TreeToScan->ForEachWidget([&](UWidget* W)
			{
				if (!UIForgeHelpersPrivate::IsRelevantLeafWidget(W))
				{
					return;
				}
				const FVector2D Pivot = W->GetRenderTransformPivot();
				if (!Pivot.Equals(FVector2D(0.5f, 0.5f), 0.01f) && !FMath::IsNearlyZero(W->GetRenderTransformAngle(), 0.25f))
				{
					OffPivotWidgets.AddUnique(W->GetFName());
				}
			});
		}
		const bool bPass = (OffPivotWidgets.Num() == 0);
		AddItem(
			bPass,
			TEXT("Center Pivot (0.5, 0.5)"),
			bPass ? TEXT("Controller enforces center pivot (0.5, 0.5) cleanly.") : FString::Printf(TEXT("%d rotated widget(s) use non-center pivot."), OffPivotWidgets.Num()),
			MoveTemp(OffPivotWidgets));
	}

	Report.TotalChecks = Report.Items.Num();
	return Report;
}

bool FUIForgeProChecklistAnalyzer::WrapWidgetBlueprintRootInSafeZone(UWidgetBlueprint* WidgetBP, FString& OutMessage)
{
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree) || !IsValid(WidgetBP->WidgetTree->RootWidget))
	{
		OutMessage = TEXT("Select a valid custom WidgetBlueprint (WBP_*) with a root widget first.");
		return false;
	}
	if (!FUIForgeWidgetTreeHelper::IsMutableGamePackage(WidgetBP))
	{
		OutMessage = TEXT("Cannot modify read-only or plugin WidgetBlueprint. Only mutable /Game/... packages can be wrapped in SafeZone.");
		return false;
	}

	if (WidgetBP->WidgetTree->RootWidget->IsA<USafeZone>())
	{
		OutMessage = TEXT("Already wrapped in SafeZone.");
		return true;
	}

	FScopedTransaction Tx(NSLOCTEXT("UIForgeStudio", "WrapRootInSafeZone", "UI Forge: Wrap Root Widget in SafeZone"));
	WidgetBP->Modify();
	WidgetBP->WidgetTree->Modify();

	UWidget* OldRoot = WidgetBP->WidgetTree->RootWidget;
	const FName UniqueName = MakeUniqueObjectName(WidgetBP->WidgetTree, USafeZone::StaticClass(), TEXT("SafeZone_Root"));
	USafeZone* SafeZone = WidgetBP->WidgetTree->ConstructWidget<USafeZone>(USafeZone::StaticClass(), UniqueName);
	if (!IsValid(SafeZone))
	{
		Tx.Cancel();
		OutMessage = TEXT("Failed to construct USafeZone widget.");
		return false;
	}

	SafeZone->SetSidesToPad(true, true, true, true);
	OldRoot->Modify();
	SafeZone->SetContent(OldRoot);
	if (SafeZone->GetContent() != OldRoot)
	{
		if (!IsEngineExitRequested() && !IsGarbageCollecting() && UObjectInitialized())
		{
			SafeZone->MarkAsGarbage();
		}
		Tx.Cancel();
		OutMessage = TEXT("Failed to attach existing root widget inside USafeZone.");
		return false;
	}
	WidgetBP->WidgetTree->RootWidget = SafeZone;
	if (USafeZoneSlot* SZSlot = Cast<USafeZoneSlot>(OldRoot->Slot))
	{
		SZSlot->SetHorizontalAlignment(HAlign_Fill);
		SZSlot->SetVerticalAlignment(VAlign_Fill);
	}

#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 6
	if (IsValid(WidgetBP->WidgetTree))
	{
		WidgetBP->WidgetTree->ForEachWidget([WidgetBP](UWidget* W)
		{
			if (IsValid(W) && !W->GetFName().IsNone() && !WidgetBP->WidgetVariableNameToGuidMap.Contains(W->GetFName()))
			{
				WidgetBP->OnVariableAdded(W->GetFName());
			}
		});
	}
#endif

	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(WidgetBP);
	FKismetEditorUtilities::CompileBlueprint(WidgetBP);
	OutMessage = FString::Printf(TEXT("Wrapped '%s' root in %s and recompiled."), *WidgetBP->GetName(), *SafeZone->GetName());
	return true;
}

// ============================================================================
// FUIForgePresetCatalog
// ============================================================================

const TArray<FUIForgeQuickPreset>& FUIForgePresetCatalog::GetQuickPresets()
{
	static TArray<FUIForgeQuickPreset> Presets = {
		{ TEXT("None"),         NSLOCTEXT("UIForge", "PresetNone", "None (Clean)"),        NSLOCTEXT("UIForge", "PresetNoneD", "Clears FX layers and resets idle pulse."),                       FLinearColor(0.55f, 0.63f, 0.72f, 1.0f) },
		{ TEXT("IdlePulse"),    NSLOCTEXT("UIForge", "PresetPulse", "Idle Pulse"),         NSLOCTEXT("UIForge", "PresetPulseD", "Gentle breathing scale pulse for focal CTAs."),                  FLinearColor(0.13f, 0.83f, 0.93f, 1.0f) },
		{ TEXT("NeonWave"),     NSLOCTEXT("UIForge", "PresetNeonWave", "Neon Wave"),       NSLOCTEXT("UIForge", "PresetNeonWaveD", "Cyber teal MD_UI shader + smooth Float Bob motion."),         FLinearColor(0.10f, 0.88f, 0.98f, 1.0f) },
		{ TEXT("FlameShimmer"), NSLOCTEXT("UIForge", "PresetFlame", "Flame Shimmer"),      NSLOCTEXT("UIForge", "PresetFlameD", "Emissive molten MD_UI shader + Heartbeat pulse motion."),       FLinearColor(0.96f, 0.45f, 0.09f, 1.0f) },
		{ TEXT("GlassSheen"),   NSLOCTEXT("UIForge", "PresetGlass", "Glass Sheen"),        NSLOCTEXT("UIForge", "PresetGlassD", "Frosted liquid glass MD_UI shader + Figure-8 Drift motion."),   FLinearColor(0.56f, 0.82f, 1.0f, 1.0f) },
		{ TEXT("ElectricRim"),  NSLOCTEXT("UIForge", "PresetElectric", "Electric Rim"),    NSLOCTEXT("UIForge", "PresetElectricD", "Periodic Attention Wiggle motion burst (no overlay box)."),   FLinearColor(0.22f, 0.95f, 0.86f, 1.0f) },
		{ TEXT("BouncePress"),  NSLOCTEXT("UIForge", "PresetBounce", "Bounce Press"),      NSLOCTEXT("UIForge", "PresetBounceD", "Snappy hover/press juice + Pop Bounce motion."),              FLinearColor(0.96f, 0.62f, 0.04f, 1.0f) },
		{ TEXT("MythicAura"),   NSLOCTEXT("UIForge", "PresetMythic", "Mythic Aura"),       NSLOCTEXT("UIForge", "PresetMythicD", "Royal gold MD_UI shader + Soft Pulse and Pendulum Sway."),      FLinearColor(0.98f, 0.78f, 0.24f, 1.0f) }
	};
	return Presets;
}

const TArray<FUIForgeFXLayerPreset>& FUIForgePresetCatalog::GetFXLayerPresets()
{
	static TArray<FUIForgeFXLayerPreset> Presets = {
		{
			TEXT("SoftHalo"),
			NSLOCTEXT("UIForge", "FXSoftPulse", "Soft Pulse"),
			NSLOCTEXT("UIForge", "FXSoftPulseD", "Smooth idle breathing uniform scale pulse (pure motion, no overlay)."),
			EUIForgeFXLayerType::PulseScale,
			EUIForgeFXBlendMode::Additive,
			nullptr,
			nullptr,
			0.85f, 1.0f, 1.0f, FLinearColor::White, 0
		},
		{
			TEXT("HitShake"),
			NSLOCTEXT("UIForge", "FXShake", "Hit Shake"),
			NSLOCTEXT("UIForge", "FXShakeD", "Crisp combat jitter shake (pure motion, no overlay)."),
			EUIForgeFXLayerType::ShakeJitter,
			EUIForgeFXBlendMode::Additive,
			nullptr,
			nullptr,
			0.65f, 1.4f, 1.0f, FLinearColor::White, 0
		},
		{
			TEXT("Heartbeat"),
			NSLOCTEXT("UIForge", "FXHeartbeat", "Heartbeat"),
			NSLOCTEXT("UIForge", "FXHeartbeatD", "Periodic lub-dub double-beat scale pulse with calm rest interval."),
			EUIForgeFXLayerType::Heartbeat,
			EUIForgeFXBlendMode::Additive,
			nullptr,
			nullptr,
			0.85f, 1.0f, 1.0f, FLinearColor::White, 0
		},
		{
			TEXT("PopBounce"),
			NSLOCTEXT("UIForge", "FXPopBounce", "Pop Bounce"),
			NSLOCTEXT("UIForge", "FXPopBounceD", "Snappy squash-and-stretch micro-pulse with a light upward hop."),
			EUIForgeFXLayerType::BouncePop,
			EUIForgeFXBlendMode::Additive,
			nullptr,
			nullptr,
			0.80f, 1.0f, 1.0f, FLinearColor::White, 0
		},
		{
			TEXT("FloatBob"),
			NSLOCTEXT("UIForge", "FXFloatBob", "Float Bob"),
			NSLOCTEXT("UIForge", "FXFloatBobD", "Smooth vertical sine floating motion."),
			EUIForgeFXLayerType::FloatBob,
			EUIForgeFXBlendMode::Additive,
			nullptr,
			nullptr,
			0.80f, 1.0f, 1.0f, FLinearColor::White, 0
		},
		{
			TEXT("PendulumSway"),
			NSLOCTEXT("UIForge", "FXPendulumSway", "Pendulum Sway"),
			NSLOCTEXT("UIForge", "FXPendulumSwayD", "Gentle rocking pendulum rotation around center pivot."),
			EUIForgeFXLayerType::SwayTilt,
			EUIForgeFXBlendMode::Additive,
			nullptr,
			nullptr,
			0.75f, 1.0f, 1.0f, FLinearColor::White, 0
		},
		{
			TEXT("WiggleAttn"),
			NSLOCTEXT("UIForge", "FXWiggleAttn", "Attention Wiggle"),
			NSLOCTEXT("UIForge", "FXWiggleAttnD", "Periodic damped wiggle burst to draw attention to CTAs."),
			EUIForgeFXLayerType::WiggleAttn,
			EUIForgeFXBlendMode::Additive,
			nullptr,
			nullptr,
			0.85f, 1.0f, 1.0f, FLinearColor::White, 0
		},
		{
			TEXT("ImpactPunch"),
			NSLOCTEXT("UIForge", "FXImpactPunch", "Impact Punch"),
			NSLOCTEXT("UIForge", "FXImpactPunchD", "Quick recoil pop and exponential settle on scale and Y offset."),
			EUIForgeFXLayerType::ImpactPunch,
			EUIForgeFXBlendMode::Additive,
			nullptr,
			nullptr,
			0.85f, 1.0f, 1.0f, FLinearColor::White, 0
		},
		{
			TEXT("OpacityPulse"),
			NSLOCTEXT("UIForge", "FXOpacityPulse", "Opacity Pulse"),
			NSLOCTEXT("UIForge", "FXOpacityPulseD", "Smooth breathing alpha fade between 1.0 and 0.72."),
			EUIForgeFXLayerType::OpacityPulse,
			EUIForgeFXBlendMode::Translucent,
			nullptr,
			nullptr,
			0.80f, 1.0f, 1.0f, FLinearColor::White, 0
		},
		{
			TEXT("BreathDrift"),
			NSLOCTEXT("UIForge", "FXBreathDrift", "Figure-8 Drift"),
			NSLOCTEXT("UIForge", "FXBreathDriftD", "Subtle Lissajous figure-8 micro-drift motion."),
			EUIForgeFXLayerType::DriftOrbit,
			EUIForgeFXBlendMode::Additive,
			nullptr,
			nullptr,
			0.75f, 1.0f, 1.0f, FLinearColor::White, 0
		}
	};
	return Presets;
}

const TArray<FUIForgeOverlayPresetInfo>& FUIForgePresetCatalog::GetOverlayFXPresets()
{
	static TArray<FUIForgeOverlayPresetInfo> Presets = {
		{
			TEXT("AuraGlow"),
			TEXT("Aura Glow"),
			TEXT("Soft adaptive outer aura halo expanding around any widget size."),
			TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_AuraGlow.M_UIF_AuraGlow"),
			FLinearColor(1.0f, 0.82f, 0.35f, 1.0f),
			FVector2D(28.0f, 28.0f),
			1.0f, 1.15f, 1.0f, 0.45f, 0.85f
		},
		{
			TEXT("LightRays"),
			TEXT("Light Rays"),
			TEXT("Rotating volumetric sunburst rays centered behind rewards and CTAs."),
			TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_LightRays.M_UIF_LightRays"),
			FLinearColor(1.0f, 0.88f, 0.45f, 1.0f),
			FVector2D(48.0f, 48.0f),
			0.65f, 1.0f, 1.0f, 0.40f, 0.78f
		},
		{
			TEXT("FallingParticles"),
			TEXT("Falling Particles"),
			TEXT("Aspect-corrected drifting snow, embers, or sparkle particles."),
			TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_FallingParticles.M_UIF_FallingParticles"),
			FLinearColor(0.95f, 0.96f, 1.0f, 1.0f),
			FVector2D(16.0f, 16.0f),
			1.0f, 1.0f, 1.0f, 0.30f, 0.85f
		},
		{
			TEXT("DiagonalSweep"),
			TEXT("Diagonal Sweep"),
			TEXT("Glossy angled light sheen sweeping across buttons and cards."),
			TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_DiagonalSweep.M_UIF_DiagonalSweep"),
			FLinearColor(1.0f, 0.96f, 0.88f, 1.0f),
			FVector2D(4.0f, 4.0f),
			0.9f, 1.1f, 1.0f, 0.35f, 0.75f
		},
		{
			TEXT("RingPulse"),
			TEXT("Ring Pulse"),
			TEXT("Expanding shockwave ring pulse keeping circular aspect on wide widgets."),
			TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_RingPulse.M_UIF_RingPulse"),
			FLinearColor(0.91f, 0.365f, 0.247f, 1.0f),
			FVector2D(32.0f, 32.0f),
			1.1f, 1.0f, 1.0f, 0.35f, 0.85f
		},
		{
			TEXT("RadialSegments"),
			TEXT("Radial Segments"),
			TEXT("Spinning segmented dial ring for selection highlights and gauges."),
			TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_RadialSegments.M_UIF_RadialSegments"),
			FLinearColor(0.83f, 0.66f, 0.31f, 1.0f),
			FVector2D(28.0f, 28.0f),
			0.8f, 1.0f, 1.0f, 0.28f, 0.85f
		},
		{
			TEXT("BlindWipe"),
			TEXT("Blind Wipe"),
			TEXT("Stylized venetian-blind animated highlight wipe."),
			TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_BlindWipe.M_UIF_BlindWipe"),
			FLinearColor(0.92f, 0.90f, 0.85f, 1.0f),
			FVector2D(0.0f, 0.0f),
			1.0f, 0.95f, 1.0f, 0.30f, 0.65f
		},
		{
			TEXT("WaveWarp"),
			TEXT("Wave Warp"),
			TEXT("Rippling harmonic energy wave overlay."),
			TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_WaveWarp.M_UIF_WaveWarp"),
			FLinearColor(0.45f, 0.82f, 0.95f, 1.0f),
			FVector2D(12.0f, 12.0f),
			1.1f, 1.0f, 1.2f, 0.38f, 0.70f
		},
		{
			TEXT("HalftoneShimmer"),
			TEXT("Halftone Shimmer"),
			TEXT("Comic/editorial halftone dot shimmer pattern."),
			TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_HalftoneShimmer.M_UIF_HalftoneShimmer"),
			FLinearColor(1.0f, 0.78f, 0.32f, 1.0f),
			FVector2D(6.0f, 6.0f),
			0.85f, 1.0f, 1.4f, 0.32f, 0.72f
		},
		{
			TEXT("HexGridPulse"),
			TEXT("Hex Grid Pulse"),
			TEXT("Tactical hexagonal lattice pulse for sci-fi shields and tech cards."),
			TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_HexGridPulse.M_UIF_HexGridPulse"),
			FLinearColor(0.37f, 0.65f, 0.47f, 1.0f),
			FVector2D(8.0f, 8.0f),
			0.95f, 1.05f, 1.2f, 0.35f, 0.78f
		},
		{
			TEXT("CheckerWipe"),
			TEXT("Checker Wipe"),
			TEXT("Crisp animated checkerboard sheen sweep for arcade feedback."),
			TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_CheckerWipe.M_UIF_CheckerWipe"),
			FLinearColor(1.0f, 0.92f, 0.78f, 1.0f),
			FVector2D(0.0f, 0.0f),
			1.0f, 0.95f, 1.2f, 0.25f, 0.65f
		}
	};
	return Presets;
}

bool FUIForgePresetCatalog::ApplyOverlayFXPresetToStyle(FUIForgeElementStyle& Style, const FName& PresetId)
{
	const FUIForgeOverlayPresetInfo* FoundPreset = nullptr;
	for (const FUIForgeOverlayPresetInfo& Preset : GetOverlayFXPresets())
	{
		if (Preset.PresetId == PresetId)
		{
			FoundPreset = &Preset;
			break;
		}
	}
	if (!FoundPreset)
	{
		return false;
	}

	UMaterialInterface* Mat = UIForgeHelpersPrivate::SafeLoadUIMatNoWarn(*FoundPreset->MaterialPath);
	if (!IsValid(Mat))
	{
		return false;
	}

	FUIForgeFXLayer Layer;
	Layer.LayerName = FoundPreset->PresetId;
	Layer.bEnabled = true;
	Layer.LayerType = EUIForgeFXLayerType::MaterialOverlay;
	Layer.BlendMode = EUIForgeFXBlendMode::Additive;
	Layer.Material = Mat;
	Layer.Sprite = nullptr;
	Layer.Opacity = FoundPreset->DefaultOpacity;
	Layer.Speed = FoundPreset->DefaultSpeed;
	Layer.Intensity = FoundPreset->DefaultIntensity;
	Layer.TintColor = FoundPreset->DefaultColor;
	static const FName AuraGlowId(TEXT("AuraGlow"));
	static const FName LightRaysId(TEXT("LightRays"));
	static const FName RingPulseId(TEXT("RingPulse"));
	const bool bRenderBehindWidget = (FoundPreset->PresetId == AuraGlowId || FoundPreset->PresetId == LightRaysId || FoundPreset->PresetId == RingPulseId);
	Layer.ZOffset = bRenderBehindWidget ? -1 : 1;
	Layer.bIsOverlayEffect = true;
	Layer.OverlayPadding = FoundPreset->DefaultPadding;
	Layer.OverlayScale = FoundPreset->DefaultScale;
	Layer.OverlayFeather = FoundPreset->DefaultFeather;
	Layer.OverlayColor = FoundPreset->DefaultColor;

	Style.bEnableMaterialAnimation = true;
	return UIForgeHelpersPrivate::AddOrReplaceLayerByName(Style, Layer);
}

FVector2D FUIForgePresetCatalog::ComputeCompensatedAnchorOffset(
	const FVector2D& CanvasSize,
	const FVector2D& CurrentTopLeft,
	const FVector2D& WidgetSize,
	EUIForgeAnchorPreset NewPreset,
	const FVector2D& BaseCanvasPos)
{
	const FVector2D SafeCanvas(
		FMath::IsFinite(CanvasSize.X) ? FMath::Max(1.0f, CanvasSize.X) : 1920.0f,
		FMath::IsFinite(CanvasSize.Y) ? FMath::Max(1.0f, CanvasSize.Y) : 1080.0f);
	const FVector2D SafeTopLeft(
		FMath::IsFinite(CurrentTopLeft.X) ? CurrentTopLeft.X : 0.0f,
		FMath::IsFinite(CurrentTopLeft.Y) ? CurrentTopLeft.Y : 0.0f);
	const FVector2D SafeWidgetSize(
		FMath::IsFinite(WidgetSize.X) ? FMath::Max(0.0f, WidgetSize.X) : 0.0f,
		FMath::IsFinite(WidgetSize.Y) ? FMath::Max(0.0f, WidgetSize.Y) : 0.0f);
	const FVector2D SafeBasePos(
		FMath::IsFinite(BaseCanvasPos.X) ? BaseCanvasPos.X : 0.0f,
		FMath::IsFinite(BaseCanvasPos.Y) ? BaseCanvasPos.Y : 0.0f);

	if (NewPreset == EUIForgeAnchorPreset::StretchFill)
	{
		return FVector2D::ZeroVector;
	}

	FVector2D AnchorFrac(0.0f, 0.0f);
	FVector2D NewAlign(0.0f, 0.0f);
	switch (NewPreset)
	{
	case EUIForgeAnchorPreset::TopLeft:      AnchorFrac = FVector2D(0.0f, 0.0f); NewAlign = FVector2D(0.0f, 0.0f); break;
	case EUIForgeAnchorPreset::TopCenter:    AnchorFrac = FVector2D(0.5f, 0.0f); NewAlign = FVector2D(0.5f, 0.0f); break;
	case EUIForgeAnchorPreset::TopRight:     AnchorFrac = FVector2D(1.0f, 0.0f); NewAlign = FVector2D(1.0f, 0.0f); break;
	case EUIForgeAnchorPreset::CenterLeft:   AnchorFrac = FVector2D(0.0f, 0.5f); NewAlign = FVector2D(0.0f, 0.5f); break;
	case EUIForgeAnchorPreset::Center:       AnchorFrac = FVector2D(0.5f, 0.5f); NewAlign = FVector2D(0.5f, 0.5f); break;
	case EUIForgeAnchorPreset::CenterRight:  AnchorFrac = FVector2D(1.0f, 0.5f); NewAlign = FVector2D(1.0f, 0.5f); break;
	case EUIForgeAnchorPreset::BottomLeft:   AnchorFrac = FVector2D(0.0f, 1.0f); NewAlign = FVector2D(0.0f, 1.0f); break;
	case EUIForgeAnchorPreset::BottomCenter: AnchorFrac = FVector2D(0.5f, 1.0f); NewAlign = FVector2D(0.5f, 1.0f); break;
	case EUIForgeAnchorPreset::BottomRight:  AnchorFrac = FVector2D(1.0f, 1.0f); NewAlign = FVector2D(1.0f, 1.0f); break;
	default: break;
	}

	const FVector2D AnchorPoint(AnchorFrac.X * SafeCanvas.X, AnchorFrac.Y * SafeCanvas.Y);
	const FVector2D DesiredSlotPos = SafeTopLeft - AnchorPoint + SafeWidgetSize * NewAlign;
	const FVector2D Offset = DesiredSlotPos - SafeBasePos;

	return FVector2D(
		FMath::IsFinite(Offset.X) ? FMath::Clamp(Offset.X, -4000.0f, 4000.0f) : 0.0f,
		FMath::IsFinite(Offset.Y) ? FMath::Clamp(Offset.Y, -4000.0f, 4000.0f) : 0.0f);
}

const TArray<FUIForgeGenrePackInfo>& FUIForgePresetCatalog::GetGenrePacks()
{
	static TArray<FUIForgeGenrePackInfo> Packs = {
		{
			EUIForgeGenrePack::ActionRPG,
			NSLOCTEXT("UIForge", "PackARPG", "Action RPG Pack"),
			NSLOCTEXT("UIForge", "PackARPGD", "Fantasy gold bevels, liquid HP/Mana bars, and mythic loot modals."),
			TEXT("EPIC"),
			FLinearColor(0.95f, 0.62f, 0.04f, 1.0f),
			{
				TEXT("/UIForgeStudio/Templates/DA_UIF_Template_ActionRPG_HUD.DA_UIF_Template_ActionRPG_HUD"),
				TEXT("/UIForgeStudio/Templates/DA_UIF_Template_VictoryLootModal.DA_UIF_Template_VictoryLootModal"),
				TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_FantasyRPG.DA_UIF_Theme_FantasyRPG"),
				TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_RoyalMythic.DA_UIF_Theme_RoyalMythic")
			}
		},
		{
			EUIForgeGenrePack::ArcadeBrawler,
			NSLOCTEXT("UIForge", "PackBrawler", "Arcade Brawler Pack"),
			NSLOCTEXT("UIForge", "PackBrawlerD", "High-contrast flame waves, cyber scanlines, and punchy CTA juice."),
			TEXT("MYTHIC"),
			FLinearColor(0.94f, 0.27f, 0.27f, 1.0f),
			{
				TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_ArcadeFighter.DA_UIF_Theme_ArcadeFighter"),
				TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_InfernoWave.DA_UIF_Theme_InfernoWave"),
				TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_NeonCyber2026.DA_UIF_Theme_NeonCyber2026")
			}
		},
		{
			EUIForgeGenrePack::CozyInventory,
			NSLOCTEXT("UIForge", "PackCozy", "Cozy Inventory Pack"),
			NSLOCTEXT("UIForge", "PackCozyD", "Clean frosted liquid glass, crisp 9-slice sprites, and readable loadout cards."),
			TEXT("RARE"),
			FLinearColor(0.13f, 0.83f, 0.93f, 1.0f),
			{
				TEXT("/UIForgeStudio/Templates/DA_UIF_Template_InventoryLoadout.DA_UIF_Template_InventoryLoadout"),
				TEXT("/UIForgeStudio/Templates/DA_UIF_Template_MainMenu.DA_UIF_Template_MainMenu"),
				TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_LiquidGlass.DA_UIF_Theme_LiquidGlass"),
				TEXT("/UIForgeStudio/Demo/DA_UIF_Theme_PureSprites9Slice.DA_UIF_Theme_PureSprites9Slice")
			}
		}
	};
	return Packs;
}

bool FUIForgePresetCatalog::BuildFXLayerFromPreset(FName PresetId, FUIForgeFXLayer& OutLayer)
{
	for (const FUIForgeFXLayerPreset& P : GetFXLayerPresets())
	{
		if (P.PresetId == PresetId)
		{
			OutLayer.LayerName = P.PresetId;
			OutLayer.bEnabled = true;
			OutLayer.LayerType = P.LayerType;
			OutLayer.BlendMode = P.BlendMode;
			OutLayer.Material = UIForgeHelpersPrivate::SafeLoadUIMat(P.MaterialPath);
			OutLayer.Sprite = UIForgeHelpersPrivate::SafeLoadTex(P.SpritePath);
			OutLayer.Opacity = P.Opacity;
			OutLayer.Speed = P.Speed;
			OutLayer.Intensity = P.Intensity;
			OutLayer.TintColor = P.TintColor;
			OutLayer.ZOffset = P.ZOffset;
			return true;
		}
	}
	return false;
}

bool FUIForgePresetCatalog::ApplyQuickPresetToStyle(FUIForgeElementStyle& Style, FName PresetId, FString& OutSummary, bool bClearMaterials)
{
	if (PresetId == TEXT("None"))
	{
		Style.FXLayers.Reset();
		Style.bOverrideJuice = false;
		Style.bOverrideShaderFX = false;
		Style.bEnableMaterialAnimation = false;
		Style.bUseProceduralFX = false;
		if (bClearMaterials)
		{
			Style.IdleMaterial = nullptr;
			Style.HoveredMaterial = nullptr;
			Style.PressedMaterial = nullptr;
			Style.ActiveMaterial = nullptr;
		}
		Style.WaveAmplitude = 0.0f;
		Style.GlowIntensity = 0.0f;
		Style.AnimSpeedMultiplier = 1.0f;
		Style.HoverScale = 1.0f;
		Style.PressScale = 1.0f;
		Style.IdlePulseAmplitude = 0.0f;
		Style.IdlePulseSpeed = 1.0f;
		OutSummary = bClearMaterials
			? TEXT("Cleared FX layers, materials, and reset juice/shader overrides")
			: TEXT("Cleared FX layers and reset juice/shader overrides (preserved materials)");
		return true;
	}

	// Verify known built-in preset before clearing existing preset state so unknown IDs never wipe user styling.
	const bool bKnownPreset =
		PresetId == TEXT("IdlePulse") ||
		PresetId == TEXT("NeonWave") ||
		PresetId == TEXT("FlameShimmer") ||
		PresetId == TEXT("GlassSheen") ||
		PresetId == TEXT("ElectricRim") ||
		PresetId == TEXT("BouncePress") ||
		PresetId == TEXT("MythicAura");
	if (!bKnownPreset)
	{
		// Fall back to custom agent motion presets stored in CustomMotionPresets.json.
		TArray<FUIForgeCustomMotionRecipe> CustomRecipes;
		if (LoadCustomMotionPresets(CustomRecipes))
		{
			for (const FUIForgeCustomMotionRecipe& Recipe : CustomRecipes)
			{
				if (Recipe.PresetId == PresetId)
				{
					if (!ApplyCustomMotionPresetToStyle(Style, Recipe))
					{
						OutSummary = FString::Printf(TEXT("Failed to apply custom motion preset '%s' (max 16 FX layers reached)."), *PresetId.ToString());
						return false;
					}
					OutSummary = FString::Printf(TEXT("Applied custom motion preset '%s' (%s)"), *PresetId.ToString(), *Recipe.DisplayName);
					return true;
				}
			}
		}
		OutSummary = FString::Printf(TEXT("Unknown preset '%s'"), *PresetId.ToString());
		return false;
	}

	// Reset previous preset state cleanly so quick presets never leak animations or overlays into each other.
	Style.FXLayers.Reset();
	Style.bOverrideShaderFX = false;
	Style.bOverrideJuice = false;
	Style.WaveAmplitude = 0.0f;
	Style.GlowIntensity = 0.0f;
	Style.IdlePulseAmplitude = 0.0f;
	Style.bUseProceduralFX = false;

	if (PresetId == TEXT("IdlePulse"))
	{
		Style.bEnableMaterialAnimation = true;
		Style.bOverrideJuice = true;
		Style.IdlePulseAmplitude = 0.032f;
		Style.IdlePulseSpeed = 3.2f;
		FUIForgeFXLayer Layer;
		if (BuildFXLayerFromPreset(TEXT("SoftHalo"), Layer) && !UIForgeHelpersPrivate::AddOrReplaceLayerByName(Style, Layer))
		{
			OutSummary = TEXT("Failed to add SoftHalo layer (max 16 FX layers reached).");
			return false;
		}
		OutSummary = TEXT("Applied Idle Pulse (breathing scale + Soft Pulse motion layer)");
		return true;
	}
	if (PresetId == TEXT("NeonWave"))
	{
		if (UMaterialInterface* Mat = UIForgeHelpersPrivate::SafeLoadUIMat(TEXT("/UIForgeStudio/Materials/MI_UIF_Cyber_Teal.MI_UIF_Cyber_Teal")))
		{
			Style.IdleMaterial = Mat;
		}
		Style.bEnableMaterialAnimation = true;
		Style.bOverrideShaderFX = true;
		Style.WaveAmplitude = 0.035f;
		Style.GlowIntensity = 1.6f;
		FUIForgeFXLayer Layer;
		if (BuildFXLayerFromPreset(TEXT("FloatBob"), Layer) && !UIForgeHelpersPrivate::AddOrReplaceLayerByName(Style, Layer))
		{
			OutSummary = TEXT("Failed to add FloatBob layer (max 16 FX layers reached).");
			return false;
		}
		OutSummary = TEXT("Applied Neon Wave (Cyber Teal MD_UI + Float Bob motion)");
		return true;
	}
	if (PresetId == TEXT("FlameShimmer"))
	{
		if (UMaterialInterface* Mat = UIForgeHelpersPrivate::SafeLoadUIMat(TEXT("/UIForgeStudio/Materials/MI_UIF_WaveFlame_Tower.MI_UIF_WaveFlame_Tower")))
		{
			Style.IdleMaterial = Mat;
		}
		Style.bEnableMaterialAnimation = true;
		Style.bOverrideShaderFX = true;
		Style.WaveAmplitude = 0.045f;
		Style.GlowIntensity = 1.9f;
		FUIForgeFXLayer Layer;
		if (BuildFXLayerFromPreset(TEXT("Heartbeat"), Layer) && !UIForgeHelpersPrivate::AddOrReplaceLayerByName(Style, Layer))
		{
			OutSummary = TEXT("Failed to add Heartbeat layer (max 16 FX layers reached).");
			return false;
		}
		OutSummary = TEXT("Applied Flame Shimmer (WaveFlame Tower MD_UI + Heartbeat motion)");
		return true;
	}
	if (PresetId == TEXT("GlassSheen"))
	{
		if (UMaterialInterface* Mat = UIForgeHelpersPrivate::SafeLoadUIMat(TEXT("/UIForgeStudio/Materials/MI_UIF_LiquidGlass_Cyan.MI_UIF_LiquidGlass_Cyan")))
		{
			Style.IdleMaterial = Mat;
		}
		Style.bEnableMaterialAnimation = true;
		FUIForgeFXLayer Layer;
		if (BuildFXLayerFromPreset(TEXT("BreathDrift"), Layer) && !UIForgeHelpersPrivate::AddOrReplaceLayerByName(Style, Layer))
		{
			OutSummary = TEXT("Failed to add BreathDrift layer (max 16 FX layers reached).");
			return false;
		}
		OutSummary = TEXT("Applied Glass Sheen (LiquidGlass Cyan MD_UI + Figure-8 Drift motion)");
		return true;
	}
	if (PresetId == TEXT("ElectricRim"))
	{
		Style.bEnableMaterialAnimation = true;
		FUIForgeFXLayer Layer;
		if (BuildFXLayerFromPreset(TEXT("WiggleAttn"), Layer) && !UIForgeHelpersPrivate::AddOrReplaceLayerByName(Style, Layer))
		{
			OutSummary = TEXT("Failed to add WiggleAttn layer (max 16 FX layers reached).");
			return false;
		}
		OutSummary = TEXT("Applied Electric Rim (Attention Wiggle motion)");
		return true;
	}
	if (PresetId == TEXT("BouncePress"))
	{
		Style.bEnableMaterialAnimation = true;
		Style.bOverrideJuice = true;
		Style.HoverScale = 1.11f;
		Style.PressScale = 0.87f;
		Style.IdlePulseAmplitude = 0.015f;
		Style.IdlePulseSpeed = 2.8f;
		FUIForgeFXLayer Layer;
		if (BuildFXLayerFromPreset(TEXT("PopBounce"), Layer) && !UIForgeHelpersPrivate::AddOrReplaceLayerByName(Style, Layer))
		{
			OutSummary = TEXT("Failed to add PopBounce layer (max 16 FX layers reached).");
			return false;
		}
		OutSummary = TEXT("Applied Bounce Press (Hover 1.11x / Press 0.87x + Pop Bounce motion)");
		return true;
	}
	if (PresetId == TEXT("MythicAura"))
	{
		if (UMaterialInterface* Mat = UIForgeHelpersPrivate::SafeLoadUIMat(TEXT("/UIForgeStudio/Materials/MI_UIF_Bevel_Gold.MI_UIF_Bevel_Gold")))
		{
			Style.IdleMaterial = Mat;
		}
		Style.bEnableMaterialAnimation = true;
		Style.bOverrideJuice = true;
		Style.HoverScale = 1.08f;
		Style.PressScale = 0.92f;
		Style.IdlePulseAmplitude = 0.025f;
		Style.IdlePulseSpeed = 2.6f;
		FUIForgeFXLayer L1, L2;
		if (BuildFXLayerFromPreset(TEXT("SoftHalo"), L1) && !UIForgeHelpersPrivate::AddOrReplaceLayerByName(Style, L1))
		{
			OutSummary = TEXT("Failed to add SoftHalo layer (max 16 FX layers reached).");
			return false;
		}
		if (BuildFXLayerFromPreset(TEXT("PendulumSway"), L2))
		{
			L2.Opacity = 0.6f;
			if (!UIForgeHelpersPrivate::AddOrReplaceLayerByName(Style, L2))
			{
				OutSummary = TEXT("Failed to add PendulumSway layer (max 16 FX layers reached).");
				return false;
			}
		}
		OutSummary = TEXT("Applied Mythic Aura (Gold Bevel MD_UI + Soft Pulse + Pendulum Sway)");
		return true;
	}

	OutSummary = FString::Printf(TEXT("Unknown preset '%s'"), *PresetId.ToString());
	return false;
}

FString FUIForgePresetCatalog::GetCustomMotionPresetsFilePath()
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("UIForgeStudio"), TEXT("CustomMotionPresets.json"));
}

FString FUIForgePresetCatalog::MotionWaveToString(EUIForgeMotionWave Wave)
{
	switch (Wave)
	{
	case EUIForgeMotionWave::Cos:        return TEXT("Cos");
	case EUIForgeMotionWave::AbsSin:     return TEXT("AbsSin");
	case EUIForgeMotionWave::PulseDecay: return TEXT("PulseDecay");
	case EUIForgeMotionWave::NoiseStep:  return TEXT("NoiseStep");
	case EUIForgeMotionWave::Sin:
	default:                             return TEXT("Sin");
	}
}

bool FUIForgePresetCatalog::StringToMotionWave(const FString& InStr, EUIForgeMotionWave& OutWave)
{
	if (InStr.Equals(TEXT("Sin"), ESearchCase::IgnoreCase))        { OutWave = EUIForgeMotionWave::Sin; return true; }
	if (InStr.Equals(TEXT("Cos"), ESearchCase::IgnoreCase))        { OutWave = EUIForgeMotionWave::Cos; return true; }
	if (InStr.Equals(TEXT("AbsSin"), ESearchCase::IgnoreCase))     { OutWave = EUIForgeMotionWave::AbsSin; return true; }
	if (InStr.Equals(TEXT("PulseDecay"), ESearchCase::IgnoreCase)) { OutWave = EUIForgeMotionWave::PulseDecay; return true; }
	if (InStr.Equals(TEXT("NoiseStep"), ESearchCase::IgnoreCase))  { OutWave = EUIForgeMotionWave::NoiseStep; return true; }
	return false;
}

FString FUIForgePresetCatalog::MotionChannelToString(EUIForgeMotionChannel Channel)
{
	switch (Channel)
	{
	case EUIForgeMotionChannel::TranslateX: return TEXT("TranslateX");
	case EUIForgeMotionChannel::TranslateY: return TEXT("TranslateY");
	case EUIForgeMotionChannel::ScaleX:     return TEXT("ScaleX");
	case EUIForgeMotionChannel::ScaleY:     return TEXT("ScaleY");
	case EUIForgeMotionChannel::RotateDeg:  return TEXT("RotateDeg");
	case EUIForgeMotionChannel::Opacity:    return TEXT("Opacity");
	default:                                return TEXT("TranslateY");
	}
}

bool FUIForgePresetCatalog::StringToMotionChannel(const FString& InStr, EUIForgeMotionChannel& OutChannel)
{
	if (InStr.Equals(TEXT("TranslateX"), ESearchCase::IgnoreCase)) { OutChannel = EUIForgeMotionChannel::TranslateX; return true; }
	if (InStr.Equals(TEXT("TranslateY"), ESearchCase::IgnoreCase)) { OutChannel = EUIForgeMotionChannel::TranslateY; return true; }
	if (InStr.Equals(TEXT("ScaleX"), ESearchCase::IgnoreCase))     { OutChannel = EUIForgeMotionChannel::ScaleX; return true; }
	if (InStr.Equals(TEXT("ScaleY"), ESearchCase::IgnoreCase))     { OutChannel = EUIForgeMotionChannel::ScaleY; return true; }
	if (InStr.Equals(TEXT("RotateDeg"), ESearchCase::IgnoreCase))  { OutChannel = EUIForgeMotionChannel::RotateDeg; return true; }
	if (InStr.Equals(TEXT("Opacity"), ESearchCase::IgnoreCase))    { OutChannel = EUIForgeMotionChannel::Opacity; return true; }
	return false;
}

bool FUIForgePresetCatalog::ParseCustomMotionPresetsJson(const FString& JsonText, TArray<FUIForgeCustomMotionRecipe>& OutPresets, FString& OutError, bool bAllowEmpty)
{
	OutPresets.Reset();
	constexpr int32 MaxCustomMotionJsonChars = 1024 * 1024;
	if (JsonText.Len() > MaxCustomMotionJsonChars)
	{
		OutError = FString::Printf(TEXT("JSON input exceeds maximum size of %d bytes/chars."), MaxCustomMotionJsonChars);
		return false;
	}

	const FString Trimmed = JsonText.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		OutError = TEXT("JSON input is empty.");
		return false;
	}

	TArray<TSharedPtr<FJsonValue>> CandidateObjects;
	if (Trimmed.StartsWith(TEXT("[")))
	{
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Trimmed);
		if (!FJsonSerializer::Deserialize(Reader, CandidateObjects))
		{
			OutError = TEXT("Malformed JSON array.");
			return false;
		}
	}
	else
	{
		TSharedPtr<FJsonObject> RootObj;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Trimmed);
		if (!FJsonSerializer::Deserialize(Reader, RootObj) || !RootObj.IsValid())
		{
			OutError = TEXT("Malformed JSON object.");
			return false;
		}

		const TArray<TSharedPtr<FJsonValue>>* PresetsArr = nullptr;
		if (RootObj->TryGetArrayField(TEXT("presets"), PresetsArr) && PresetsArr)
		{
			CandidateObjects = *PresetsArr;
		}
		else
		{
			CandidateObjects.Add(MakeShared<FJsonValueObject>(RootObj));
		}
	}

	if (CandidateObjects.Num() == 0)
	{
		if (bAllowEmpty)
		{
			return true;
		}
		OutError = TEXT("No motion preset objects found in JSON.");
		return false;
	}

	const int32 SafeCount = FMath::Min(CandidateObjects.Num(), 128);
	for (int32 Idx = 0; Idx < SafeCount; ++Idx)
	{
		if (!CandidateObjects[Idx].IsValid() || CandidateObjects[Idx]->Type != EJson::Object)
		{
			OutError = FString::Printf(TEXT("Preset[%d] is not a JSON object."), Idx);
			return false;
		}
		FUIForgeCustomMotionRecipe Recipe;
		FString RecipeErr;
		if (!UIForgeHelpersPrivate::ParseSingleMotionRecipe(CandidateObjects[Idx]->AsObject(), Recipe, RecipeErr))
		{
			OutError = FString::Printf(TEXT("Preset[%d]: %s"), Idx, *RecipeErr);
			return false;
		}
		OutPresets.Add(MoveTemp(Recipe));
	}

	return true;
}

bool FUIForgePresetCatalog::LoadCustomMotionPresets(TArray<FUIForgeCustomMotionRecipe>& OutPresets)
{
	OutPresets.Reset();
	const FString FilePath = GetCustomMotionPresetsFilePath();
	if (!FPaths::FileExists(FilePath))
	{
		return true;
	}

	constexpr int64 MaxCustomMotionFileBytes = 1024 * 1024;
	const int64 FileSizeBytes = IFileManager::Get().FileSize(*FilePath);
	if (FileSizeBytes < 0 || FileSizeBytes > MaxCustomMotionFileBytes)
	{
		return false;
	}

	FString JsonText;
	if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
	{
		return false;
	}

	FString ParseErr;
	return ParseCustomMotionPresetsJson(JsonText, OutPresets, ParseErr, /*bAllowEmpty=*/true);
}

FString FUIForgePresetCatalog::SerializeCustomMotionPresetsJson(const TArray<FUIForgeCustomMotionRecipe>& Presets)
{
	TSharedPtr<FJsonObject> RootObj = MakeShared<FJsonObject>();
	RootObj->SetStringField(TEXT("version"), TEXT("2.9.0"));

	TArray<TSharedPtr<FJsonValue>> Arr;
	for (const FUIForgeCustomMotionRecipe& Recipe : Presets)
	{
		if (Recipe.PresetId.IsNone())
		{
			continue;
		}
		Arr.Add(MakeShared<FJsonValueObject>(UIForgeHelpersPrivate::MotionRecipeToJsonObject(Recipe)));
	}
	RootObj->SetArrayField(TEXT("presets"), Arr);

	FString OutText;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutText);
	if (!FJsonSerializer::Serialize(RootObj.ToSharedRef(), Writer))
	{
		return FString();
	}
	return OutText;
}

bool FUIForgePresetCatalog::SaveCustomMotionPresets(const TArray<FUIForgeCustomMotionRecipe>& Presets, FString& OutError)
{
	const FString OutText = SerializeCustomMotionPresetsJson(Presets);
	if (OutText.IsEmpty())
	{
		OutError = TEXT("Failed to serialize custom motion presets JSON.");
		return false;
	}

	const FString FilePath = GetCustomMotionPresetsFilePath();
	const FString Dir = FPaths::GetPath(FilePath);
	IFileManager::Get().MakeDirectory(*Dir, true);

	const FString TmpPath = FilePath + TEXT(".tmp");
	if (!FFileHelper::SaveStringToFile(OutText, *TmpPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		IFileManager::Get().Delete(*TmpPath, /*RequireExists=*/false, /*EvenReadOnly=*/true, /*Quiet=*/true);
		OutError = FString::Printf(TEXT("Failed to write temporary custom motion presets file '%s'."), *TmpPath);
		return false;
	}

	if (!IFileManager::Get().Move(*FilePath, *TmpPath, /*bReplace=*/true, /*bEvenIfReadOnly=*/true))
	{
		IFileManager::Get().Delete(*TmpPath, /*RequireExists=*/false, /*EvenReadOnly=*/true, /*Quiet=*/true);
		OutError = FString::Printf(TEXT("Failed to atomically replace custom motion presets at '%s'."), *FilePath);
		return false;
	}

	return true;
}

bool FUIForgePresetCatalog::UpsertCustomMotionPresets(const TArray<FUIForgeCustomMotionRecipe>& Incoming, int32& OutAdded, int32& OutUpdated, FString& OutError)
{
	OutAdded = 0;
	OutUpdated = 0;

	constexpr int32 MaxTotalCustomMotionPresets = 128;

	TArray<FUIForgeCustomMotionRecipe> Existing;
	if (FPaths::FileExists(GetCustomMotionPresetsFilePath()) && !LoadCustomMotionPresets(Existing))
	{
		OutError = FString::Printf(TEXT("Refusing to overwrite '%s' because existing custom motion presets failed to load or exceeded size limit."), *GetCustomMotionPresetsFilePath());
		return false;
	}

	for (const FUIForgeCustomMotionRecipe& Recipe : Incoming)
	{
		if (Recipe.PresetId.IsNone())
		{
			continue;
		}
		int32 FoundIdx = INDEX_NONE;
		for (int32 i = 0; i < Existing.Num(); ++i)
		{
			if (Existing[i].PresetId == Recipe.PresetId)
			{
				FoundIdx = i;
				break;
			}
		}
		if (FoundIdx != INDEX_NONE)
		{
			Existing[FoundIdx] = Recipe;
			OutUpdated++;
		}
		else
		{
			if (Existing.Num() >= MaxTotalCustomMotionPresets)
			{
				OutError = FString::Printf(TEXT("Cannot add custom motion preset '%s': maximum limit of %d presets reached."), *Recipe.PresetId.ToString(), MaxTotalCustomMotionPresets);
				return false;
			}
			Existing.Add(Recipe);
			OutAdded++;
		}
	}

	return SaveCustomMotionPresets(Existing, OutError);
}

bool FUIForgePresetCatalog::DeleteCustomMotionPreset(FName PresetId, FString& OutError)
{
	if (PresetId.IsNone())
	{
		OutError = TEXT("PresetId is empty.");
		return false;
	}

	TArray<FUIForgeCustomMotionRecipe> Existing;
	if (FPaths::FileExists(GetCustomMotionPresetsFilePath()) && !LoadCustomMotionPresets(Existing))
	{
		OutError = FString::Printf(TEXT("Refusing to overwrite '%s' because existing custom motion presets failed to load or exceeded size limit."), *GetCustomMotionPresetsFilePath());
		return false;
	}
	const int32 Removed = Existing.RemoveAll([PresetId](const FUIForgeCustomMotionRecipe& R) { return R.PresetId == PresetId; });
	if (Removed == 0)
	{
		OutError = FString::Printf(TEXT("Preset '%s' not found."), *PresetId.ToString());
		return false;
	}
	return SaveCustomMotionPresets(Existing, OutError);
}

bool FUIForgePresetCatalog::ClearCustomMotionPresets(FString& OutError)
{
	TArray<FUIForgeCustomMotionRecipe> Empty;
	return SaveCustomMotionPresets(Empty, OutError);
}

FString FUIForgePresetCatalog::BuildMotionAgentPrompt(const FString& UserRequest, int32 Count)
{
	const int32 SafeCount = FMath::Clamp(Count, 1, 12);
	const FString SafeReq = UserRequest.TrimStartAndEnd().IsEmpty()
		? TEXT("Playful mobile RPG button & badge idle/attention motions")
		: UserRequest.TrimStartAndEnd();

	return FString::Printf(
		TEXT("Generate %d UI Forge Studio v2.9.0 custom motion preset(s) matching this request:\n")
		TEXT("\"%s\"\n\n")
		TEXT("Return ONLY valid JSON matching this exact schema (no markdown fences needed):\n")
		TEXT("{\n")
		TEXT("  \"presets\": [\n")
		TEXT("    {\n")
		TEXT("      \"preset_id\": \"UniqueSnakeOrPascalId\",\n")
		TEXT("      \"display_name\": \"Human Readable Name\",\n")
		TEXT("      \"description\": \"Short 1-line summary\",\n")
		TEXT("      \"prompt\": \"%s\",\n")
		TEXT("      \"cycle_sec\": 2.0,\n")
		TEXT("      \"terms\": [\n")
		TEXT("        { \"channel\": \"TranslateY\", \"wave\": \"Sin\", \"freq\": 1.0, \"amp\": 6.0, \"phase\": 0.0, \"decay\": 0.0 }\n")
		TEXT("      ]\n")
		TEXT("    }\n")
		TEXT("  ]\n")
		TEXT("}\n\n")
		TEXT("Rules:\n")
		TEXT("- Allowed channels & safe amp ranges:\n")
		TEXT("  * TranslateX, TranslateY: [-200, 200] px (recommended subtle UI: 2..16 px)\n")
		TEXT("  * ScaleX, ScaleY: [-1.0, 1.0] additive factor (recommended: 0.02..0.15)\n")
		TEXT("  * RotateDeg: [-180, 180] deg (recommended: 1..12 deg)\n")
		TEXT("  * Opacity: [-1.0, 1.0] additive factor (recommended: -0.35..0.0)\n")
		TEXT("- Allowed wave types: Sin, Cos, AbsSin, PulseDecay, NoiseStep\n")
		TEXT("- Runtime formula: CycleT = fmod(LayerT, cycle_sec), OmegaT = (CycleT * freq) * 2*PI + phase; if decay > 0 multiply sample by exp(-decay * CycleT).\n")
		TEXT("- cycle_sec: [0.1, 30.0], freq: [0.0, 20.0], decay: [0.0, 20.0], max 32 terms per recipe.\n")
		TEXT("- You can submit the JSON directly via POST http://127.0.0.1:19880/uiforge/v1/presets/motion or MCP tool uiforge_add_motion_presets."),
		SafeCount,
		*SafeReq,
		*SafeReq.Replace(TEXT("\""), TEXT("'")));
}

void FUIForgePresetCatalog::GenerateLocalMotionPresets(const FString& UserPrompt, int32 Count, TArray<FUIForgeCustomMotionRecipe>& OutPresets)
{
	OutPresets.Reset();
	const int32 SafeCount = FMath::Clamp(Count, 1, 12);
	const FString TrimmedPrompt = UserPrompt.TrimStartAndEnd().Left(512);
	const FString EffectivePrompt = TrimmedPrompt.IsEmpty() ? TEXT("trendy UI motion") : TrimmedPrompt;
	const FString Lower = EffectivePrompt.ToLower();

	auto MakeTerm = [](EUIForgeMotionChannel Channel, EUIForgeMotionWave Wave, float Freq, float Amp, float Phase, float Decay) -> FUIForgeCustomMotionTerm
	{
		FUIForgeCustomMotionTerm Term;
		Term.Channel = Channel;
		Term.Wave = Wave;
		Term.Freq = FMath::IsFinite(Freq) ? FMath::Clamp(Freq, 0.0f, 20.0f) : 1.0f;
		Term.Amp = UIForgeHelpersPrivate::ClampTermAmpForChannel(Channel, Amp);
		Term.Phase = FMath::IsFinite(Phase) ? FMath::Clamp(Phase, -100.0f, 100.0f) : 0.0f;
		Term.Decay = FMath::IsFinite(Decay) ? FMath::Clamp(Decay, 0.0f, 20.0f) : 0.0f;
		return Term;
	};

	auto ContainsAny = [&Lower](const TCHAR* const* Keywords, int32 NumKeywords) -> bool
	{
		for (int32 i = 0; i < NumKeywords; ++i)
		{
			if (Lower.Contains(Keywords[i], ESearchCase::CaseSensitive))
			{
				return true;
			}
		}
		return false;
	};

	struct FArchetype
	{
		const TCHAR* Slug;
		const TCHAR* BaseName;
		const TCHAR* Desc;
		float BaseCycleSec;
		TArray<FUIForgeCustomMotionTerm> Terms;
	};

	TArray<FArchetype> Archetypes;
	Archetypes.Reserve(18);

	// 0: Flag / Wind / Cloth / Banner / Ribbon
	Archetypes.Add({
		TEXT("FlagWind"),
		TEXT("Flag in Wind"),
		TEXT("Multi-harmonic cloth wave ripple with subtle tilt and lift"),
		2.8f,
		{
			MakeTerm(EUIForgeMotionChannel::RotateDeg,  EUIForgeMotionWave::Sin, 1.0f,  4.2f, 0.0f,  0.0f),
			MakeTerm(EUIForgeMotionChannel::RotateDeg,  EUIForgeMotionWave::Cos, 2.0f,  1.8f, 0.9f,  0.0f),
			MakeTerm(EUIForgeMotionChannel::TranslateX, EUIForgeMotionWave::Sin, 1.0f,  5.5f, 0.4f,  0.0f),
			MakeTerm(EUIForgeMotionChannel::TranslateY, EUIForgeMotionWave::Sin, 2.0f,  2.8f, 1.2f,  0.0f),
			MakeTerm(EUIForgeMotionChannel::ScaleX,     EUIForgeMotionWave::Cos, 2.0f,  0.025f, 0.3f, 0.0f)
		}
	});

	// 1: Jelly / Squash / Elastic / Spring / Rubber
	Archetypes.Add({
		TEXT("JellySquash"),
		TEXT("Jelly Squash"),
		TEXT("Counter-phase elastic squash and stretch wobble"),
		1.6f,
		{
			MakeTerm(EUIForgeMotionChannel::ScaleX,     EUIForgeMotionWave::Sin, 2.0f,  0.095f, 0.0f,    0.0f),
			MakeTerm(EUIForgeMotionChannel::ScaleY,     EUIForgeMotionWave::Sin, 2.0f, -0.09f,  0.22f,   0.0f),
			MakeTerm(EUIForgeMotionChannel::TranslateY, EUIForgeMotionWave::AbsSin, 1.0f, -3.5f, 0.0f,   0.0f),
			MakeTerm(EUIForgeMotionChannel::RotateDeg,  EUIForgeMotionWave::Sin, 1.0f,  2.2f,  0.6f,    0.0f)
		}
	});

	// 2: Bounce / Pop / Hop / Jump
	Archetypes.Add({
		TEXT("PlayfulHop"),
		TEXT("Playful Hop"),
		TEXT("Crisp upward hop with anticipation pop"),
		1.4f,
		{
			MakeTerm(EUIForgeMotionChannel::TranslateY, EUIForgeMotionWave::AbsSin,     1.0f, -11.0f, 0.0f,  0.0f),
			MakeTerm(EUIForgeMotionChannel::ScaleY,     EUIForgeMotionWave::PulseDecay, 1.0f,   0.09f, 0.0f, 2.4f),
			MakeTerm(EUIForgeMotionChannel::ScaleX,     EUIForgeMotionWave::PulseDecay, 1.0f,  -0.055f, 0.0f, 2.4f)
		}
	});

	// 3: Glitch / Cyber / Neon / Flicker / Corrupt
	Archetypes.Add({
		TEXT("NeonGlitch"),
		TEXT("Neon Glitch"),
		TEXT("Stepped micro-jitter with quick neon opacity flicker"),
		1.5f,
		{
			MakeTerm(EUIForgeMotionChannel::TranslateX, EUIForgeMotionWave::NoiseStep,  4.0f,   6.0f,  0.1f, 0.6f),
			MakeTerm(EUIForgeMotionChannel::TranslateY, EUIForgeMotionWave::NoiseStep,  3.0f,   2.4f,  1.3f, 0.9f),
			MakeTerm(EUIForgeMotionChannel::Opacity,    EUIForgeMotionWave::NoiseStep,  5.0f,  -0.28f, 0.4f, 0.8f),
			MakeTerm(EUIForgeMotionChannel::ScaleX,     EUIForgeMotionWave::PulseDecay, 2.0f,   0.045f, 0.0f, 3.0f)
		}
	});

	// 4: Shake / Jitter / Rumble / Quake / Hit
	Archetypes.Add({
		TEXT("ImpactShake"),
		TEXT("Impact Shake"),
		TEXT("Decaying horizontal rumble and rotational tremor"),
		1.35f,
		{
			MakeTerm(EUIForgeMotionChannel::TranslateX, EUIForgeMotionWave::Sin,        7.0f,  8.5f,  0.0f, 2.8f),
			MakeTerm(EUIForgeMotionChannel::TranslateY, EUIForgeMotionWave::Cos,        9.0f,  3.2f,  0.7f, 3.2f),
			MakeTerm(EUIForgeMotionChannel::RotateDeg,  EUIForgeMotionWave::NoiseStep,  6.0f,  3.8f,  0.2f, 2.9f)
		}
	});

	// 5: Punch / Slam / Impact / Kick / Recoil
	Archetypes.Add({
		TEXT("PunchRecoil"),
		TEXT("Punch Recoil"),
		TEXT("Snappy scale punch with damped recoil kickback"),
		1.25f,
		{
			MakeTerm(EUIForgeMotionChannel::ScaleX,     EUIForgeMotionWave::PulseDecay, 1.0f,  0.14f,  0.0f, 3.6f),
			MakeTerm(EUIForgeMotionChannel::ScaleY,     EUIForgeMotionWave::PulseDecay, 1.0f,  0.12f,  0.05f, 3.6f),
			MakeTerm(EUIForgeMotionChannel::TranslateY, EUIForgeMotionWave::PulseDecay, 1.0f, -7.0f,   0.0f, 3.2f),
			MakeTerm(EUIForgeMotionChannel::RotateDeg,  EUIForgeMotionWave::Sin,        3.0f,  4.2f,   0.0f, 3.8f)
		}
	});

	// 6: Float / Hover / Levitate / Bob / Cloud / Drift
	Archetypes.Add({
		TEXT("CloudDrift"),
		TEXT("Cloud Drift"),
		TEXT("Weightless vertical hover with gentle lateral drift"),
		3.6f,
		{
			MakeTerm(EUIForgeMotionChannel::TranslateY, EUIForgeMotionWave::Sin, 1.0f,  7.0f,  0.0f, 0.0f),
			MakeTerm(EUIForgeMotionChannel::TranslateX, EUIForgeMotionWave::Cos, 0.5f,  3.5f,  0.5f, 0.0f),
			MakeTerm(EUIForgeMotionChannel::RotateDeg,  EUIForgeMotionWave::Sin, 0.5f,  1.6f,  1.1f, 0.0f),
			MakeTerm(EUIForgeMotionChannel::ScaleY,     EUIForgeMotionWave::Sin, 1.0f,  0.018f, 0.8f, 0.0f)
		}
	});

	// 7: Sway / Pendulum / Swing / Rock / Tilt
	Archetypes.Add({
		TEXT("PendulumSway"),
		TEXT("Pendulum Sway"),
		TEXT("Balanced pendulum swing synced to arc translation"),
		2.6f,
		{
			MakeTerm(EUIForgeMotionChannel::RotateDeg,  EUIForgeMotionWave::Sin, 1.0f,  6.5f,  0.0f, 0.0f),
			MakeTerm(EUIForgeMotionChannel::TranslateX, EUIForgeMotionWave::Sin, 1.0f,  6.0f,  0.0f, 0.0f),
			MakeTerm(EUIForgeMotionChannel::TranslateY, EUIForgeMotionWave::Cos, 2.0f,  2.2f,  0.0f, 0.0f)
		}
	});

	// 8: Pulse / Heart / Beat / Breath / Glow / Coin / Loot / Card
	Archetypes.Add({
		TEXT("LootPulse"),
		TEXT("Loot Pulse"),
		TEXT("Rhythmic shimmer pulse with radiant breathing lift"),
		2.0f,
		{
			MakeTerm(EUIForgeMotionChannel::ScaleX,     EUIForgeMotionWave::AbsSin,     1.0f,  0.06f,  0.0f, 0.0f),
			MakeTerm(EUIForgeMotionChannel::ScaleY,     EUIForgeMotionWave::AbsSin,     1.0f,  0.06f,  0.0f, 0.0f),
			MakeTerm(EUIForgeMotionChannel::Opacity,    EUIForgeMotionWave::Sin,        2.0f, -0.10f,  0.5f, 0.0f),
			MakeTerm(EUIForgeMotionChannel::TranslateY, EUIForgeMotionWave::Sin,        1.0f, -3.0f,   0.2f, 0.0f)
		}
	});

	// 9: Elastic / Rubber / Snap
	Archetypes.Add({
		TEXT("ElasticRubberSnap"),
		TEXT("Elastic Rubber Snap"),
		TEXT("Asymmetric X/Y squash-stretch elastic snap with crisp settle"),
		1.45f,
		{
			MakeTerm(EUIForgeMotionChannel::ScaleX,     EUIForgeMotionWave::PulseDecay, 1.5f,  0.14f,  0.0f,  2.8f),
			MakeTerm(EUIForgeMotionChannel::ScaleY,     EUIForgeMotionWave::PulseDecay, 1.5f, -0.11f,  0.25f, 2.8f),
			MakeTerm(EUIForgeMotionChannel::TranslateX, EUIForgeMotionWave::Sin,        3.0f,  4.0f,   0.0f,  2.6f),
			MakeTerm(EUIForgeMotionChannel::RotateDeg,  EUIForgeMotionWave::Cos,        2.0f,  2.8f,   0.4f,  2.4f)
		}
	});

	// 10: Vinyl / Spin / Twist
	Archetypes.Add({
		TEXT("VinylSpinPop"),
		TEXT("Vinyl Spin Pop"),
		TEXT("Subtle tilt-twist settle with clean tactile scale pop"),
		1.8f,
		{
			MakeTerm(EUIForgeMotionChannel::RotateDeg,  EUIForgeMotionWave::PulseDecay, 1.0f, 11.5f,   0.0f,  2.2f),
			MakeTerm(EUIForgeMotionChannel::ScaleX,     EUIForgeMotionWave::PulseDecay, 1.0f,  0.085f, 0.0f,  2.8f),
			MakeTerm(EUIForgeMotionChannel::ScaleY,     EUIForgeMotionWave::PulseDecay, 1.0f,  0.085f, 0.15f, 2.8f),
			MakeTerm(EUIForgeMotionChannel::TranslateY, EUIForgeMotionWave::Sin,        1.0f, -3.5f,   0.2f,  1.4f)
		}
	});

	// 11: Comic / Slam / Heavy
	Archetypes.Add({
		TEXT("ComicSlamImpact"),
		TEXT("Comic Slam Impact"),
		TEXT("Heavy drop-in comic punch with damped micro-recoil settle"),
		1.3f,
		{
			MakeTerm(EUIForgeMotionChannel::TranslateY, EUIForgeMotionWave::PulseDecay, 1.0f, -14.0f,  0.0f,  3.6f),
			MakeTerm(EUIForgeMotionChannel::ScaleX,     EUIForgeMotionWave::PulseDecay, 1.5f,   0.15f, 0.35f, 3.4f),
			MakeTerm(EUIForgeMotionChannel::ScaleY,     EUIForgeMotionWave::PulseDecay, 1.5f,  -0.13f, 0.35f, 3.4f),
			MakeTerm(EUIForgeMotionChannel::RotateDeg,  EUIForgeMotionWave::Sin,        5.0f,   3.5f,  0.1f,  3.8f)
		}
	});

	// 12: Zero-G / Figure-8 / Infinity / Orbit
	Archetypes.Add({
		TEXT("ZeroGFigure8"),
		TEXT("Zero-G Figure-8"),
		TEXT("Silky Lissajous figure-8 drift with gentle orbital tilt"),
		3.8f,
		{
			MakeTerm(EUIForgeMotionChannel::TranslateX, EUIForgeMotionWave::Sin, 1.0f, 9.5f,   0.0f,  0.0f),
			MakeTerm(EUIForgeMotionChannel::TranslateY, EUIForgeMotionWave::Sin, 2.0f, 5.0f,   0.35f, 0.0f),
			MakeTerm(EUIForgeMotionChannel::RotateDeg,  EUIForgeMotionWave::Cos, 1.0f, 2.6f,   0.0f,  0.0f),
			MakeTerm(EUIForgeMotionChannel::ScaleY,     EUIForgeMotionWave::Sin, 1.0f, 0.022f, 0.9f,  0.0f)
		}
	});

	// 13: Laser / Charge / Hum
	Archetypes.Add({
		TEXT("LaserChargeHum"),
		TEXT("Laser Charge Hum"),
		TEXT("Tight high-frequency charging hum with rising scale pulse"),
		1.5f,
		{
			MakeTerm(EUIForgeMotionChannel::TranslateX, EUIForgeMotionWave::Sin,    11.0f,  2.4f,  0.0f, 0.0f),
			MakeTerm(EUIForgeMotionChannel::TranslateY, EUIForgeMotionWave::Cos,    13.0f,  1.6f,  0.4f, 0.0f),
			MakeTerm(EUIForgeMotionChannel::ScaleX,     EUIForgeMotionWave::AbsSin,  2.0f,  0.065f, 0.0f, 0.0f),
			MakeTerm(EUIForgeMotionChannel::ScaleY,     EUIForgeMotionWave::AbsSin,  2.0f,  0.065f, 0.0f, 0.0f),
			MakeTerm(EUIForgeMotionChannel::Opacity,    EUIForgeMotionWave::Sin,     4.0f, -0.12f, 0.2f, 0.0f)
		}
	});

	// 14: Heartbeat / Alert / Urgent
	Archetypes.Add({
		TEXT("HeartbeatAlert"),
		TEXT("Heartbeat Alert"),
		TEXT("Dramatic double-pulse urgency thump with alpha breath"),
		1.6f,
		{
			MakeTerm(EUIForgeMotionChannel::ScaleX,    EUIForgeMotionWave::PulseDecay, 2.0f,  0.115f, 0.0f,  2.9f),
			MakeTerm(EUIForgeMotionChannel::ScaleY,    EUIForgeMotionWave::PulseDecay, 2.0f,  0.115f, 0.0f,  2.9f),
			MakeTerm(EUIForgeMotionChannel::Opacity,   EUIForgeMotionWave::AbsSin,     2.0f, -0.22f,  0.25f, 0.0f),
			MakeTerm(EUIForgeMotionChannel::RotateDeg, EUIForgeMotionWave::Sin,        4.0f,  2.0f,   0.0f,  3.2f)
		}
	});

	// 15: Wind Chime / Pendulum / Bell
	Archetypes.Add({
		TEXT("WindChimeSway"),
		TEXT("Wind Chime Sway"),
		TEXT("Delicate harmonic pendulum sway with slow vertical float"),
		3.4f,
		{
			MakeTerm(EUIForgeMotionChannel::RotateDeg,  EUIForgeMotionWave::Sin, 1.0f, 5.2f, 0.0f,  0.0f),
			MakeTerm(EUIForgeMotionChannel::RotateDeg,  EUIForgeMotionWave::Cos, 2.0f, 1.8f, 0.7f,  0.0f),
			MakeTerm(EUIForgeMotionChannel::TranslateY, EUIForgeMotionWave::Sin, 0.5f, 5.5f, 0.3f,  0.0f),
			MakeTerm(EUIForgeMotionChannel::TranslateX, EUIForgeMotionWave::Sin, 1.0f, 3.8f, 0.15f, 0.0f)
		}
	});

	// 16: Hologram / Scan / Stutter
	Archetypes.Add({
		TEXT("HologramScanStutter"),
		TEXT("Hologram Scan Stutter"),
		TEXT("Cyber stepped alpha scan stutter with crisp micro X-jitter"),
		1.7f,
		{
			MakeTerm(EUIForgeMotionChannel::Opacity,    EUIForgeMotionWave::NoiseStep, 6.0f, -0.30f,  0.2f, 0.4f),
			MakeTerm(EUIForgeMotionChannel::TranslateX, EUIForgeMotionWave::NoiseStep, 5.0f,  4.8f,   0.8f, 0.7f),
			MakeTerm(EUIForgeMotionChannel::ScaleY,     EUIForgeMotionWave::NoiseStep, 4.0f,  0.035f, 0.5f, 0.8f),
			MakeTerm(EUIForgeMotionChannel::TranslateY, EUIForgeMotionWave::Sin,       1.0f,  2.2f,   0.0f, 0.0f)
		}
	});

	// 17: Trophy / Fanfare / Win / Victory
	Archetypes.Add({
		TEXT("TrophyFanfareHop"),
		TEXT("Trophy Fanfare Hop"),
		TEXT("Celebratory bouncy vertical arc with cheerful tilt wiggle"),
		1.75f,
		{
			MakeTerm(EUIForgeMotionChannel::TranslateY, EUIForgeMotionWave::AbsSin, 2.0f, -12.0f,  0.0f,  0.0f),
			MakeTerm(EUIForgeMotionChannel::RotateDeg,  EUIForgeMotionWave::Sin,    2.0f,   6.5f,  0.2f,  0.0f),
			MakeTerm(EUIForgeMotionChannel::ScaleX,     EUIForgeMotionWave::Cos,    2.0f,   0.06f, 0.0f,  0.0f),
			MakeTerm(EUIForgeMotionChannel::ScaleY,     EUIForgeMotionWave::Sin,    2.0f,   0.085f, 0.15f, 0.0f)
		}
	});

	TArray<int32> OrderedIndices;
	static const TCHAR* const FlagKws[]    = { TEXT("flag"), TEXT("wind"), TEXT("cloth"), TEXT("banner"), TEXT("ribbon") };
	static const TCHAR* const JellyKws[]   = { TEXT("jelly"), TEXT("squash"), TEXT("spring") };
	static const TCHAR* const BounceKws[]  = { TEXT("bounce"), TEXT("pop"), TEXT("hop"), TEXT("jump") };
	static const TCHAR* const GlitchKws[]  = { TEXT("glitch"), TEXT("neon"), TEXT("flicker"), TEXT("corrupt") };
	static const TCHAR* const ShakeKws[]   = { TEXT("shake"), TEXT("jitter"), TEXT("rumble"), TEXT("quake"), TEXT("hit") };
	static const TCHAR* const PunchKws[]   = { TEXT("punch"), TEXT("impact"), TEXT("kick"), TEXT("recoil") };
	static const TCHAR* const FloatKws[]   = { TEXT("float"), TEXT("hover"), TEXT("levitate"), TEXT("bob"), TEXT("cloud"), TEXT("drift") };
	static const TCHAR* const SwayKws[]    = { TEXT("sway"), TEXT("swing"), TEXT("rock"), TEXT("tilt") };
	static const TCHAR* const PulseKws[]   = { TEXT("pulse"), TEXT("heart"), TEXT("beat"), TEXT("breath"), TEXT("glow"), TEXT("coin"), TEXT("loot"), TEXT("card") };
	static const TCHAR* const ElasticKws[] = { TEXT("elastic"), TEXT("rubber"), TEXT("snap") };
	static const TCHAR* const VinylKws[]   = { TEXT("vinyl"), TEXT("spin"), TEXT("twist") };
	static const TCHAR* const ComicKws[]   = { TEXT("slam"), TEXT("comic"), TEXT("heavy") };
	static const TCHAR* const Figure8Kws[] = { TEXT("figure8"), TEXT("figure-8"), TEXT("infinity"), TEXT("orbit"), TEXT("zero-g"), TEXT("zerog") };
	static const TCHAR* const LaserKws[]   = { TEXT("laser"), TEXT("charge"), TEXT("hum") };
	static const TCHAR* const AlertKws[]   = { TEXT("heartbeat"), TEXT("alert"), TEXT("urgent") };
	static const TCHAR* const ChimeKws[]   = { TEXT("chime"), TEXT("pendulum"), TEXT("bell") };
	static const TCHAR* const HoloKws[]    = { TEXT("holo"), TEXT("scan"), TEXT("cyber") };
	static const TCHAR* const TrophyKws[]  = { TEXT("trophy"), TEXT("fanfare"), TEXT("win"), TEXT("victory") };

	const bool bWantsRandomMix = Lower.Contains(TEXT("random"), ESearchCase::CaseSensitive);
	if (!bWantsRandomMix)
	{
		if (ContainsAny(FlagKws, UE_ARRAY_COUNT(FlagKws)))       { OrderedIndices.AddUnique(0); }
		if (ContainsAny(JellyKws, UE_ARRAY_COUNT(JellyKws)))     { OrderedIndices.AddUnique(1); }
		if (ContainsAny(BounceKws, UE_ARRAY_COUNT(BounceKws)))   { OrderedIndices.AddUnique(2); }
		if (ContainsAny(GlitchKws, UE_ARRAY_COUNT(GlitchKws)))   { OrderedIndices.AddUnique(3); }
		if (ContainsAny(ShakeKws, UE_ARRAY_COUNT(ShakeKws)))     { OrderedIndices.AddUnique(4); }
		if (ContainsAny(PunchKws, UE_ARRAY_COUNT(PunchKws)))     { OrderedIndices.AddUnique(5); }
		if (ContainsAny(FloatKws, UE_ARRAY_COUNT(FloatKws)))     { OrderedIndices.AddUnique(6); }
		if (ContainsAny(SwayKws, UE_ARRAY_COUNT(SwayKws)))       { OrderedIndices.AddUnique(7); }
		if (ContainsAny(PulseKws, UE_ARRAY_COUNT(PulseKws)))     { OrderedIndices.AddUnique(8); }
		if (ContainsAny(ElasticKws, UE_ARRAY_COUNT(ElasticKws))) { OrderedIndices.AddUnique(9); }
		if (ContainsAny(VinylKws, UE_ARRAY_COUNT(VinylKws)))     { OrderedIndices.AddUnique(10); }
		if (ContainsAny(ComicKws, UE_ARRAY_COUNT(ComicKws)))     { OrderedIndices.AddUnique(11); }
		if (ContainsAny(Figure8Kws, UE_ARRAY_COUNT(Figure8Kws))) { OrderedIndices.AddUnique(12); }
		if (ContainsAny(LaserKws, UE_ARRAY_COUNT(LaserKws)))     { OrderedIndices.AddUnique(13); }
		if (ContainsAny(AlertKws, UE_ARRAY_COUNT(AlertKws)))     { OrderedIndices.AddUnique(14); }
		if (ContainsAny(ChimeKws, UE_ARRAY_COUNT(ChimeKws)))     { OrderedIndices.AddUnique(15); }
		if (ContainsAny(HoloKws, UE_ARRAY_COUNT(HoloKws)))       { OrderedIndices.AddUnique(16); }
		if (ContainsAny(TrophyKws, UE_ARRAY_COUNT(TrophyKws)))   { OrderedIndices.AddUnique(17); }
	}

	static std::atomic<uint32> GLocalMotionGenCounter{ 0u };
	const uint32 CallSeq = GLocalMotionGenCounter.fetch_add(1u, std::memory_order_relaxed) + 1u;
	const uint64 Cycles = FPlatformTime::Cycles64();
	const uint32 PromptHash = GetTypeHash(Lower);
	const uint32 RunSalt = PromptHash
		^ (CallSeq * 2654435761u)
		^ static_cast<uint32>(Cycles & 0xFFFFFFFFu)
		^ (static_cast<uint32>(Cycles >> 32) * 2246822519u)
		^ static_cast<uint32>(FMath::Rand());
	FRandomStream Rng(static_cast<int32>(RunSalt));

	const int32 MatchedCount = OrderedIndices.Num();
	if (MatchedCount > 1)
	{
		for (int32 i = MatchedCount - 1; i > 0; --i)
		{
			const int32 j = Rng.RandRange(0, i);
			OrderedIndices.Swap(i, j);
		}
	}

	TArray<int32> RemainingIndices;
	RemainingIndices.Reserve(Archetypes.Num());
	for (int32 i = 0; i < Archetypes.Num(); ++i)
	{
		if (!OrderedIndices.Contains(i))
		{
			RemainingIndices.Add(i);
		}
	}
	for (int32 i = RemainingIndices.Num() - 1; i > 0; --i)
	{
		const int32 j = Rng.RandRange(0, i);
		RemainingIndices.Swap(i, j);
	}
	OrderedIndices.Append(RemainingIndices);

	static const TCHAR* VariantTags[] = {
		TEXT("Classic"),
		TEXT("Brisk"),
		TEXT("Bold"),
		TEXT("Velvet"),
		TEXT("Snap"),
		TEXT("Echo"),
		TEXT("Crisp"),
		TEXT("Lively"),
		TEXT("Breezy"),
		TEXT("Hyper")
	};
	static const float CycleScales[] = { 1.0f, 0.78f, 1.24f, 0.65f, 1.38f, 0.88f, 1.12f, 0.72f };
	static const float AmpScales[]   = { 1.0f, 0.74f, 1.26f, 0.86f, 1.16f, 0.66f, 1.34f, 0.92f };

	const FString SaltHex = FString::Printf(TEXT("%04x"), (RunSalt ^ (CallSeq * 7919u)) & 0xFFFFu);
	const int32 TagStartOffset = Rng.RandRange(0, UE_ARRAY_COUNT(VariantTags) - 1);
	TSet<FName> UsedIds;

	OutPresets.Reserve(SafeCount);
	for (int32 Idx = 0; Idx < SafeCount; ++Idx)
	{
		// When user asked for a specific keyword match and multiple variants,
		// first emit all matched archetypes, then cycle distinct remaining archetypes before repeating with harmonic variations.
		const int32 ArchetypeIdx = (MatchedCount > 0 && Idx < MatchedCount)
			? OrderedIndices[Idx]
			: (MatchedCount == 1 && Idx < 4)
				? OrderedIndices[0]
				: OrderedIndices[Idx % OrderedIndices.Num()];

		const FArchetype& Arch = Archetypes[ArchetypeIdx];
		const int32 VariantIdx = (MatchedCount == 1 && Idx < 4)
			? Idx
			: (Idx / OrderedIndices.Num());

		const float BaseCycleScale = CycleScales[Rng.RandRange(0, UE_ARRAY_COUNT(CycleScales) - 1)];
		const float CycleScale = FMath::Clamp(BaseCycleScale * Rng.FRandRange(0.88f, 1.14f), 0.55f, 1.65f);
		const float BaseAmpScale = AmpScales[Rng.RandRange(0, UE_ARRAY_COUNT(AmpScales) - 1)];
		const float AmpScale = FMath::Clamp(BaseAmpScale * Rng.FRandRange(0.85f, 1.18f), 0.50f, 1.50f);
		const float PhaseShift = Rng.FRandRange(0.0f, 3.14159f);

		// Strict ASCII alphanumeric/underscore PresetId with per-call salt so repeated clicks never collide.
		FString IdStr = FString::Printf(TEXT("Local_%s_%s_%d"), Arch.Slug, *SaltHex, Idx + 1);
		if (UsedIds.Contains(FName(*IdStr)))
		{
			IdStr = FString::Printf(TEXT("Local_%s_%s_%02d"), Arch.Slug, *SaltHex, Idx + 10);
		}

		FUIForgeCustomMotionRecipe Recipe;
		Recipe.PresetId = FName(*IdStr);
		UsedIds.Add(Recipe.PresetId);

		const TCHAR* Tag = VariantTags[(TagStartOffset + Idx) % UE_ARRAY_COUNT(VariantTags)];
		Recipe.DisplayName = (Idx == 0 && VariantIdx == 0 && (CallSeq % 3 == 1))
			? FString(Arch.BaseName).Left(64)
			: FString::Printf(TEXT("%s %s"), Tag, Arch.BaseName).Left(64);
		Recipe.Description = FString(Arch.Desc).Left(256);
		Recipe.Prompt = EffectivePrompt;
		Recipe.CycleSec = FMath::Clamp(Arch.BaseCycleSec * CycleScale, 0.25f, 30.0f);

		Recipe.Terms.Reserve(Arch.Terms.Num() + 1);
		const float FreqJitter = Rng.FRandRange(-0.25f, 0.75f);
		const bool bSwapSecondaryWave = (Rng.RandRange(0, 1) == 1);
		for (int32 t = 0; t < Arch.Terms.Num(); ++t)
		{
			FUIForgeCustomMotionTerm Term = Arch.Terms[t];
			if (t == 0 && (VariantIdx > 0 || Idx > 0 || (CallSeq > 1)))
			{
				Term.Freq = FMath::Clamp(Term.Freq + FreqJitter, 0.25f, 20.0f);
			}
			else if (t == 1 && bSwapSecondaryWave && Term.Wave == EUIForgeMotionWave::Sin)
			{
				Term.Wave = EUIForgeMotionWave::Cos;
			}
			Term.Amp = UIForgeHelpersPrivate::ClampTermAmpForChannel(Term.Channel, Term.Amp * AmpScale);
			Term.Phase = FMath::Clamp(Term.Phase + PhaseShift * static_cast<float>((t % 2 == 0) ? 1 : -1), -100.0f, 100.0f);
			Recipe.Terms.Add(Term);
		}

		// Add a tasteful randomized secondary harmonic term for extra personality.
		if (Recipe.Terms.Num() < 32 && (Idx > 0 || Rng.RandRange(0, 2) > 0))
		{
			const int32 HarmonicKind = Rng.RandRange(0, 3);
			if (HarmonicKind == 0)
			{
				Recipe.Terms.Add(MakeTerm(EUIForgeMotionChannel::RotateDeg, EUIForgeMotionWave::Sin, Rng.FRandRange(0.75f, 2.0f), Rng.FRandRange(1.0f, 3.2f), PhaseShift, 0.0f));
			}
			else if (HarmonicKind == 1)
			{
				Recipe.Terms.Add(MakeTerm(EUIForgeMotionChannel::ScaleX, EUIForgeMotionWave::Cos, Rng.FRandRange(1.0f, 2.5f), Rng.FRandRange(0.015f, 0.04f), PhaseShift * 0.5f, 0.0f));
			}
			else if (HarmonicKind == 2)
			{
				Recipe.Terms.Add(MakeTerm(EUIForgeMotionChannel::Opacity, EUIForgeMotionWave::Sin, Rng.FRandRange(0.75f, 2.0f), -Rng.FRandRange(0.05f, 0.14f), PhaseShift, 0.0f));
			}
			else
			{
				Recipe.Terms.Add(MakeTerm(EUIForgeMotionChannel::TranslateY, EUIForgeMotionWave::Cos, Rng.FRandRange(0.75f, 1.75f), Rng.FRandRange(1.5f, 4.5f), PhaseShift, 0.0f));
			}
		}

		OutPresets.Add(MoveTemp(Recipe));
	}
}

bool FUIForgePresetCatalog::ApplyCustomMotionPresetToStyle(FUIForgeElementStyle& Style, const FUIForgeCustomMotionRecipe& Recipe)
{
	if (Recipe.PresetId.IsNone() || Recipe.Terms.Num() == 0)
	{
		return false;
	}

	Style.bEnableMaterialAnimation = true;

	FUIForgeFXLayer NewLayer;
	NewLayer.LayerName = Recipe.PresetId;
	NewLayer.bEnabled = true;
	NewLayer.LayerType = EUIForgeFXLayerType::CustomMotion;
	NewLayer.BlendMode = EUIForgeFXBlendMode::Additive;
	NewLayer.Opacity = 1.0f;
	NewLayer.Speed = 1.0f;
	NewLayer.Intensity = 1.0f;
	NewLayer.ZOffset = 0;
	NewLayer.CustomMotionRecipe = Recipe;

	// Replace existing CustomMotion layer with same PresetId (or any previous CustomMotion layer) so presets swap cleanly.
	bool bReplaced = false;
	for (FUIForgeFXLayer& Existing : Style.FXLayers)
	{
		if (Existing.LayerType == EUIForgeFXLayerType::CustomMotion)
		{
			Existing = NewLayer;
			bReplaced = true;
			break;
		}
	}
	if (!bReplaced)
	{
		return UIForgeHelpersPrivate::AddOrReplaceLayerByName(Style, NewLayer);
	}
	return true;
}

// ============================================================================
// Custom Agent Overlay & Aura Presets
// ============================================================================

FString FUIForgePresetCatalog::GetCustomOverlayPresetsFilePath()
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("UIForgeStudio"), TEXT("CustomOverlayPresets.json"));
}

bool FUIForgePresetCatalog::ParseCustomOverlayPresetsJson(const FString& JsonText, TArray<FUIForgeCustomOverlayPreset>& OutPresets, FString& OutError, bool bAllowEmpty, bool bValidateMaterialAsset)
{
	OutPresets.Reset();
	constexpr int32 MaxCustomOverlayJsonChars = 1024 * 1024;
	if (JsonText.Len() > MaxCustomOverlayJsonChars)
	{
		OutError = FString::Printf(TEXT("JSON input exceeds maximum size of %d bytes/chars."), MaxCustomOverlayJsonChars);
		return false;
	}

	const FString Trimmed = JsonText.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		OutError = TEXT("JSON input is empty.");
		return false;
	}

	TArray<TSharedPtr<FJsonValue>> CandidateObjects;
	if (Trimmed.StartsWith(TEXT("[")))
	{
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Trimmed);
		if (!FJsonSerializer::Deserialize(Reader, CandidateObjects))
		{
			OutError = TEXT("Malformed JSON array.");
			return false;
		}
	}
	else
	{
		TSharedPtr<FJsonObject> RootObj;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Trimmed);
		if (!FJsonSerializer::Deserialize(Reader, RootObj) || !RootObj.IsValid())
		{
			OutError = TEXT("Malformed JSON object.");
			return false;
		}

		const TArray<TSharedPtr<FJsonValue>>* PresetsArr = nullptr;
		if (RootObj->TryGetArrayField(TEXT("presets"), PresetsArr) && PresetsArr)
		{
			CandidateObjects = *PresetsArr;
		}
		else
		{
			CandidateObjects.Add(MakeShared<FJsonValueObject>(RootObj));
		}
	}

	if (CandidateObjects.Num() == 0)
	{
		if (bAllowEmpty)
		{
			return true;
		}
		OutError = TEXT("No overlay preset objects found in JSON.");
		return false;
	}

	const int32 SafeCount = FMath::Min(CandidateObjects.Num(), 128);
	for (int32 Idx = 0; Idx < SafeCount; ++Idx)
	{
		if (!CandidateObjects[Idx].IsValid() || CandidateObjects[Idx]->Type != EJson::Object)
		{
			OutError = FString::Printf(TEXT("Preset[%d] is not a JSON object."), Idx);
			return false;
		}
		FUIForgeCustomOverlayPreset Preset;
		FString PresetErr;
		if (!UIForgeHelpersPrivate::ParseSingleOverlayPreset(CandidateObjects[Idx]->AsObject(), Preset, PresetErr, bValidateMaterialAsset))
		{
			OutError = FString::Printf(TEXT("Preset[%d]: %s"), Idx, *PresetErr);
			return false;
		}
		OutPresets.Add(MoveTemp(Preset));
	}

	return true;
}

FString FUIForgePresetCatalog::SerializeCustomOverlayPresetsJson(const TArray<FUIForgeCustomOverlayPreset>& Presets)
{
	TSharedPtr<FJsonObject> RootObj = MakeShared<FJsonObject>();
	RootObj->SetStringField(TEXT("version"), TEXT("2.9.0"));

	TArray<TSharedPtr<FJsonValue>> Arr;
	for (const FUIForgeCustomOverlayPreset& Preset : Presets)
	{
		if (Preset.PresetId.IsNone())
		{
			continue;
		}
		Arr.Add(MakeShared<FJsonValueObject>(UIForgeHelpersPrivate::OverlayPresetToJsonObject(Preset)));
	}
	RootObj->SetArrayField(TEXT("presets"), Arr);

	FString OutText;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutText);
	if (!FJsonSerializer::Serialize(RootObj.ToSharedRef(), Writer))
	{
		return FString();
	}
	return OutText;
}

bool FUIForgePresetCatalog::LoadCustomOverlayPresets(TArray<FUIForgeCustomOverlayPreset>& OutPresets)
{
	OutPresets.Reset();
	const FString FilePath = GetCustomOverlayPresetsFilePath();
	if (!FPaths::FileExists(FilePath))
	{
		return true;
	}

	constexpr int64 MaxCustomOverlayFileBytes = 1024 * 1024;
	const int64 FileSizeBytes = IFileManager::Get().FileSize(*FilePath);
	if (FileSizeBytes < 0 || FileSizeBytes > MaxCustomOverlayFileBytes)
	{
		return false;
	}

	FString JsonText;
	if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
	{
		return false;
	}

	FString ParseErr;
	return ParseCustomOverlayPresetsJson(JsonText, OutPresets, ParseErr, /*bAllowEmpty=*/true, /*bValidateMaterialAsset=*/false);
}

bool FUIForgePresetCatalog::SaveCustomOverlayPresets(const TArray<FUIForgeCustomOverlayPreset>& Presets, FString& OutError)
{
	const FString OutText = SerializeCustomOverlayPresetsJson(Presets);
	if (OutText.IsEmpty())
	{
		OutError = TEXT("Failed to serialize custom overlay presets JSON.");
		return false;
	}

	const FString FilePath = GetCustomOverlayPresetsFilePath();
	const FString Dir = FPaths::GetPath(FilePath);
	IFileManager::Get().MakeDirectory(*Dir, true);

	const FString TmpPath = FilePath + TEXT(".tmp");
	if (!FFileHelper::SaveStringToFile(OutText, *TmpPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		IFileManager::Get().Delete(*TmpPath, /*RequireExists=*/false, /*EvenReadOnly=*/true, /*Quiet=*/true);
		OutError = FString::Printf(TEXT("Failed to write temporary custom overlay presets file '%s'."), *TmpPath);
		return false;
	}

	if (!IFileManager::Get().Move(*FilePath, *TmpPath, /*bReplace=*/true, /*bEvenIfReadOnly=*/true))
	{
		IFileManager::Get().Delete(*TmpPath, /*RequireExists=*/false, /*EvenReadOnly=*/true, /*Quiet=*/true);
		OutError = FString::Printf(TEXT("Failed to atomically replace custom overlay presets at '%s'."), *FilePath);
		return false;
	}

	return true;
}

bool FUIForgePresetCatalog::UpsertCustomOverlayPresets(const TArray<FUIForgeCustomOverlayPreset>& Incoming, int32& OutAdded, int32& OutUpdated, FString& OutError)
{
	OutAdded = 0;
	OutUpdated = 0;

	constexpr int32 MaxTotalCustomOverlayPresets = 128;

	TArray<FUIForgeCustomOverlayPreset> Existing;
	if (FPaths::FileExists(GetCustomOverlayPresetsFilePath()) && !LoadCustomOverlayPresets(Existing))
	{
		OutError = FString::Printf(TEXT("Refusing to overwrite '%s' because existing custom overlay presets failed to load or exceeded size limit."), *GetCustomOverlayPresetsFilePath());
		return false;
	}

	for (const FUIForgeCustomOverlayPreset& Preset : Incoming)
	{
		if (Preset.PresetId.IsNone())
		{
			continue;
		}
		int32 FoundIdx = INDEX_NONE;
		for (int32 i = 0; i < Existing.Num(); ++i)
		{
			if (Existing[i].PresetId == Preset.PresetId)
			{
				FoundIdx = i;
				break;
			}
		}
		if (FoundIdx != INDEX_NONE)
		{
			Existing[FoundIdx] = Preset;
			OutUpdated++;
		}
		else
		{
			if (Existing.Num() >= MaxTotalCustomOverlayPresets)
			{
				OutError = FString::Printf(TEXT("Cannot add custom overlay preset '%s': maximum limit of %d presets reached."), *Preset.PresetId.ToString(), MaxTotalCustomOverlayPresets);
				return false;
			}
			Existing.Add(Preset);
			OutAdded++;
		}
	}

	return SaveCustomOverlayPresets(Existing, OutError);
}

bool FUIForgePresetCatalog::DeleteCustomOverlayPreset(FName PresetId, FString& OutError)
{
	if (PresetId.IsNone())
	{
		OutError = TEXT("PresetId is empty.");
		return false;
	}

	TArray<FUIForgeCustomOverlayPreset> Existing;
	if (FPaths::FileExists(GetCustomOverlayPresetsFilePath()) && !LoadCustomOverlayPresets(Existing))
	{
		OutError = FString::Printf(TEXT("Refusing to overwrite '%s' because existing custom overlay presets failed to load or exceeded size limit."), *GetCustomOverlayPresetsFilePath());
		return false;
	}
	const int32 Removed = Existing.RemoveAll([PresetId](const FUIForgeCustomOverlayPreset& P) { return P.PresetId == PresetId; });
	if (Removed == 0)
	{
		OutError = FString::Printf(TEXT("Preset '%s' not found."), *PresetId.ToString());
		return false;
	}
	return SaveCustomOverlayPresets(Existing, OutError);
}

bool FUIForgePresetCatalog::ClearCustomOverlayPresets(FString& OutError)
{
	TArray<FUIForgeCustomOverlayPreset> Empty;
	return SaveCustomOverlayPresets(Empty, OutError);
}

FString FUIForgePresetCatalog::BuildOverlayAgentPrompt(const FString& UserPrompt, int32 Count)
{
	const int32 SafeCount = FMath::Clamp(Count, 1, 12);
	const FString SafeReq = UserPrompt.TrimStartAndEnd().IsEmpty()
		? TEXT("Radiant gold reward aura, cyber hex shield, and drifting embers")
		: UserPrompt.TrimStartAndEnd();

	return FString::Printf(
		TEXT("Generate %d UI Forge Studio custom Overlay & Aura preset(s) matching this request:\n")
		TEXT("\"%s\"\n\n")
		TEXT("Return ONLY valid JSON matching this exact schema (no markdown fences needed):\n")
		TEXT("{\n")
		TEXT("  \"presets\": [\n")
		TEXT("    {\n")
		TEXT("      \"preset_id\": \"UniqueSnakeOrPascalId\",\n")
		TEXT("      \"display_name\": \"Human Readable Name\",\n")
		TEXT("      \"description\": \"Short 1-line summary\",\n")
		TEXT("      \"prompt\": \"%s\",\n")
		TEXT("      \"material_path\": \"/UIForgeStudio/Materials/Overlays/M_UIF_AuraGlow.M_UIF_AuraGlow\",\n")
		TEXT("      \"color\": { \"r\": 1.0, \"g\": 0.82, \"b\": 0.35, \"a\": 1.0 },\n")
		TEXT("      \"padding\": { \"x\": -12, \"y\": -12 },\n")
		TEXT("      \"speed\": 1.0,\n")
		TEXT("      \"intensity\": 1.15,\n")
		TEXT("      \"opacity\": 0.85,\n")
		TEXT("      \"scale\": 1.0,\n")
		TEXT("      \"feather\": 0.45,\n")
		TEXT("      \"corner_radius\": 0.18,\n")
		TEXT("      \"z_offset\": -1\n")
		TEXT("    }\n")
		TEXT("  ]\n")
		TEXT("}\n\n")
		TEXT("Available built-in overlay shaders (or any valid /UIForgeStudio/Materials/* or /Game/* MD_UI material):\n")
		TEXT("- /UIForgeStudio/Materials/Overlays/M_UIF_AuraGlow.M_UIF_AuraGlow (soft outer halo, z_offset -1)\n")
		TEXT("- /UIForgeStudio/Materials/Overlays/M_UIF_LightRays.M_UIF_LightRays (rotating sunburst rays, z_offset -1)\n")
		TEXT("- /UIForgeStudio/Materials/Overlays/M_UIF_FallingParticles.M_UIF_FallingParticles (snow/embers/sparkles, z_offset 1)\n")
		TEXT("- /UIForgeStudio/Materials/Overlays/M_UIF_DiagonalSweep.M_UIF_DiagonalSweep (glossy sheen stripe, z_offset 1)\n")
		TEXT("- /UIForgeStudio/Materials/Overlays/M_UIF_RingPulse.M_UIF_RingPulse (expanding shockwave ring, z_offset -1)\n")
		TEXT("- /UIForgeStudio/Materials/Overlays/M_UIF_RadialSegments.M_UIF_RadialSegments (spinning segmented reticle, z_offset -1)\n")
		TEXT("- /UIForgeStudio/Materials/Overlays/M_UIF_BlindWipe.M_UIF_BlindWipe (venetian blind shutter wipe, z_offset 1)\n")
		TEXT("- /UIForgeStudio/Materials/Overlays/M_UIF_WaveWarp.M_UIF_WaveWarp (liquid harmonic ripple wave, z_offset 1)\n")
		TEXT("- /UIForgeStudio/Materials/Overlays/M_UIF_HalftoneShimmer.M_UIF_HalftoneShimmer (comic halftone dot shimmer, z_offset 1)\n")
		TEXT("- /UIForgeStudio/Materials/Overlays/M_UIF_HexGridPulse.M_UIF_HexGridPulse (sci-fi hex lattice pulse, z_offset 1)\n")
		TEXT("- /UIForgeStudio/Materials/Overlays/M_UIF_CheckerWipe.M_UIF_CheckerWipe (arcade checkerboard sweep, z_offset 1)\n\n")
		TEXT("Ranges:\n")
		TEXT("- color: RGBA floats (RGB [0..10], A [0..1])\n")
		TEXT("- padding: {x,y} in [-256..512] px (negative = shrink inward to hug transparent PNG borders, positive = expand outward)\n")
		TEXT("- corner_radius: [0.0..0.5] (aspect-corrected rounded-rectangle / pill cutout mask; 0.0 = sharp rectangle, 0.5 = pill/circle)\n")
		TEXT("- speed: [0..8], intensity: [0..5], opacity: [0..1], scale: [0.1..8], feather: [0..1], z_offset: [-10..10]\n")
		TEXT("- Submit directly via POST http://127.0.0.1:19880/uiforge/v1/presets/overlay or MCP tool uiforge_add_overlay_presets"),
		SafeCount,
		*SafeReq,
		*SafeReq.Replace(TEXT("\""), TEXT("'")));
}

void FUIForgePresetCatalog::GenerateLocalOverlayPresets(const FString& UserPrompt, int32 Count, TArray<FUIForgeCustomOverlayPreset>& OutPresets)
{
	OutPresets.Reset();
	const int32 SafeCount = FMath::Clamp(Count, 1, 12);
	const FString TrimmedPrompt = UserPrompt.TrimStartAndEnd().Left(512);
	const FString EffectivePrompt = TrimmedPrompt.IsEmpty() ? TEXT("radiant aura glow") : TrimmedPrompt;
	const FString Lower = EffectivePrompt.ToLower();

	auto ContainsAny = [&Lower](const TCHAR* const* Keywords, int32 NumKeywords) -> bool
	{
		for (int32 i = 0; i < NumKeywords; ++i)
		{
			if (Lower.Contains(Keywords[i], ESearchCase::CaseSensitive))
			{
				return true;
			}
		}
		return false;
	};

	struct FColorTheme
	{
		const TCHAR* Label;
		FLinearColor Primary;
		FLinearColor Secondary;
	};

	static const FColorTheme ColorThemes[] = {
		{ TEXT("Gold"),           FLinearColor(1.00f, 0.82f, 0.28f, 1.0f), FLinearColor(1.00f, 0.94f, 0.62f, 1.0f) }, // 0: gold/holy/sun
		{ TEXT("Fire"),           FLinearColor(1.00f, 0.36f, 0.10f, 1.0f), FLinearColor(1.00f, 0.68f, 0.18f, 1.0f) }, // 1: fire/ember/flame
		{ TEXT("Frost"),          FLinearColor(0.58f, 0.88f, 1.00f, 1.0f), FLinearColor(0.86f, 0.96f, 1.00f, 1.0f) }, // 2: ice/frost/snow/blizzard
		{ TEXT("Cyber"),          FLinearColor(0.10f, 0.92f, 1.00f, 1.0f), FLinearColor(0.32f, 1.00f, 0.86f, 1.0f) }, // 3: cyber/neon/cyan
		{ TEXT("Crimson"),        FLinearColor(0.95f, 0.16f, 0.22f, 1.0f), FLinearColor(1.00f, 0.42f, 0.36f, 1.0f) }, // 4: crimson/blood/rage
		{ TEXT("Emerald"),        FLinearColor(0.22f, 0.92f, 0.44f, 1.0f), FLinearColor(0.60f, 1.00f, 0.40f, 1.0f) }, // 5: poison/emerald/green
		{ TEXT("Mythic"),         FLinearColor(0.70f, 0.32f, 1.00f, 1.0f), FLinearColor(0.92f, 0.56f, 1.00f, 1.0f) }, // 6: mythic/void/purple/arcane
		{ TEXT("Silver"),         FLinearColor(0.94f, 0.96f, 1.00f, 1.0f), FLinearColor(0.76f, 0.82f, 0.92f, 1.0f) }, // 7: white/silver
		{ TEXT("SunsetCoral"),    FLinearColor(1.00f, 0.42f, 0.35f, 1.0f), FLinearColor(1.00f, 0.68f, 0.46f, 1.0f) }, // 8: sunset/coral/peach
		{ TEXT("CyberMagenta"),   FLinearColor(0.98f, 0.16f, 0.78f, 1.0f), FLinearColor(1.00f, 0.50f, 0.92f, 1.0f) }, // 9: magenta/fuchsia/synth
		{ TEXT("ToxicLime"),      FLinearColor(0.58f, 1.00f, 0.14f, 1.0f), FLinearColor(0.82f, 1.00f, 0.44f, 1.0f) }, // 10: toxic/lime/volt
		{ TEXT("MidnightIndigo"), FLinearColor(0.26f, 0.32f, 0.98f, 1.0f), FLinearColor(0.50f, 0.58f, 1.00f, 1.0f) }, // 11: midnight/indigo/navy
		{ TEXT("ObsidianBrass"),  FLinearColor(0.86f, 0.65f, 0.28f, 1.0f), FLinearColor(0.66f, 0.48f, 0.24f, 1.0f) }, // 12: obsidian/brass/bronze
		{ TEXT("SakuraPink"),     FLinearColor(1.00f, 0.56f, 0.76f, 1.0f), FLinearColor(1.00f, 0.78f, 0.88f, 1.0f) }, // 13: sakura/pink/blossom
		{ TEXT("LavaEmber"),      FLinearColor(1.00f, 0.24f, 0.06f, 1.0f), FLinearColor(1.00f, 0.54f, 0.12f, 1.0f) }, // 14: lava/magma/volcano
		{ TEXT("OceanTeal"),      FLinearColor(0.06f, 0.78f, 0.76f, 1.0f), FLinearColor(0.34f, 0.94f, 0.92f, 1.0f) }  // 15: ocean/teal/aqua
	};

	static const TCHAR* const GoldKws[]     = { TEXT("gold"), TEXT("holy"), TEXT("sun"), TEXT("solar"), TEXT("divine"), TEXT("royal") };
	static const TCHAR* const FireKws[]     = { TEXT("fire"), TEXT("ember"), TEXT("flame"), TEXT("inferno"), TEXT("burn") };
	static const TCHAR* const IceKws[]      = { TEXT("ice"), TEXT("frost"), TEXT("snow"), TEXT("blizzard"), TEXT("frozen"), TEXT("cryo"), TEXT("chill") };
	static const TCHAR* const CyberKws[]    = { TEXT("cyber"), TEXT("neon"), TEXT("cyan"), TEXT("electric"), TEXT("laser"), TEXT("holo") };
	static const TCHAR* const CrimsonKws[]  = { TEXT("crimson"), TEXT("blood"), TEXT("rage"), TEXT("ruby"), TEXT("red"), TEXT("danger") };
	static const TCHAR* const PoisonKws[]   = { TEXT("poison"), TEXT("emerald"), TEXT("green"), TEXT("nature"), TEXT("venom") };
	static const TCHAR* const MythicKws[]   = { TEXT("mythic"), TEXT("void"), TEXT("purple"), TEXT("arcane"), TEXT("violet"), TEXT("cosmic"), TEXT("shadow") };
	static const TCHAR* const SilverKws[]   = { TEXT("white"), TEXT("silver"), TEXT("pearl"), TEXT("moon"), TEXT("ghost"), TEXT("diamond") };
	static const TCHAR* const CoralKws[]    = { TEXT("coral"), TEXT("sunset"), TEXT("peach"), TEXT("warm") };
	static const TCHAR* const MagentaKws[]  = { TEXT("magenta"), TEXT("fuchsia"), TEXT("synthwave"), TEXT("vapor") };
	static const TCHAR* const LimeKws[]     = { TEXT("toxic"), TEXT("lime"), TEXT("acid"), TEXT("volt") };
	static const TCHAR* const IndigoKws[]   = { TEXT("indigo"), TEXT("midnight"), TEXT("navy"), TEXT("night") };
	static const TCHAR* const BrassKws[]    = { TEXT("brass"), TEXT("bronze"), TEXT("obsidian"), TEXT("steampunk") };
	static const TCHAR* const SakuraKws[]   = { TEXT("sakura"), TEXT("pink"), TEXT("blossom"), TEXT("rose"), TEXT("pastel") };
	static const TCHAR* const LavaKws[]     = { TEXT("lava"), TEXT("magma"), TEXT("volcano"), TEXT("molten") };
	static const TCHAR* const TealKws[]     = { TEXT("teal"), TEXT("ocean"), TEXT("aqua"), TEXT("sea"), TEXT("lagoon") };

	TArray<int32> MatchedColors;
	const bool bWantsRandomMix = Lower.Contains(TEXT("random"), ESearchCase::CaseSensitive);
	if (!bWantsRandomMix)
	{
		if (ContainsAny(GoldKws, UE_ARRAY_COUNT(GoldKws)))       { MatchedColors.AddUnique(0); }
		if (ContainsAny(FireKws, UE_ARRAY_COUNT(FireKws)))       { MatchedColors.AddUnique(1); }
		if (ContainsAny(IceKws, UE_ARRAY_COUNT(IceKws)))         { MatchedColors.AddUnique(2); }
		if (ContainsAny(CyberKws, UE_ARRAY_COUNT(CyberKws)))     { MatchedColors.AddUnique(3); }
		if (ContainsAny(CrimsonKws, UE_ARRAY_COUNT(CrimsonKws))) { MatchedColors.AddUnique(4); }
		if (ContainsAny(PoisonKws, UE_ARRAY_COUNT(PoisonKws)))   { MatchedColors.AddUnique(5); }
		if (ContainsAny(MythicKws, UE_ARRAY_COUNT(MythicKws)))   { MatchedColors.AddUnique(6); }
		if (ContainsAny(SilverKws, UE_ARRAY_COUNT(SilverKws)))   { MatchedColors.AddUnique(7); }
		if (ContainsAny(CoralKws, UE_ARRAY_COUNT(CoralKws)))     { MatchedColors.AddUnique(8); }
		if (ContainsAny(MagentaKws, UE_ARRAY_COUNT(MagentaKws))) { MatchedColors.AddUnique(9); }
		if (ContainsAny(LimeKws, UE_ARRAY_COUNT(LimeKws)))       { MatchedColors.AddUnique(10); }
		if (ContainsAny(IndigoKws, UE_ARRAY_COUNT(IndigoKws)))   { MatchedColors.AddUnique(11); }
		if (ContainsAny(BrassKws, UE_ARRAY_COUNT(BrassKws)))     { MatchedColors.AddUnique(12); }
		if (ContainsAny(SakuraKws, UE_ARRAY_COUNT(SakuraKws)))   { MatchedColors.AddUnique(13); }
		if (ContainsAny(LavaKws, UE_ARRAY_COUNT(LavaKws)))       { MatchedColors.AddUnique(14); }
		if (ContainsAny(TealKws, UE_ARRAY_COUNT(TealKws)))       { MatchedColors.AddUnique(15); }
	}

	struct FShaderArchetype
	{
		const TCHAR* Slug;
		const TCHAR* BaseName;
		const TCHAR* Desc;
		const TCHAR* MatPath;
		FVector2D BasePadding;
		float BaseSpeed;
		float BaseIntensity;
		float BaseOpacity;
		float BaseScale;
		float BaseFeather;
		int32 ZOffset;
	};

	static const FShaderArchetype Shaders[] = {
		{ TEXT("LightRays"),        TEXT("Light Rays"),        TEXT("Rotating sunburst rays behind focal UI elements"),            TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_LightRays.M_UIF_LightRays"),               FVector2D(48.0f, 48.0f), 0.65f, 1.05f, 0.78f, 1.0f, 0.40f, -1 }, // 0
		{ TEXT("FallingParticles"), TEXT("Falling Particles"), TEXT("Drifting aspect-corrected particles, snow, or embers"),       TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_FallingParticles.M_UIF_FallingParticles"), FVector2D(16.0f, 16.0f), 1.00f, 1.05f, 0.85f, 1.0f, 0.30f,  1 }, // 1
		{ TEXT("DiagonalSweep"),    TEXT("Diagonal Sweep"),    TEXT("Glossy angled sheen sweeping smoothly across the widget"),    TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_DiagonalSweep.M_UIF_DiagonalSweep"),       FVector2D( 4.0f,  4.0f), 0.90f, 1.15f, 0.78f, 1.0f, 0.35f,  1 }, // 2
		{ TEXT("RingPulse"),        TEXT("Ring Pulse"),        TEXT("Expanding circular shockwave pulse around the widget"),       TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_RingPulse.M_UIF_RingPulse"),               FVector2D(32.0f, 32.0f), 1.10f, 1.05f, 0.85f, 1.0f, 0.35f, -1 }, // 3
		{ TEXT("RadialSegments"),   TEXT("Radial Segments"),   TEXT("Spinning segmented reticle ring for focal highlights"),       TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_RadialSegments.M_UIF_RadialSegments"),     FVector2D(28.0f, 28.0f), 0.80f, 1.00f, 0.85f, 1.0f, 0.28f, -1 }, // 4
		{ TEXT("BlindWipe"),        TEXT("Blind Wipe"),        TEXT("Stylized shutter wipe across cards and banners"),             TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_BlindWipe.M_UIF_BlindWipe"),               FVector2D( 0.0f,  0.0f), 1.00f, 0.95f, 0.68f, 1.0f, 0.30f,  1 }, // 5
		{ TEXT("WaveWarp"),         TEXT("Wave Warp"),         TEXT("Rippling liquid energy warp overlay"),                        TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_WaveWarp.M_UIF_WaveWarp"),                 FVector2D(12.0f, 12.0f), 1.10f, 1.05f, 0.72f, 1.2f, 0.38f,  1 }, // 6
		{ TEXT("HalftoneShimmer"),  TEXT("Halftone Shimmer"),  TEXT("Comic-style halftone dot shimmer highlight"),                 TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_HalftoneShimmer.M_UIF_HalftoneShimmer"),   FVector2D( 6.0f,  6.0f), 0.85f, 1.00f, 0.74f, 1.4f, 0.32f,  1 }, // 7
		{ TEXT("HexGridPulse"),     TEXT("Hex Grid Pulse"),    TEXT("Tactical sci-fi hexagonal shield lattice pulse"),             TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_HexGridPulse.M_UIF_HexGridPulse"),         FVector2D( 8.0f,  8.0f), 0.95f, 1.10f, 0.80f, 1.2f, 0.35f,  1 }, // 8
		{ TEXT("CheckerWipe"),      TEXT("Checker Wipe"),      TEXT("Crisp animated checkerboard arcade sweep"),                   TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_CheckerWipe.M_UIF_CheckerWipe"),           FVector2D( 0.0f,  0.0f), 1.00f, 0.95f, 0.68f, 1.2f, 0.25f,  1 }, // 9
		{ TEXT("AuraGlow"),         TEXT("Aura Glow"),         TEXT("Soft adaptive outer aura halo expanding around any widget"),  TEXT("/UIForgeStudio/Materials/Overlays/M_UIF_AuraGlow.M_UIF_AuraGlow"),                 FVector2D(28.0f, 28.0f), 1.00f, 1.15f, 0.86f, 1.0f, 0.45f, -1 }  // 10
	};

	static const TCHAR* const RaysKws[]     = { TEXT("rays"), TEXT("sunburst"), TEXT("godray"), TEXT("shine"), TEXT("beam") };
	static const TCHAR* const PartKws[]     = { TEXT("snow"), TEXT("sparkle"), TEXT("particle"), TEXT("ember"), TEXT("dust"), TEXT("rain"), TEXT("confetti"), TEXT("ash") };
	static const TCHAR* const SweepKws[]    = { TEXT("sweep"), TEXT("sheen"), TEXT("stripe"), TEXT("shimmer"), TEXT("glint"), TEXT("gloss") };
	static const TCHAR* const RingKws[]     = { TEXT("ring"), TEXT("pulse"), TEXT("ripple"), TEXT("shockwave"), TEXT("ping"), TEXT("radar") };
	static const TCHAR* const RadialKws[]   = { TEXT("radial"), TEXT("segment"), TEXT("reticle"), TEXT("dial"), TEXT("spinner") };
	static const TCHAR* const BlindKws[]    = { TEXT("blind"), TEXT("shutter"), TEXT("scanline"), TEXT("curtain") };
	static const TCHAR* const WaveKws[]     = { TEXT("wave"), TEXT("liquid"), TEXT("warp"), TEXT("ocean"), TEXT("water"), TEXT("flow") };
	static const TCHAR* const HalftoneKws[] = { TEXT("halftone"), TEXT("comic"), TEXT("dot"), TEXT("manga") };
	static const TCHAR* const HexKws[]      = { TEXT("hex"), TEXT("grid"), TEXT("sci-fi"), TEXT("scifi"), TEXT("shield"), TEXT("tech"), TEXT("matrix") };
	static const TCHAR* const CheckerKws[]  = { TEXT("checker"), TEXT("arcade"), TEXT("pixel"), TEXT("race") };
	static const TCHAR* const AuraKws[]     = { TEXT("aura"), TEXT("glow"), TEXT("halo"), TEXT("radiant"), TEXT("rim") };

	TArray<int32> OrderedShaders;
	if (!bWantsRandomMix)
	{
		if (ContainsAny(RaysKws, UE_ARRAY_COUNT(RaysKws)))         { OrderedShaders.AddUnique(0); }
		if (ContainsAny(PartKws, UE_ARRAY_COUNT(PartKws)))         { OrderedShaders.AddUnique(1); }
		if (ContainsAny(SweepKws, UE_ARRAY_COUNT(SweepKws)))       { OrderedShaders.AddUnique(2); }
		if (ContainsAny(RingKws, UE_ARRAY_COUNT(RingKws)))         { OrderedShaders.AddUnique(3); }
		if (ContainsAny(RadialKws, UE_ARRAY_COUNT(RadialKws)))     { OrderedShaders.AddUnique(4); }
		if (ContainsAny(BlindKws, UE_ARRAY_COUNT(BlindKws)))       { OrderedShaders.AddUnique(5); }
		if (ContainsAny(WaveKws, UE_ARRAY_COUNT(WaveKws)))         { OrderedShaders.AddUnique(6); }
		if (ContainsAny(HalftoneKws, UE_ARRAY_COUNT(HalftoneKws))) { OrderedShaders.AddUnique(7); }
		if (ContainsAny(HexKws, UE_ARRAY_COUNT(HexKws)))           { OrderedShaders.AddUnique(8); }
		if (ContainsAny(CheckerKws, UE_ARRAY_COUNT(CheckerKws)))   { OrderedShaders.AddUnique(9); }
		if (ContainsAny(AuraKws, UE_ARRAY_COUNT(AuraKws)))         { OrderedShaders.AddUnique(10); }
	}

	static std::atomic<uint32> GLocalOverlayGenCounter{ 0u };
	const uint32 CallSeq = GLocalOverlayGenCounter.fetch_add(1u, std::memory_order_relaxed) + 1u;
	const uint64 Cycles = FPlatformTime::Cycles64();
	const uint32 PromptHash = GetTypeHash(Lower);
	const uint32 RunSalt = PromptHash
		^ (CallSeq * 2654435761u)
		^ static_cast<uint32>(Cycles & 0xFFFFFFFFu)
		^ (static_cast<uint32>(Cycles >> 32) * 2246822519u)
		^ static_cast<uint32>(FMath::Rand());
	FRandomStream Rng(static_cast<int32>(RunSalt));

	const int32 MatchedShaderCount = OrderedShaders.Num();
	if (MatchedShaderCount > 1)
	{
		for (int32 i = MatchedShaderCount - 1; i > 0; --i)
		{
			const int32 j = Rng.RandRange(0, i);
			OrderedShaders.Swap(i, j);
		}
	}

	// Fallback if no color keyword matched: pick varied random palettes (respecting strong shader cues first).
	if (MatchedColors.Num() == 0)
	{
		if (OrderedShaders.Contains(1) && Lower.Contains(TEXT("blizzard")))
		{
			MatchedColors.Add(2);
		}
		else if (OrderedShaders.Contains(8))
		{
			MatchedColors.Add(3);
		}

		TArray<int32> ShuffledColors;
		ShuffledColors.Reserve(UE_ARRAY_COUNT(ColorThemes));
		for (int32 i = 0; i < UE_ARRAY_COUNT(ColorThemes); ++i)
		{
			ShuffledColors.Add(i);
		}
		for (int32 i = ShuffledColors.Num() - 1; i > 0; --i)
		{
			const int32 j = Rng.RandRange(0, i);
			ShuffledColors.Swap(i, j);
		}
		for (int32 ColorIdx : ShuffledColors)
		{
			MatchedColors.AddUnique(ColorIdx);
		}
	}
	else if (MatchedColors.Num() > 1)
	{
		for (int32 i = MatchedColors.Num() - 1; i > 0; --i)
		{
			const int32 j = Rng.RandRange(0, i);
			MatchedColors.Swap(i, j);
		}
	}

	TArray<int32> RemainingShaders;
	RemainingShaders.Reserve(UE_ARRAY_COUNT(Shaders));
	for (int32 i = 0; i < UE_ARRAY_COUNT(Shaders); ++i)
	{
		if (!OrderedShaders.Contains(i))
		{
			RemainingShaders.Add(i);
		}
	}
	for (int32 i = RemainingShaders.Num() - 1; i > 0; --i)
	{
		const int32 j = Rng.RandRange(0, i);
		RemainingShaders.Swap(i, j);
	}
	OrderedShaders.Append(RemainingShaders);

	static const TCHAR* const PillKws[]    = { TEXT("pill"), TEXT("circle"), TEXT("round"), TEXT("orb"), TEXT("capsule"), TEXT("oval") };
	static const TCHAR* const CardKws[]    = { TEXT("card"), TEXT("badge"), TEXT("tooltip"), TEXT("button") };
	static const TCHAR* const InwardKws[]  = { TEXT("inner"), TEXT("tight"), TEXT("inset"), TEXT("scan"), TEXT("wipe"), TEXT("frame") };
	static const TCHAR* const OutwardKws[] = { TEXT("aura"), TEXT("rays"), TEXT("halo"), TEXT("snow"), TEXT("glow") };
	const bool bRequestedPill    = !bWantsRandomMix && ContainsAny(PillKws, UE_ARRAY_COUNT(PillKws));
	const bool bRequestedCard    = !bWantsRandomMix && ContainsAny(CardKws, UE_ARRAY_COUNT(CardKws));
	const bool bRequestedInward  = !bWantsRandomMix && ContainsAny(InwardKws, UE_ARRAY_COUNT(InwardKws));
	const bool bRequestedOutward = !bWantsRandomMix && ContainsAny(OutwardKws, UE_ARRAY_COUNT(OutwardKws));

	static const TCHAR* VariantTags[] = {
		TEXT("Classic"),
		TEXT("Vivid"),
		TEXT("Soft"),
		TEXT("Turbo"),
		TEXT("Wide"),
		TEXT("Subtle"),
		TEXT("Radiant"),
		TEXT("Prism"),
		TEXT("Pulse"),
		TEXT("Luxe")
	};
	static const float SpeedScales[]     = { 1.00f, 1.35f, 0.72f, 1.65f, 0.85f, 0.58f, 1.20f, 0.92f };
	static const float IntensityScales[] = { 1.00f, 1.30f, 0.80f, 1.20f, 1.10f, 0.70f, 1.40f, 0.90f };
	static const float OpacityOffsets[]  = { 0.00f, 0.08f, -0.14f, 0.05f, -0.06f, -0.18f, 0.10f, -0.04f };
	static const float PadScales[]       = { 1.00f, 1.15f, 1.35f, 0.85f, 1.50f, 1.00f, 0.70f, 1.25f };
	static const float ScaleMults[]      = { 1.00f, 1.22f, 0.86f, 1.38f, 0.92f, 1.12f, 1.50f, 0.78f };
	static const float FeatherOffsets[]  = { 0.00f, -0.08f, 0.14f, -0.05f, 0.10f, 0.18f, -0.12f, 0.06f };

	const FString SaltHex = FString::Printf(TEXT("%04x"), (RunSalt ^ (CallSeq * 7919u)) & 0xFFFFu);
	const int32 TagStartOffset = Rng.RandRange(0, UE_ARRAY_COUNT(VariantTags) - 1);
	TSet<FName> UsedIds;

	OutPresets.Reserve(SafeCount);
	for (int32 Idx = 0; Idx < SafeCount; ++Idx)
	{
		const int32 ShaderIdx = (MatchedShaderCount == 1 && Idx < 3)
			? OrderedShaders[0]
			: OrderedShaders[Idx % OrderedShaders.Num()];
		const FShaderArchetype& Shader = Shaders[ShaderIdx];

		const FColorTheme& CTheme = ColorThemes[MatchedColors[Idx % MatchedColors.Num()]];
		const float BlendFactor = Rng.FRandRange(0.0f, 0.85f);
		FLinearColor VariantColor = FMath::Lerp(CTheme.Primary, CTheme.Secondary, BlendFactor);
		VariantColor.R = FMath::Clamp(VariantColor.R + Rng.FRandRange(-0.06f, 0.06f), 0.0f, 1.0f);
		VariantColor.G = FMath::Clamp(VariantColor.G + Rng.FRandRange(-0.06f, 0.06f), 0.0f, 1.0f);
		VariantColor.B = FMath::Clamp(VariantColor.B + Rng.FRandRange(-0.06f, 0.06f), 0.0f, 1.0f);
		VariantColor.A = 1.0f;

		const int32 VarIdx = Rng.RandRange(0, UE_ARRAY_COUNT(SpeedScales) - 1);
		const TCHAR* VarTag = VariantTags[(TagStartOffset + Idx) % UE_ARRAY_COUNT(VariantTags)];
		FString IdStr = FString::Printf(TEXT("LocalOvl_%s_%s_%s_%d"), CTheme.Label, Shader.Slug, *SaltHex, Idx + 1);
		if (UsedIds.Contains(FName(*IdStr)))
		{
			IdStr = FString::Printf(TEXT("LocalOvl_%s_%s_%s_%02d"), CTheme.Label, Shader.Slug, *SaltHex, Idx + 10);
		}

		FUIForgeCustomOverlayPreset Preset;
		Preset.PresetId = FName(*IdStr);
		UsedIds.Add(Preset.PresetId);

		Preset.DisplayName = (Idx == 0 && (CallSeq % 3 == 1))
			? FString::Printf(TEXT("%s %s"), CTheme.Label, Shader.BaseName).Left(64)
			: FString::Printf(TEXT("%s %s %s"), VarTag, CTheme.Label, Shader.BaseName).Left(64);
		Preset.Description = FString::Printf(TEXT("%s (%s palette)"), Shader.Desc, CTheme.Label).Left(256);
		Preset.Prompt = EffectivePrompt;
		Preset.MaterialPath = Shader.MatPath;
		Preset.Color = VariantColor;

		// Smart inward/outward padding and rounded/pill CornerRadius driven by prompt cues or random mix.
		if (bWantsRandomMix)
		{
			const bool bUseInward = (Shader.ZOffset > 0 && ((Idx + Rng.RandRange(0, 1)) % 2 == 0));
			const float PadXY = bUseInward ? Rng.FRandRange(-12.0f, -4.0f) : Rng.FRandRange(10.0f, 24.0f);
			Preset.Padding = FVector2D(FMath::RoundToFloat(PadXY), FMath::RoundToFloat(PadXY));

			const int32 ShapeRoll = (Idx + Rng.RandRange(0, 2)) % 3;
			if (ShapeRoll == 0)
			{
				Preset.CornerRadius = 0.0f;
			}
			else if (ShapeRoll == 1)
			{
				Preset.CornerRadius = Rng.FRandRange(0.12f, 0.22f);
			}
			else
			{
				Preset.CornerRadius = Rng.FRandRange(0.36f, 0.45f);
			}
		}
		else
		{
			if (bRequestedInward)
			{
				const float InPad = FMath::RoundToFloat(Rng.FRandRange(-10.0f, -4.0f));
				Preset.Padding = FVector2D(InPad, InPad);
			}
			else if (bRequestedOutward)
			{
				const float OutPad = FMath::RoundToFloat(Rng.FRandRange(12.0f, 24.0f));
				Preset.Padding = FVector2D(OutPad, OutPad);
			}
			else
			{
				const float PadFactor = PadScales[VarIdx] * Rng.FRandRange(0.85f, 1.15f);
				Preset.Padding = FVector2D(
					FMath::Clamp(Shader.BasePadding.X * PadFactor, -256.0f, 512.0f),
					FMath::Clamp(Shader.BasePadding.Y * PadFactor, -256.0f, 512.0f));
			}

			if (bRequestedPill)
			{
				Preset.CornerRadius = Rng.FRandRange(0.40f, 0.48f);
			}
			else if (bRequestedCard)
			{
				Preset.CornerRadius = Rng.FRandRange(0.12f, 0.22f);
			}
			else
			{
				Preset.CornerRadius = (Shader.ZOffset > 0 && Rng.RandRange(0, 2) == 0) ? Rng.FRandRange(0.10f, 0.22f) : 0.0f;
			}
		}

		Preset.Speed = FMath::Clamp(Shader.BaseSpeed * SpeedScales[VarIdx] * Rng.FRandRange(0.88f, 1.14f), 0.0f, 8.0f);
		Preset.Intensity = FMath::Clamp(Shader.BaseIntensity * IntensityScales[VarIdx] * Rng.FRandRange(0.88f, 1.14f), 0.0f, 5.0f);
		Preset.Opacity = FMath::Clamp(Shader.BaseOpacity + OpacityOffsets[VarIdx] + Rng.FRandRange(-0.05f, 0.05f), 0.15f, 1.0f);
		Preset.Scale = FMath::Clamp(Shader.BaseScale * ScaleMults[VarIdx] * Rng.FRandRange(0.90f, 1.12f), 0.1f, 8.0f);
		Preset.Feather = FMath::Clamp(Shader.BaseFeather + FeatherOffsets[VarIdx] + Rng.FRandRange(-0.04f, 0.04f), 0.0f, 1.0f);
		Preset.CornerRadius = FMath::Clamp(Preset.CornerRadius, 0.0f, 0.5f);
		Preset.ZOffset = FMath::Clamp(Shader.ZOffset, -10, 10);

		OutPresets.Add(MoveTemp(Preset));
	}
}

bool FUIForgePresetCatalog::ApplyCustomOverlayPresetToStyle(FUIForgeElementStyle& Style, const FUIForgeCustomOverlayPreset& Preset)
{
	if (Preset.PresetId.IsNone() || !UIForgeHelpersPrivate::IsSafeOverlayMaterialPath(Preset.MaterialPath))
	{
		return false;
	}

	const FString NormObjPath = UIForgeHelpersPrivate::NormalizeOverlayObjectPath(Preset.MaterialPath);
	UMaterialInterface* Mat = UIForgeHelpersPrivate::SafeLoadUIMatNoWarn(*NormObjPath);
	if (!IsValid(Mat))
	{
		return false;
	}

	FUIForgeFXLayer Layer;
	Layer.LayerName = Preset.PresetId;
	Layer.bEnabled = true;
	Layer.LayerType = EUIForgeFXLayerType::MaterialOverlay;
	Layer.BlendMode = EUIForgeFXBlendMode::Additive;
	Layer.Material = Mat;
	Layer.Sprite = nullptr;
	Layer.Opacity = UIForgeHelpersPrivate::ClampFiniteFloat(Preset.Opacity, 0.85f, 0.0f, 1.0f);
	Layer.Speed = UIForgeHelpersPrivate::ClampFiniteFloat(Preset.Speed, 1.0f, 0.0f, 8.0f);
	Layer.Intensity = UIForgeHelpersPrivate::ClampFiniteFloat(Preset.Intensity, 1.0f, 0.0f, 5.0f);
	Layer.TintColor = Preset.Color;
	Layer.ZOffset = FMath::Clamp(Preset.ZOffset, -10, 10);
	Layer.bIsOverlayEffect = true;
	Layer.OverlayPadding = FVector2D(
		UIForgeHelpersPrivate::ClampFiniteFloat(Preset.Padding.X, 24.0f, -256.0f, 512.0f),
		UIForgeHelpersPrivate::ClampFiniteFloat(Preset.Padding.Y, 24.0f, -256.0f, 512.0f));
	Layer.OverlayScale = UIForgeHelpersPrivate::ClampFiniteFloat(Preset.Scale, 1.0f, 0.05f, 16.0f);
	Layer.OverlayFeather = UIForgeHelpersPrivate::ClampFiniteFloat(Preset.Feather, 0.35f, 0.0f, 1.0f);
	Layer.OverlayCornerRadius = UIForgeHelpersPrivate::ClampFiniteFloat(Preset.CornerRadius, 0.0f, 0.0f, 0.5f);
	Layer.OverlayColor = Preset.Color;

	Style.bEnableMaterialAnimation = true;
	return UIForgeHelpersPrivate::AddOrReplaceLayerByName(Style, Layer);
}

const FString& FUIForgePresetCatalog::GetBuiltInSampleProjectRoot()
{
	static const FString SampleRoot(UUIForgeEditorSettings::BuiltInSampleProjectRoot);
	return SampleRoot;
}

void FUIForgePresetCatalog::GetBuiltInSampleHierarchy(TArray<FUIForgeScreenHierarchyEntry>& OutEntries)
{
	OutEntries.Reset();
	const FString& Root = GetBuiltInSampleProjectRoot();

	auto AddLink = [&OutEntries, &Root](const TCHAR* ParentName, const TCHAR* ChildName, const TCHAR* Label)
	{
		FUIForgeScreenHierarchyEntry Entry;
		Entry.ProjectRootPath = Root;
		Entry.ParentWBPPath = FString::Printf(TEXT("%s/%s.%s"), *Root, ParentName, ParentName);
		Entry.ChildWBPPath = FString::Printf(TEXT("%s/%s.%s"), *Root, ChildName, ChildName);
		Entry.LinkLabel = Label;
		OutEntries.Add(Entry);
	};

	AddLink(TEXT("WBP_DF_MainMenu"), TEXT("WBP_DF_SettingsModal"), TEXT("MODAL"));
	AddLink(TEXT("WBP_DF_ActionRPG_HUD"), TEXT("WBP_DF_InventoryLoadout"), TEXT("POPUP"));
	AddLink(TEXT("WBP_DF_ActionRPG_HUD"), TEXT("WBP_DF_VictoryLootModal"), TEXT("MODAL"));
	AddLink(TEXT("WBP_DF_SkillTree"), TEXT("WBP_DF_SkillTooltip"), TEXT("POPUP"));
}

bool FUIForgePresetCatalog::CloneBuiltInSampleProjectToGame(const FString& DestProjectName, FString& OutRootPath, FString& OutError)
{
	OutRootPath.Reset();
	OutError.Reset();

	const FString BaseSafeName = SanitizeSafePackageName(DestProjectName, TEXT("DarkFantasyDemo"));
	if (BaseSafeName.IsEmpty() || IsWindowsReservedName(BaseSafeName))
	{
		OutError = TEXT("Invalid destination project name.");
		return false;
	}

	// Ensure we never overwrite an existing user project.
	FString ChosenName;
	const FString DiskUIRoot = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("UI"));
	bool bFoundFreeName = false;
	for (int32 Attempt = 1; Attempt <= 20; ++Attempt)
	{
		const FString CandidateName = (Attempt == 1) ? BaseSafeName : FString::Printf(TEXT("%s_%d"), *BaseSafeName, Attempt);
		const FString CandidateDisk = FPaths::Combine(DiskUIRoot, CandidateName);
		if (!IFileManager::Get().DirectoryExists(*CandidateDisk))
		{
			ChosenName = CandidateName;
			bFoundFreeName = true;
			break;
		}
	}
	if (!bFoundFreeName)
	{
		OutError = FString::Printf(TEXT("Could not allocate a free folder name under /Game/UI/%s*."), *BaseSafeName);
		return false;
	}

	OutRootPath = FString::Printf(TEXT("/Game/UI/%s"), *ChosenName);
	if (!UUIForgeEditorSettings::IsValidProjectFolderPath(OutRootPath))
	{
		OutError = FString::Printf(TEXT("Rejected unsafe target project path: %s"), *OutRootPath);
		return false;
	}

	const FString& SampleRoot = GetBuiltInSampleProjectRoot();
	IAssetRegistry& AssetRegistry = FAssetRegistryModule::GetRegistry();
	FARFilter SampleFilter;
	SampleFilter.PackagePaths.Add(*SampleRoot);
	SampleFilter.bRecursivePaths = true;
	TArray<FAssetData> SampleAssets;
	AssetRegistry.GetAssets(SampleFilter, SampleAssets);

	if (SampleAssets.Num() == 0)
	{
		OutError = TEXT("Built-in sample project assets were not found under /UIForgeStudio/Demo/DarkFantasyShowcase.");
		return false;
	}

	IAssetTools& AssetTools = FAssetToolsModule::GetModule().Get();
	int32 CopiedCount = 0;
	const FString Prefix = SampleRoot + TEXT("/");

	auto SaveDuplicatedPackage = [](UObject* Obj) -> bool
	{
		if (!IsValid(Obj)) { return false; }
		UPackage* Pkg = Obj->GetOutermost();
		if (!IsValid(Pkg) || Pkg == GetTransientPackage()) { return false; }
		const FString Filename = FPackageName::LongPackageNameToFilename(Pkg->GetName(), FPackageName::GetAssetPackageExtension());
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
		FSavePackageArgs SaveArgs;
		SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
		SaveArgs.SaveFlags = SAVE_NoError;
		return UPackage::SavePackage(Pkg, Obj, *Filename, SaveArgs);
	};

	TArray<UObject*> DuplicatedObjects;
	for (const FAssetData& Data : SampleAssets)
	{
		const FTopLevelAssetPath ClassPath = Data.AssetClassPath;
		if (ClassPath != UWidgetBlueprint::StaticClass()->GetClassPathName()
			&& ClassPath != UUIForgeThemeDataAsset::StaticClass()->GetClassPathName())
		{
			continue;
		}
		const FString SrcPkg = Data.PackageName.ToString();
		if (!SrcPkg.StartsWith(Prefix, ESearchCase::IgnoreCase))
		{
			continue;
		}
		const FString RelPkg = SrcPkg.Mid(Prefix.Len());
		const FString AssetName = Data.AssetName.ToString();
		const FString RelFolder = FPackageName::GetLongPackagePath(RelPkg);
		const FString DestFolder = RelFolder.IsEmpty() ? OutRootPath : (OutRootPath / RelFolder);
		const FString DestPkg = DestFolder / AssetName;

		if (FPackageName::DoesPackageExist(DestPkg))
		{
			continue;
		}
		UObject* SrcObj = LoadObject<UObject>(nullptr, *Data.GetObjectPathString());
		if (!IsValid(SrcObj))
		{
			continue;
		}
		if (UObject* Dup = AssetTools.DuplicateAsset(AssetName, DestFolder, SrcObj))
		{
			Dup->MarkPackageDirty();
			DuplicatedObjects.Add(Dup);
			++CopiedCount;
		}
	}

	if (CopiedCount == 0)
	{
		OutError = TEXT("Failed to duplicate any assets from the built-in sample project.");
		return false;
	}

	int32 SaveFailures = 0;
	for (UObject* Dup : DuplicatedObjects)
	{
		if (!SaveDuplicatedPackage(Dup))
		{
			++SaveFailures;
		}
	}
	if (SaveFailures > 0)
	{
		OutError = FString::Printf(TEXT("Cloned %d assets into %s, but %d failed to save."), CopiedCount, *OutRootPath, SaveFailures);
		return false;
	}

	// Register cloned hierarchy links into per-user settings (deduped).
	if (UUIForgeEditorSettings* Settings = GetMutableDefault<UUIForgeEditorSettings>())
	{
		TArray<FUIForgeScreenHierarchyEntry> SampleLinks;
		GetBuiltInSampleHierarchy(SampleLinks);
		for (const FUIForgeScreenHierarchyEntry& Link : SampleLinks)
		{
			FUIForgeScreenHierarchyEntry Cloned = Link;
			Cloned.ProjectRootPath = OutRootPath;
			Cloned.ParentWBPPath = Link.ParentWBPPath.Replace(*SampleRoot, *OutRootPath, ESearchCase::IgnoreCase);
			Cloned.ChildWBPPath = Link.ChildWBPPath.Replace(*SampleRoot, *OutRootPath, ESearchCase::IgnoreCase);
			const bool bExists = Settings->ScreenHierarchy.ContainsByPredicate([&Cloned](const FUIForgeScreenHierarchyEntry& E)
			{
				return E.ProjectRootPath.Equals(Cloned.ProjectRootPath, ESearchCase::IgnoreCase)
					&& E.ChildWBPPath.Equals(Cloned.ChildWBPPath, ESearchCase::IgnoreCase);
			});
			if (!bExists)
			{
				Settings->ScreenHierarchy.Add(Cloned);
			}
		}
		Settings->ActiveUIProjectPath = OutRootPath;
		Settings->SaveConfig();
	}

	return true;
}

void FUIForgePresetCatalog::ListUIProjects(TArray<FUIForgeProjectInfo>& OutProjects)
{
	OutProjects.Reset();

	IAssetRegistry& AssetRegistry = FAssetRegistryModule::GetRegistry();
	TMap<FString, FUIForgeProjectInfo> ProjectMap;

	auto GetOrCreateProject = [&ProjectMap](const FString& ProjectName) -> FUIForgeProjectInfo&
	{
		if (FUIForgeProjectInfo* Existing = ProjectMap.Find(ProjectName))
		{
			return *Existing;
		}
		FUIForgeProjectInfo Info;
		Info.Name = ProjectName;
		Info.RootPath = FString::Printf(TEXT("/Game/UI/%s"), *ProjectName);
		return ProjectMap.Add(ProjectName, MoveTemp(Info));
	};

	// Discover sub-folders via AssetRegistry assets under /Game/UI (zero sync loading).
	FARFilter AllFilter;
	AllFilter.PackagePaths.Add(TEXT("/Game/UI"));
	AllFilter.bRecursivePaths = true;
	TArray<FAssetData> Assets;
	AssetRegistry.GetAssets(AllFilter, Assets);

	const FString Prefix = TEXT("/Game/UI/");
	for (const FAssetData& Data : Assets)
	{
		const FString PkgName = Data.PackageName.ToString();
		if (!PkgName.StartsWith(Prefix))
		{
			continue;
		}

		const FString Remainder = PkgName.Mid(Prefix.Len());
		TArray<FString> Segments;
		Remainder.ParseIntoArray(Segments, TEXT("/"), true);
		if (Segments.Num() < 2)
		{
			continue;
		}

		const FString ProjectName = Segments[0];
		FUIForgeProjectInfo& Info = GetOrCreateProject(ProjectName);

		const FString ObjPath = Data.GetObjectPathString();
		const FTopLevelAssetPath ClassPath = Data.AssetClassPath;

		if (ClassPath == UWidgetBlueprint::StaticClass()->GetClassPathName())
		{
			Info.ScreenWBPs.AddUnique(ObjPath);
		}
		else if (ClassPath == UUIForgeThemeDataAsset::StaticClass()->GetClassPathName())
		{
			if (Segments.Num() >= 4 && Segments[1].Equals(TEXT("Variants"), ESearchCase::IgnoreCase))
			{
				Info.VariantNames.AddUnique(Segments[2]);
			}
			else if (Segments.Num() >= 3 && Segments[1].Equals(TEXT("Themes"), ESearchCase::IgnoreCase))
			{
				Info.DefaultThemes.AddUnique(ObjPath);
			}
			else if (Segments.Num() == 2 && Data.AssetName.ToString().StartsWith(TEXT("DA_UIF_Theme_")))
			{
				Info.DefaultThemes.AddUnique(ObjPath);
			}
		}
	}

	// Also include empty /Game/UI/<Name> folders present on disk.
	const FString DiskUIRoot = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("UI"));
	TArray<FString> DiskDirs;
	IFileManager::Get().FindFiles(DiskDirs, *(DiskUIRoot / TEXT("*")), false, true);
	for (const FString& DirName : DiskDirs)
	{
		if (DirName.IsEmpty() || DirName.StartsWith(TEXT(".")) || IsWindowsReservedName(DirName))
		{
			continue;
		}
		FUIForgeProjectInfo& Info = GetOrCreateProject(DirName);

		const FString VariantsDir = FPaths::Combine(DiskUIRoot, DirName, TEXT("Variants"));
		TArray<FString> VariantDirs;
		IFileManager::Get().FindFiles(VariantDirs, *(VariantsDir / TEXT("*")), false, true);
		for (const FString& VName : VariantDirs)
		{
			if (!VName.IsEmpty() && !VName.StartsWith(TEXT(".")) && !IsWindowsReservedName(VName))
			{
				Info.VariantNames.AddUnique(VName);
			}
		}
	}

	ProjectMap.GenerateValueArray(OutProjects);
	OutProjects.Sort([](const FUIForgeProjectInfo& A, const FUIForgeProjectInfo& B)
	{
		return A.Name < B.Name;
	});
	for (FUIForgeProjectInfo& P : OutProjects)
	{
		P.ScreenWBPs.Sort();
		P.DefaultThemes.Sort();
		P.VariantNames.Sort();
	}

	// Append built-in read-only Sample Project (zero sync loading) so fresh installs show full hierarchy immediately.
	const FString& SampleRoot = GetBuiltInSampleProjectRoot();
	FARFilter SampleFilter;
	SampleFilter.PackagePaths.Add(*SampleRoot);
	SampleFilter.bRecursivePaths = true;
	TArray<FAssetData> SampleAssets;
	AssetRegistry.GetAssets(SampleFilter, SampleAssets);

	if (SampleAssets.Num() > 0)
	{
		FUIForgeProjectInfo SampleInfo;
		SampleInfo.Name = TEXT("DarkFantasyShowcase (Demo)");
		SampleInfo.RootPath = SampleRoot;
		SampleInfo.bIsBuiltInSample = true;

		const FString SamplePrefix = SampleRoot + TEXT("/");
		for (const FAssetData& Data : SampleAssets)
		{
			const FString PkgName = Data.PackageName.ToString();
			if (!PkgName.StartsWith(SamplePrefix, ESearchCase::IgnoreCase))
			{
				continue;
			}
			const FString Remainder = PkgName.Mid(SamplePrefix.Len());
			TArray<FString> Segments;
			Remainder.ParseIntoArray(Segments, TEXT("/"), true);
			if (Segments.Num() == 0)
			{
				continue;
			}

			const FString ObjPath = Data.GetObjectPathString();
			const FTopLevelAssetPath ClassPath = Data.AssetClassPath;
			if (ClassPath == UWidgetBlueprint::StaticClass()->GetClassPathName())
			{
				SampleInfo.ScreenWBPs.AddUnique(ObjPath);
			}
			else if (ClassPath == UUIForgeThemeDataAsset::StaticClass()->GetClassPathName())
			{
				if (Segments.Num() >= 3 && Segments[0].Equals(TEXT("Variants"), ESearchCase::IgnoreCase))
				{
					SampleInfo.VariantNames.AddUnique(Segments[1]);
				}
				else if (Segments.Num() == 1 && Data.AssetName.ToString().StartsWith(TEXT("DA_UIF_Theme_")))
				{
					SampleInfo.DefaultThemes.AddUnique(ObjPath);
				}
				else if (Segments.Num() >= 2 && Segments[0].Equals(TEXT("Themes"), ESearchCase::IgnoreCase))
				{
					SampleInfo.DefaultThemes.AddUnique(ObjPath);
				}
			}
		}

		if (SampleInfo.ScreenWBPs.Num() > 0)
		{
			SampleInfo.ScreenWBPs.Sort();
			SampleInfo.DefaultThemes.Sort();
			SampleInfo.VariantNames.Sort();
			OutProjects.Add(MoveTemp(SampleInfo));
		}
	}
}

bool FUIForgePresetCatalog::CreateUIProject(const FString& ProjectName, FString& OutRootPath, FString& OutError)
{
	const FString SafeName = SanitizeSafePackageName(ProjectName, TEXT(""));
	if (SafeName.IsEmpty() || IsWindowsReservedName(SafeName))
	{
		OutError = TEXT("Invalid project name. Use letters, numbers, or underscores.");
		return false;
	}

	OutRootPath = FString::Printf(TEXT("/Game/UI/%s"), *SafeName);
	if (!UUIForgeEditorSettings::IsValidProjectFolderPath(OutRootPath))
	{
		OutError = FString::Printf(TEXT("Rejected unsafe project path: %s"), *OutRootPath);
		return false;
	}

	const FString DiskRoot = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("UI"), SafeName);
	IFileManager& FM = IFileManager::Get();
	const bool bOk = FM.MakeDirectory(*DiskRoot, true)
		&& FM.MakeDirectory(*(DiskRoot / TEXT("Screens")), true)
		&& FM.MakeDirectory(*(DiskRoot / TEXT("Themes")), true)
		&& FM.MakeDirectory(*(DiskRoot / TEXT("Variants")), true);
	if (!bOk)
	{
		OutError = FString::Printf(TEXT("Failed to create folders under '%s'."), *DiskRoot);
		return false;
	}

	return true;
}

void FUIForgePresetCatalog::ListProjectThemes(const FString& ProjectRootPath, const FString& VariantName, TArray<FString>& OutThemePaths)
{
	OutThemePaths.Reset();
	const FString NormRoot = UIForgeHelpersPrivate::NormalizeFolderNoTrailingSlash(ProjectRootPath);
	if (!UUIForgeEditorSettings::IsValidPreviewProjectRoot(NormRoot))
	{
		return;
	}

	IAssetRegistry& AssetRegistry = FAssetRegistryModule::GetRegistry();
	TSet<FString> Seen;

	auto CollectInFolder = [&](const FString& Folder, bool bRecursive, bool bRequireThemePrefix)
	{
		FARFilter Filter;
		Filter.ClassPaths.Add(UUIForgeThemeDataAsset::StaticClass()->GetClassPathName());
		Filter.PackagePaths.Add(*Folder);
		Filter.bRecursivePaths = bRecursive;
		Filter.bRecursiveClasses = true;

		TArray<FAssetData> Assets;
		AssetRegistry.GetAssets(Filter, Assets);
		for (const FAssetData& Data : Assets)
		{
			if (bRequireThemePrefix && !Data.AssetName.ToString().StartsWith(TEXT("DA_UIF_Theme_")))
			{
				continue;
			}
			const FString ObjPath = Data.GetObjectPathString();
			if (!Seen.Contains(ObjPath))
			{
				Seen.Add(ObjPath);
				OutThemePaths.Add(ObjPath);
			}
		}
	};

	const FString CleanVariant = VariantName.TrimStartAndEnd();
	if (CleanVariant.IsEmpty())
	{
		CollectInFolder(NormRoot / TEXT("Themes"), true, false);
		CollectInFolder(NormRoot, false, true);
	}
	else
	{
		const FString SafeVariant = SanitizeSafePackageName(CleanVariant, TEXT(""));
		if (!SafeVariant.IsEmpty())
		{
			CollectInFolder(NormRoot / TEXT("Variants") / SafeVariant, true, false);
		}
	}

	OutThemePaths.Sort();
}

bool FUIForgePresetCatalog::DuplicateProjectAsVariant(const FString& ProjectRootPath, const FString& VariantName, int32& OutCopiedCount, FString& OutVariantFolder, FString& OutError)
{
	OutCopiedCount = 0;
	OutVariantFolder.Reset();

	const FString NormRoot = UIForgeHelpersPrivate::NormalizeFolderNoTrailingSlash(ProjectRootPath);
	if (!UUIForgeEditorSettings::IsValidProjectFolderPath(NormRoot))
	{
		OutError = FString::Printf(TEXT("Invalid project root path: '%s'."), *ProjectRootPath);
		return false;
	}

	const FString SafeVariant = SanitizeSafePackageName(VariantName, TEXT(""));
	if (SafeVariant.IsEmpty() || IsWindowsReservedName(SafeVariant))
	{
		OutError = TEXT("Invalid variant name. Use letters, numbers, or underscores.");
		return false;
	}

	OutVariantFolder = FString::Printf(TEXT("%s/Variants/%s"), *NormRoot, *SafeVariant);
	if (!UUIForgeEditorSettings::IsValidProjectFolderPath(OutVariantFolder))
	{
		OutError = FString::Printf(TEXT("Rejected unsafe variant folder path: '%s'."), *OutVariantFolder);
		return false;
	}

	TArray<FString> SourceThemePaths;
	ListProjectThemes(NormRoot, FString(), SourceThemePaths);
	if (SourceThemePaths.Num() == 0)
	{
		OutError = FString::Printf(TEXT("No default themes found in '%s/Themes' or root 'DA_UIF_Theme_*'."), *NormRoot);
		return false;
	}

	IAssetTools& AssetTools = FAssetToolsModule::GetModule().Get();
	for (const FString& ObjPath : SourceThemePaths)
	{
		UUIForgeThemeDataAsset* SourceTheme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *ObjPath);
		if (!IsValid(SourceTheme))
		{
			continue;
		}

		const FString NewAssetName = SourceTheme->GetName();
		const FString TargetPackage = OutVariantFolder / NewAssetName;
		if (FPackageName::DoesPackageExist(TargetPackage))
		{
			// Skip already-existing variant theme to avoid overwriting user edits.
			continue;
		}

		if (UObject* Duplicated = AssetTools.DuplicateAsset(NewAssetName, OutVariantFolder, SourceTheme))
		{
			Duplicated->MarkPackageDirty();
			OutCopiedCount++;
		}
	}

	return true;
}

bool FUIForgePresetCatalog::ApplyTopNav5x2PresetToStyle(FUIForgeElementStyle& Style, FString& OutSummary)
{
	UTexture2D* IdleTex           = UIForgeHelpersPrivate::SafeLoadTex(TEXT("/UIForgeStudio/Textures/TopMenuTabs/T_TopNav_Inactive_BaseFill.T_TopNav_Inactive_BaseFill"));
	UTexture2D* HoveredTex        = UIForgeHelpersPrivate::SafeLoadTex(TEXT("/UIForgeStudio/Textures/TopMenuTabs/T_TopNav_Inactive_Hover.T_TopNav_Inactive_Hover"));
	UTexture2D* PressedTex        = UIForgeHelpersPrivate::SafeLoadTex(TEXT("/UIForgeStudio/Textures/TopMenuTabs/T_TopNav_Inactive_Pressed.T_TopNav_Inactive_Pressed"));
	UTexture2D* DisabledTex       = UIForgeHelpersPrivate::SafeLoadTex(TEXT("/UIForgeStudio/Textures/TopMenuTabs/T_TopNav_Inactive_Disabled.T_TopNav_Inactive_Disabled"));
	UTexture2D* ActiveTex         = UIForgeHelpersPrivate::SafeLoadTex(TEXT("/UIForgeStudio/Textures/TopMenuTabs/T_TopNav_Active_Selected.T_TopNav_Active_Selected"));
	UTexture2D* ActiveHoveredTex  = UIForgeHelpersPrivate::SafeLoadTex(TEXT("/UIForgeStudio/Textures/TopMenuTabs/T_TopNav_Active_Hover.T_TopNav_Active_Hover"));
	UTexture2D* ActivePressedTex  = UIForgeHelpersPrivate::SafeLoadTex(TEXT("/UIForgeStudio/Textures/TopMenuTabs/T_TopNav_Active_Pressed.T_TopNav_Active_Pressed"));
	UTexture2D* ActiveDisabledTex = UIForgeHelpersPrivate::SafeLoadTex(TEXT("/UIForgeStudio/Textures/TopMenuTabs/T_TopNav_Active_Disabled.T_TopNav_Active_Disabled"));

	if (!IsValid(IdleTex) && !IsValid(ActiveTex))
	{
		OutSummary = TEXT("Failed to load TopNav 5x2 sprites from /UIForgeStudio/Textures/TopMenuTabs/");
		return false;
	}

	Style.IdleSprite           = IdleTex;
	Style.HoveredSprite        = HoveredTex;
	Style.PressedSprite        = PressedTex;
	Style.DisabledSprite       = DisabledTex;
	Style.ActiveSprite         = ActiveTex;
	Style.ActiveHoveredSprite  = ActiveHoveredTex;
	Style.ActivePressedSprite  = ActivePressedTex;
	Style.ActiveDisabledSprite = ActiveDisabledTex;

	// Clear flat material override so the crisp sprites render immediately.
	Style.IdleMaterial = nullptr;
	Style.bUse9Slice = false;
	Style.bOverrideJuice = true;
	Style.HoverScale = 1.0f;
	Style.PressScale = 1.0f;

	int32 LoadedCount = 0;
	LoadedCount += IsValid(IdleTex) ? 1 : 0;
	LoadedCount += IsValid(HoveredTex) ? 1 : 0;
	LoadedCount += IsValid(PressedTex) ? 1 : 0;
	LoadedCount += IsValid(DisabledTex) ? 1 : 0;
	LoadedCount += IsValid(ActiveTex) ? 1 : 0;
	LoadedCount += IsValid(ActiveHoveredTex) ? 1 : 0;
	LoadedCount += IsValid(ActivePressedTex) ? 1 : 0;
	LoadedCount += IsValid(ActiveDisabledTex) ? 1 : 0;

	OutSummary = FString::Printf(TEXT("Applied TopNav 5x2 (%d/8 sprites)"), LoadedCount);
	return true;
}

int32 FUIForgePresetCatalog::AutoFillButtonStateSpritesFromFolder(FUIForgeElementStyle& Style, FString& OutSummary)
{
	UTexture2D* SeedTex = IsValid(Style.IdleSprite)
		? Style.IdleSprite.Get()
		: (IsValid(Style.ActiveSprite) ? Style.ActiveSprite.Get() : nullptr);

	UPackage* SeedPkg = IsValid(SeedTex) ? SeedTex->GetPackage() : nullptr;
	if (!IsValid(SeedTex) || !IsValid(SeedPkg) || SeedTex->HasAnyFlags(RF_Transient) || SeedPkg == GetTransientPackage())
	{
		OutSummary = TEXT("Assign a saved Idle or Active sprite asset first so Auto-Fill can scan its folder.");
		return 0;
	}

	const FString SeedPackageName = SeedPkg->GetName();
	if (!FPackageName::IsValidLongPackageName(SeedPackageName))
	{
		OutSummary = TEXT("Could not resolve a valid package path for the assigned sprite.");
		return 0;
	}

	const FString FolderPath = FPackageName::GetLongPackagePath(SeedPackageName);
	if (FolderPath.IsEmpty()
		|| !FolderPath.StartsWith(TEXT("/"))
		|| FolderPath == TEXT("/Engine")
		|| FolderPath.StartsWith(TEXT("/Engine/Transient"))
		|| FolderPath == TEXT("/Temp")
		|| FolderPath.StartsWith(TEXT("/Temp/")))
	{
		OutSummary = TEXT("Auto-Fill skips transient and /Engine or /Temp sprite folders.");
		return 0;
	}

	int32 LastSlashIdx = INDEX_NONE;
	const FString FolderShortName = FolderPath.FindLastChar(TEXT('/'), LastSlashIdx)
		? FolderPath.Mid(LastSlashIdx + 1)
		: FolderPath;

	auto TokenizeLower = [](const FString& Name) -> TArray<FString>
	{
		TArray<FString> Tokens;
		FString Lower = Name.ToLower();
		Lower.ReplaceInline(TEXT("-"), TEXT("_"));
		Lower.ReplaceInline(TEXT(" "), TEXT("_"));
		Lower.ParseIntoArray(Tokens, TEXT("_"), true);
		return Tokens;
	};

	auto IsStateOrGroupToken = [](const FString& Tok) -> bool
	{
		return Tok == TEXT("active") || Tok == TEXT("inactive")
			|| Tok == TEXT("selected") || Tok == TEXT("unselected")
			|| Tok == TEXT("basefill") || Tok == TEXT("normal")
			|| Tok == TEXT("idle") || Tok == TEXT("default")
			|| Tok == TEXT("hover") || Tok == TEXT("hovered")
			|| Tok == TEXT("pressed") || Tok == TEXT("press") || Tok == TEXT("down")
			|| Tok == TEXT("disabled") || Tok == TEXT("disable")
			|| Tok == TEXT("locked") || Tok == TEXT("lock");
	};

	const TArray<FString> SeedTokens = TokenizeLower(SeedTex->GetName());
	TArray<FString> PrefixTokens;
	for (const FString& Tok : SeedTokens)
	{
		if (IsStateOrGroupToken(Tok))
		{
			break;
		}
		PrefixTokens.Add(Tok);
	}

	IAssetRegistry& AssetRegistry = FAssetRegistryModule::GetRegistry();
	FARFilter Filter;
	Filter.ClassPaths.Add(UTexture2D::StaticClass()->GetClassPathName());
	Filter.PackagePaths.Add(*FolderPath);
	Filter.bRecursivePaths = false;
	Filter.bRecursiveClasses = true;

	TArray<FAssetData> Assets;
	AssetRegistry.GetAssets(Filter, Assets);
	if (Assets.Num() == 0)
	{
		OutSummary = FString::Printf(TEXT("No sibling textures found in %s."), *FolderShortName);
		return 0;
	}

	struct FSlotTarget
	{
		TObjectPtr<UTexture2D>* SlotPtr = nullptr;
		bool bActiveGroup = false;
		enum class EKind : uint8 { Base, Hover, Pressed, Disabled } Kind = EKind::Base;
	};

	FSlotTarget Targets[8] = {
		{ &Style.IdleSprite,           false, FSlotTarget::EKind::Base     },
		{ &Style.HoveredSprite,        false, FSlotTarget::EKind::Hover    },
		{ &Style.PressedSprite,        false, FSlotTarget::EKind::Pressed  },
		{ &Style.DisabledSprite,       false, FSlotTarget::EKind::Disabled },
		{ &Style.ActiveSprite,         true,  FSlotTarget::EKind::Base     },
		{ &Style.ActiveHoveredSprite,  true,  FSlotTarget::EKind::Hover    },
		{ &Style.ActivePressedSprite,  true,  FSlotTarget::EKind::Pressed  },
		{ &Style.ActiveDisabledSprite, true,  FSlotTarget::EKind::Disabled }
	};

	auto ScoreCandidate = [&](const TArray<FString>& Tokens, const FSlotTarget& Target) -> int32
	{
		const bool bHasInactive = Tokens.Contains(TEXT("inactive")) || Tokens.Contains(TEXT("unselected"));
		const bool bHasActive = !bHasInactive && (Tokens.Contains(TEXT("active")) || Tokens.Contains(TEXT("selected")));
		const bool bHasBaseFill = Tokens.Contains(TEXT("basefill")) || Tokens.Contains(TEXT("normal")) || Tokens.Contains(TEXT("idle")) || Tokens.Contains(TEXT("default"));
		const bool bHasSelected = Tokens.Contains(TEXT("selected"));
		const bool bHasHover = Tokens.Contains(TEXT("hover")) || Tokens.Contains(TEXT("hovered"));
		const bool bHasPressed = Tokens.Contains(TEXT("pressed")) || Tokens.Contains(TEXT("press")) || Tokens.Contains(TEXT("down"));
		const bool bHasDisabled = Tokens.Contains(TEXT("disabled")) || Tokens.Contains(TEXT("disable")) || Tokens.Contains(TEXT("locked")) || Tokens.Contains(TEXT("lock"));

		int32 PrefixBonus = 0;
		if (PrefixTokens.Num() > 0 && Tokens.Num() >= PrefixTokens.Num())
		{
			bool bMatchesPrefix = true;
			for (int32 i = 0; i < PrefixTokens.Num(); ++i)
			{
				if (Tokens[i] != PrefixTokens[i])
				{
					bMatchesPrefix = false;
					break;
				}
			}
			if (bMatchesPrefix)
			{
				PrefixBonus = 100;
			}
		}

		if (Target.bActiveGroup)
		{
			if (!bHasActive || bHasInactive)
			{
				return 0;
			}
			switch (Target.Kind)
			{
			case FSlotTarget::EKind::Base:
				if (bHasHover || bHasPressed || bHasDisabled) { return 0; }
				if (bHasSelected) { return PrefixBonus + 40; }
				if (bHasBaseFill) { return PrefixBonus + 25; }
				return PrefixBonus + 20;
			case FSlotTarget::EKind::Hover:
				return bHasHover ? (PrefixBonus + 30) : 0;
			case FSlotTarget::EKind::Pressed:
				return bHasPressed ? (PrefixBonus + 30) : 0;
			case FSlotTarget::EKind::Disabled:
				return bHasDisabled ? (PrefixBonus + 30) : 0;
			}
		}
		else
		{
			if (bHasActive)
			{
				return 0;
			}
			switch (Target.Kind)
			{
			case FSlotTarget::EKind::Base:
				if (bHasHover || bHasPressed || bHasDisabled) { return 0; }
				if (bHasInactive && bHasBaseFill) { return PrefixBonus + 40; }
				if (bHasBaseFill) { return PrefixBonus + 30; }
				if (bHasInactive && !bHasSelected) { return PrefixBonus + 20; }
				if (bHasInactive) { return PrefixBonus + 10; }
				return 0;
			case FSlotTarget::EKind::Hover:
				if (!bHasHover) { return 0; }
				return PrefixBonus + (bHasInactive ? 30 : 15);
			case FSlotTarget::EKind::Pressed:
				if (!bHasPressed) { return 0; }
				return PrefixBonus + (bHasInactive ? 30 : 15);
			case FSlotTarget::EKind::Disabled:
				if (!bHasDisabled) { return 0; }
				return PrefixBonus + (bHasInactive ? 30 : 15);
			}
		}
		return 0;
	};

	TArray<TArray<FString>> CandidateTokens;
	CandidateTokens.Reserve(Assets.Num());
	for (const FAssetData& Data : Assets)
	{
		CandidateTokens.Add(TokenizeLower(Data.AssetName.ToString()));
	}

	int32 FilledCount = 0;
	int32 EmptySlotCount = 0;
	for (const FSlotTarget& Target : Targets)
	{
		if (IsValid(Target.SlotPtr->Get()))
		{
			continue;
		}
		EmptySlotCount++;

		int32 BestScore = 0;
		int32 BestIdx = INDEX_NONE;
		for (int32 Idx = 0; Idx < Assets.Num(); ++Idx)
		{
			const int32 Score = ScoreCandidate(CandidateTokens[Idx], Target);
			if (Score > BestScore)
			{
				BestScore = Score;
				BestIdx = Idx;
			}
		}

		if (BestIdx != INDEX_NONE)
		{
			UTexture2D* LoadedTex = Cast<UTexture2D>(Assets[BestIdx].GetAsset());
			if (IsValid(LoadedTex))
			{
				*Target.SlotPtr = LoadedTex;
				FilledCount++;
			}
		}
	}

	if (EmptySlotCount == 0)
	{
		OutSummary = FString::Printf(TEXT("All 8 button state slots are already assigned (%s)."), *FolderShortName);
	}
	else if (FilledCount == 0)
	{
		OutSummary = FString::Printf(TEXT("No matching missing state sprites found in %s."), *FolderShortName);
	}
	else
	{
		OutSummary = FString::Printf(TEXT("Auto-filled %d state sprite%s from %s"), FilledCount, FilledCount == 1 ? TEXT("") : TEXT("s"), *FolderShortName);
	}
	return FilledCount;
}

bool FUIForgePresetCatalog::IsWindowsReservedName(const FString& Segment)
{
	FString Base = Segment.TrimStartAndEnd();
	int32 DotIdx = INDEX_NONE;
	if (Base.FindChar(TEXT('.'), DotIdx))
	{
		Base = Base.Left(DotIdx);
	}
	Base.ToUpperInline();
	if (Base == TEXT("CON") || Base == TEXT("PRN") || Base == TEXT("AUX") || Base == TEXT("NUL") || Base == TEXT("CLOCK$"))
	{
		return true;
	}
	if (Base.Len() == 4 && Base[3] >= TEXT('0') && Base[3] <= TEXT('9'))
	{
		if (Base.StartsWith(TEXT("COM")) || Base.StartsWith(TEXT("LPT")))
		{
			return true;
		}
	}
	return false;
}

FString FUIForgePresetCatalog::SanitizeSafePackageName(const FString& RawName, const FString& Fallback)
{
	FString Cleaned;
	Cleaned.Reserve(RawName.Len());
	for (const TCHAR Ch : RawName)
	{
		if (FChar::IsAlnum(Ch) || Ch == TEXT('_'))
		{
			Cleaned.AppendChar(Ch);
		}
		else if (Ch == TEXT(' ') || Ch == TEXT('-'))
		{
			Cleaned.AppendChar(TEXT('_'));
		}
	}
	while (Cleaned.Contains(TEXT("__")))
	{
		Cleaned.ReplaceInline(TEXT("__"), TEXT("_"));
	}
	while (Cleaned.StartsWith(TEXT("_")))
	{
		Cleaned.RightChopInline(1);
	}
	while (Cleaned.EndsWith(TEXT("_")))
	{
		Cleaned.LeftChopInline(1);
	}
	if (Cleaned.Len() > 64)
	{
		Cleaned.LeftInline(64);
		while (Cleaned.EndsWith(TEXT("_")))
		{
			Cleaned.LeftChopInline(1);
		}
	}
	if (Cleaned.IsEmpty())
	{
		Cleaned = Fallback;
	}
	if (!Cleaned.IsEmpty() && (FChar::IsDigit(Cleaned[0]) || IsWindowsReservedName(Cleaned)))
	{
		Cleaned = TEXT("UIF_") + Cleaned;
	}
	if (Cleaned.Len() > 64)
	{
		Cleaned.LeftInline(64);
		while (Cleaned.EndsWith(TEXT("_")))
		{
			Cleaned.LeftChopInline(1);
		}
	}
	return Cleaned;
}

bool FUIForgePresetCatalog::IsSafeUserPackageFolder(const FString& RawFolder, FString& OutNormalizedFolder)
{
	FString Folder = RawFolder.TrimStartAndEnd();
	for (const TCHAR Ch : Folder)
	{
		if (Ch < 0x20 || Ch == 0x7F)
		{
			return false;
		}
	}
	Folder.ReplaceInline(TEXT("\\"), TEXT("/"));
	while (Folder.EndsWith(TEXT("/")))
	{
		Folder.LeftChopInline(1);
	}
	if (Folder.IsEmpty())
	{
		OutNormalizedFolder = TEXT("/Game/UIForgeThemes");
		return true;
	}
	if (Folder.Contains(TEXT("..")) || Folder.Contains(TEXT("//")) || Folder.Contains(TEXT(":")))
	{
		return false;
	}
	if (!Folder.StartsWith(TEXT("/")))
	{
		Folder = TEXT("/") + Folder;
	}
	if (!Folder.StartsWith(TEXT("/Game/")) && Folder != TEXT("/Game"))
	{
		return false;
	}
	TArray<FString> Segments;
	Folder.ParseIntoArray(Segments, TEXT("/"), true);
	for (const FString& Seg : Segments)
	{
		if (IsWindowsReservedName(Seg))
		{
			return false;
		}
	}
	if (!FPackageName::IsValidLongPackageName(Folder + TEXT("/TempAssetCheck")))
	{
		return false;
	}
	OutNormalizedFolder = Folder;
	return true;
}

FString FUIForgePresetCatalog::GenreToString(EUIForgeGenrePack Genre)
{
	switch (Genre)
	{
	case EUIForgeGenrePack::ActionRPG:     return TEXT("ACTION RPG");
	case EUIForgeGenrePack::ArcadeBrawler: return TEXT("ARCADE BRAWLER");
	case EUIForgeGenrePack::CozyInventory: return TEXT("COZY INVENTORY");
	case EUIForgeGenrePack::SciFiHUD:      return TEXT("SCI-FI HUD");
	case EUIForgeGenrePack::General:
	default:                               return TEXT("GENERAL");
	}
}

FString FUIForgePresetCatalog::GenrePackToEnumString(EUIForgeGenrePack Genre)
{
	switch (Genre)
	{
	case EUIForgeGenrePack::ActionRPG:     return TEXT("ActionRPG");
	case EUIForgeGenrePack::ArcadeBrawler: return TEXT("ArcadeBrawler");
	case EUIForgeGenrePack::CozyInventory: return TEXT("CozyInventory");
	case EUIForgeGenrePack::SciFiHUD:      return TEXT("SciFiHUD");
	case EUIForgeGenrePack::General:
	default:                               return TEXT("General");
	}
}

bool FUIForgePresetCatalog::StringToGenrePack(const FString& InStr, EUIForgeGenrePack& OutGenre)
{
	const FString Trimmed = InStr.TrimStartAndEnd();
	if (Trimmed.IsEmpty())
	{
		return false;
	}
	if (const UEnum* EnumPtr = StaticEnum<EUIForgeGenrePack>())
	{
		const int64 FoundVal = EnumPtr->GetValueByNameString(Trimmed, EGetByNameFlags::None);
		if (FoundVal != INDEX_NONE)
		{
			OutGenre = static_cast<EUIForgeGenrePack>(FoundVal);
			return true;
		}
	}
	const FString Norm = Trimmed.ToUpper().Replace(TEXT("-"), TEXT(" ")).Replace(TEXT("_"), TEXT(" "));
	FString Collapsed;
	for (const TCHAR Ch : Norm)
	{
		if (Ch != TEXT(' '))
		{
			Collapsed.AppendChar(Ch);
		}
	}
	if (Collapsed == TEXT("GENERAL"))                               { OutGenre = EUIForgeGenrePack::General; return true; }
	if (Collapsed == TEXT("ACTIONRPG"))                             { OutGenre = EUIForgeGenrePack::ActionRPG; return true; }
	if (Collapsed == TEXT("ARCADEBRAWLER"))                         { OutGenre = EUIForgeGenrePack::ArcadeBrawler; return true; }
	if (Collapsed == TEXT("COZYINVENTORY"))                         { OutGenre = EUIForgeGenrePack::CozyInventory; return true; }
	if (Collapsed == TEXT("SCIFIHUD"))                              { OutGenre = EUIForgeGenrePack::SciFiHUD; return true; }
	return false;
}

FString FUIForgePresetCatalog::FXLayerTypeToString(EUIForgeFXLayerType Type)
{
	switch (Type)
	{
	case EUIForgeFXLayerType::MaterialOverlay: return TEXT("MaterialOverlay");
	case EUIForgeFXLayerType::SpriteGlow:      return TEXT("SpriteGlow");
	case EUIForgeFXLayerType::SheenSweep:      return TEXT("SheenSweep");
	case EUIForgeFXLayerType::WaveDistort:     return TEXT("WaveDistort");
	case EUIForgeFXLayerType::PulseScale:      return TEXT("PulseScale");
	case EUIForgeFXLayerType::ShakeJitter:     return TEXT("ShakeJitter");
	case EUIForgeFXLayerType::BorderOrbit:     return TEXT("BorderOrbit");
	case EUIForgeFXLayerType::Heartbeat:       return TEXT("Heartbeat");
	case EUIForgeFXLayerType::BouncePop:       return TEXT("BouncePop");
	case EUIForgeFXLayerType::FloatBob:        return TEXT("FloatBob");
	case EUIForgeFXLayerType::SwayTilt:        return TEXT("SwayTilt");
	case EUIForgeFXLayerType::WiggleAttn:      return TEXT("WiggleAttn");
	case EUIForgeFXLayerType::ImpactPunch:     return TEXT("ImpactPunch");
	case EUIForgeFXLayerType::OpacityPulse:    return TEXT("OpacityPulse");
	case EUIForgeFXLayerType::DriftOrbit:      return TEXT("DriftOrbit");
	case EUIForgeFXLayerType::CustomMotion:    return TEXT("CustomMotion");
	default:                                   break;
	}
	if (const UEnum* EnumPtr = StaticEnum<EUIForgeFXLayerType>())
	{
		return EnumPtr->GetNameStringByValue(static_cast<int64>(Type));
	}
	return TEXT("MaterialOverlay");
}

bool FUIForgePresetCatalog::StringToFXLayerType(const FString& InStr, EUIForgeFXLayerType& OutType)
{
	if (const UEnum* EnumPtr = StaticEnum<EUIForgeFXLayerType>())
	{
		const int64 Val = EnumPtr->GetValueByNameString(InStr, EGetByNameFlags::None);
		if (Val != INDEX_NONE)
		{
			OutType = static_cast<EUIForgeFXLayerType>(Val);
			return true;
		}
	}
	if (InStr.Equals(TEXT("MaterialOverlay"), ESearchCase::IgnoreCase)) { OutType = EUIForgeFXLayerType::MaterialOverlay; return true; }
	if (InStr.Equals(TEXT("SpriteGlow"), ESearchCase::IgnoreCase))      { OutType = EUIForgeFXLayerType::SpriteGlow;      return true; }
	if (InStr.Equals(TEXT("SheenSweep"), ESearchCase::IgnoreCase))      { OutType = EUIForgeFXLayerType::SheenSweep;      return true; }
	if (InStr.Equals(TEXT("WaveDistort"), ESearchCase::IgnoreCase))     { OutType = EUIForgeFXLayerType::WaveDistort;     return true; }
	if (InStr.Equals(TEXT("PulseScale"), ESearchCase::IgnoreCase))      { OutType = EUIForgeFXLayerType::PulseScale;      return true; }
	if (InStr.Equals(TEXT("ShakeJitter"), ESearchCase::IgnoreCase))     { OutType = EUIForgeFXLayerType::ShakeJitter;     return true; }
	if (InStr.Equals(TEXT("BorderOrbit"), ESearchCase::IgnoreCase))     { OutType = EUIForgeFXLayerType::BorderOrbit;     return true; }
	if (InStr.Equals(TEXT("Heartbeat"), ESearchCase::IgnoreCase))       { OutType = EUIForgeFXLayerType::Heartbeat;       return true; }
	if (InStr.Equals(TEXT("BouncePop"), ESearchCase::IgnoreCase))       { OutType = EUIForgeFXLayerType::BouncePop;       return true; }
	if (InStr.Equals(TEXT("FloatBob"), ESearchCase::IgnoreCase))        { OutType = EUIForgeFXLayerType::FloatBob;        return true; }
	if (InStr.Equals(TEXT("SwayTilt"), ESearchCase::IgnoreCase))        { OutType = EUIForgeFXLayerType::SwayTilt;        return true; }
	if (InStr.Equals(TEXT("WiggleAttn"), ESearchCase::IgnoreCase))      { OutType = EUIForgeFXLayerType::WiggleAttn;      return true; }
	if (InStr.Equals(TEXT("ImpactPunch"), ESearchCase::IgnoreCase))     { OutType = EUIForgeFXLayerType::ImpactPunch;     return true; }
	if (InStr.Equals(TEXT("OpacityPulse"), ESearchCase::IgnoreCase))    { OutType = EUIForgeFXLayerType::OpacityPulse;    return true; }
	if (InStr.Equals(TEXT("DriftOrbit"), ESearchCase::IgnoreCase))      { OutType = EUIForgeFXLayerType::DriftOrbit;      return true; }
	if (InStr.Equals(TEXT("CustomMotion"), ESearchCase::IgnoreCase))    { OutType = EUIForgeFXLayerType::CustomMotion;    return true; }
	return false;
}

FString FUIForgePresetCatalog::FXBlendModeToString(EUIForgeFXBlendMode Mode)
{
	if (const UEnum* EnumPtr = StaticEnum<EUIForgeFXBlendMode>())
	{
		return EnumPtr->GetNameStringByValue(static_cast<int64>(Mode));
	}
	return TEXT("Additive");
}

bool FUIForgePresetCatalog::StringToFXBlendMode(const FString& InStr, EUIForgeFXBlendMode& OutMode)
{
	if (const UEnum* EnumPtr = StaticEnum<EUIForgeFXBlendMode>())
	{
		const int64 Val = EnumPtr->GetValueByNameString(InStr, EGetByNameFlags::None);
		if (Val != INDEX_NONE)
		{
			OutMode = static_cast<EUIForgeFXBlendMode>(Val);
			return true;
		}
	}
	return false;
}

FString FUIForgePresetCatalog::ColorblindModeToString(EUIForgeColorblindMode Mode)
{
	switch (Mode)
	{
	case EUIForgeColorblindMode::Deuteranopia: return TEXT("Deuteranopia");
	case EUIForgeColorblindMode::Protanopia:   return TEXT("Protanopia");
	case EUIForgeColorblindMode::Tritanopia:   return TEXT("Tritanopia");
	case EUIForgeColorblindMode::Normal:
	default:                                   return TEXT("Normal");
	}
}

bool FUIForgePresetCatalog::StringToColorblindMode(const FString& InStr, EUIForgeColorblindMode& OutMode)
{
	if (InStr.Equals(TEXT("Deuteranopia"), ESearchCase::IgnoreCase)) { OutMode = EUIForgeColorblindMode::Deuteranopia; return true; }
	if (InStr.Equals(TEXT("Protanopia"), ESearchCase::IgnoreCase))   { OutMode = EUIForgeColorblindMode::Protanopia; return true; }
	if (InStr.Equals(TEXT("Tritanopia"), ESearchCase::IgnoreCase))   { OutMode = EUIForgeColorblindMode::Tritanopia; return true; }
	if (InStr.Equals(TEXT("Normal"), ESearchCase::IgnoreCase))       { OutMode = EUIForgeColorblindMode::Normal; return true; }
	return false;
}

FLinearColor FUIForgePresetCatalog::SimulateColorblind(const FLinearColor& InColor, EUIForgeColorblindMode Mode)
{
	return UUIForgeController::SimulateColorblind(InColor, Mode);
}

void FUIForgePresetCatalog::DiscoverMaterialsByScope(EUIForgeAssetScope Scope, TArray<FString>& OutObjectPaths, int32 MaxCount)
{
	OutObjectPaths.Reset();
	const int32 SafeMax = FMath::Clamp(MaxCount, 1, 2048);
	IAssetRegistry& AssetRegistry = FAssetRegistryModule::GetRegistry();

	FARFilter Filter;
	Filter.ClassPaths.Add(UMaterialInterface::StaticClass()->GetClassPathName());
	Filter.bRecursiveClasses = true;
	Filter.bRecursivePaths = true;
	if (Scope == EUIForgeAssetScope::Plugin || Scope == EUIForgeAssetScope::All)
	{
		Filter.PackagePaths.Add(TEXT("/UIForgeStudio/Materials"));
	}
	if (Scope == EUIForgeAssetScope::Project || Scope == EUIForgeAssetScope::All)
	{
		Filter.PackagePaths.Add(TEXT("/Game"));
	}

	TArray<FAssetData> Assets;
	AssetRegistry.GetAssets(Filter, Assets);
	Assets.Sort([](const FAssetData& A, const FAssetData& B)
	{
		return A.AssetName.LexicalLess(B.AssetName);
	});

	int32 FallbackLoadsRemaining = 64;
	for (const FAssetData& Data : Assets)
	{
		if (OutObjectPaths.Num() >= SafeMax)
		{
			break;
		}
		const FString Pkg = Data.PackageName.ToString();
		if (Pkg.Contains(TEXT("/Functions/")) || Pkg.Contains(TEXT("/Engine/")))
		{
			continue;
		}

		// Fast path: check AssetRegistry MaterialDomain tag before touching disk/loading.
		bool bAccepted = false;
		FString DomainTag;
		if (Data.GetTagValue(FName(TEXT("MaterialDomain")), DomainTag))
		{
			bAccepted = DomainTag.Contains(TEXT("MD_UI")) || DomainTag.Equals(TEXT("UI"), ESearchCase::IgnoreCase);
		}
		else if (Pkg.StartsWith(TEXT("/UIForgeStudio/Materials")))
		{
			// Plugin materials are curated UI shaders; include without stalling.
			bAccepted = true;
		}
		else if (FallbackLoadsRemaining > 0)
		{
			if (IsEngineExitRequested() || IsGarbageCollecting())
			{
				break;
			}
			// Fallback for untagged /Game/ MaterialInstances: cap synchronous loads to stay responsive.
			FallbackLoadsRemaining--;
			if (UMaterialInterface* Mat = Cast<UMaterialInterface>(Data.GetAsset()))
			{
				bAccepted = UUIForgeThemeDataAsset::IsValidUIMaterial(Mat);
			}
		}

		if (bAccepted)
		{
			OutObjectPaths.Add(Data.GetObjectPathString());
		}
	}
}

void FUIForgePresetCatalog::DiscoverTexturesByScope(EUIForgeAssetScope Scope, TArray<FString>& OutObjectPaths, int32 MaxCount)
{
	OutObjectPaths.Reset();
	const int32 SafeMax = FMath::Clamp(MaxCount, 1, 2048);
	IAssetRegistry& AssetRegistry = FAssetRegistryModule::GetRegistry();

	FARFilter Filter;
	Filter.ClassPaths.Add(UTexture2D::StaticClass()->GetClassPathName());
	Filter.bRecursiveClasses = true;
	Filter.bRecursivePaths = true;
	if (Scope == EUIForgeAssetScope::Plugin || Scope == EUIForgeAssetScope::All)
	{
		Filter.PackagePaths.Add(TEXT("/UIForgeStudio/Textures"));
	}
	if (Scope == EUIForgeAssetScope::Project || Scope == EUIForgeAssetScope::All)
	{
		Filter.PackagePaths.Add(TEXT("/Game"));
	}

	TArray<FAssetData> Assets;
	AssetRegistry.GetAssets(Filter, Assets);
	Assets.Sort([](const FAssetData& A, const FAssetData& B)
	{
		return A.AssetName.LexicalLess(B.AssetName);
	});

	for (const FAssetData& Data : Assets)
	{
		if (OutObjectPaths.Num() >= SafeMax)
		{
			break;
		}
		const FString Pkg = Data.PackageName.ToString();
		if (Pkg.Contains(TEXT("/Engine/")))
		{
			continue;
		}
		OutObjectPaths.Add(Data.GetObjectPathString());
	}
}

void FUIForgePresetCatalog::DiscoverPluginMaterials(TArray<FString>& OutObjectPaths)
{
	DiscoverMaterialsByScope(EUIForgeAssetScope::Plugin, OutObjectPaths, 1024);
}

void FUIForgePresetCatalog::DiscoverPluginTextures(TArray<FString>& OutObjectPaths)
{
	DiscoverTexturesByScope(EUIForgeAssetScope::Plugin, OutObjectPaths, 1024);
}
