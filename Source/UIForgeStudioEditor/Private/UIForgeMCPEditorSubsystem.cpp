// Open-source under the MIT License. See LICENSE.

#include "UIForgeMCPEditorSubsystem.h"
#include "AssetRegistry/ARFilter.h"
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/CheckBox.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/PanelWidget.h"
#include "Components/ProgressBar.h"
#include "Components/SafeZone.h"
#include "Components/SafeZoneSlot.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/TextWidgetTypes.h"
#include "Components/VerticalBox.h"
#include "Components/Widget.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "HAL/PlatformTime.h"
#include "HttpPath.h"
#include "HttpServerModule.h"
#include "HttpServerRequest.h"
#include "HttpServerResponse.h"
#include "IHttpRouter.h"
#include "IPAddress.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Runtime/Launch/Resources/Version.h"
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 8
#include "Materials/MaterialParameters.h"
#else
#include "MaterialTypes.h"
#endif
#include "Materials/MaterialInterface.h"
#include "Misc/Char.h"
#include "Misc/DateTime.h"
#include "Misc/PackageName.h"
#include "ScopedTransaction.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Sound/SoundBase.h"
#include "Styling/SlateColor.h"
#include "UIForgeEditorSettings.h"
#include "UIForgeStudioEditorModule.h"
#include "UIForgeStudioHelpers.h"
#include "UIForgeThemeDataAsset.h"
#include "UIForgeWidgetTreeHelper.h"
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

	bool IsValidGroupName(const FString& GroupStr)
	{
		if (GroupStr.IsEmpty() || GroupStr.Len() > 128)
		{
			return false;
		}
		if (GroupStr.Contains(TEXT("..")) || GroupStr.Contains(TEXT("/")) || GroupStr.Contains(TEXT("\\"))
			|| GroupStr.Contains(TEXT("\"")) || GroupStr.Contains(TEXT("'")))
		{
			return false;
		}

		for (const TCHAR Ch : GroupStr)
		{
			if (Ch < 0x20 || Ch == 0x7F || Ch >= 0x80)
			{
				return false;
			}
			const bool bAllowed = FChar::IsAlnum(Ch) || Ch == TEXT('_') || Ch == TEXT('-')
				|| Ch == TEXT(' ') || Ch == TEXT('.') || Ch == TEXT('&');
			if (!bAllowed)
			{
				return false;
			}
		}

		return !FName(*GroupStr).IsNone();
	}

	bool TryGetFiniteNumberStrict(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, float MinVal, float MaxVal, bool& bOutPresent, float& OutVal, FString& OutError)
	{
		bOutPresent = false;
		if (!Obj.IsValid() || !Obj->HasField(Key))
		{
			return true;
		}
		double Raw = 0.0;
		if (!Obj->TryGetNumberField(Key, Raw))
		{
			OutError = FString::Printf(TEXT("Field '%s' must be a number."), Key);
			return false;
		}
		const float FVal = static_cast<float>(Raw);
		if (!FMath::IsFinite(FVal) || FVal < MinVal || FVal > MaxVal)
		{
			OutError = FString::Printf(TEXT("Field '%s' value %.4f is out of range [%.2f, %.2f]."), Key, FVal, MinVal, MaxVal);
			return false;
		}
		bOutPresent = true;
		OutVal = FVal;
		return true;
	}

	bool JsonToVector2DStrict(const TSharedPtr<FJsonValue>& Val, FVector2D& OutVec, float MinVal, float MaxVal, const TCHAR* FieldName, FString& OutError)
	{
		if (!Val.IsValid())
		{
			OutError = FString::Printf(TEXT("Invalid '%s'; expected number, {x,y}, or [x,y]."), FieldName);
			return false;
		}
		auto CheckRange = [MinVal, MaxVal, FieldName, &OutError](double RawX, double RawY, FVector2D& Dst) -> bool
		{
			const float FX = static_cast<float>(RawX);
			const float FY = static_cast<float>(RawY);
			if (!FMath::IsFinite(FX) || !FMath::IsFinite(FY) || FX < MinVal || FX > MaxVal || FY < MinVal || FY > MaxVal)
			{
				OutError = FString::Printf(TEXT("Field '%s' value (%.3f, %.3f) is out of range [%.2f, %.2f]."), FieldName, FX, FY, MinVal, MaxVal);
				return false;
			}
			Dst = FVector2D(FX, FY);
			return true;
		};
		if (Val->Type == EJson::Number)
		{
			const double U = Val->AsNumber();
			return CheckRange(U, U, OutVec);
		}
		if (Val->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject>& Obj = Val->AsObject();
			double X = OutVec.X;
			double Y = OutVec.Y;
			if (Obj->HasField(TEXT("x")) && !Obj->TryGetNumberField(TEXT("x"), X))
			{
				OutError = FString::Printf(TEXT("Field '%s.x' must be a number."), FieldName);
				return false;
			}
			if (Obj->HasField(TEXT("y")) && !Obj->TryGetNumberField(TEXT("y"), Y))
			{
				OutError = FString::Printf(TEXT("Field '%s.y' must be a number."), FieldName);
				return false;
			}
			return CheckRange(X, Y, OutVec);
		}
		if (Val->Type == EJson::Array)
		{
			const TArray<TSharedPtr<FJsonValue>>& Arr = Val->AsArray();
			if (Arr.Num() >= 2 && Arr[0].IsValid() && Arr[1].IsValid())
			{
				double X = OutVec.X, Y = OutVec.Y;
				if (!Arr[0]->TryGetNumber(X) || !Arr[1]->TryGetNumber(Y))
				{
					OutError = FString::Printf(TEXT("Field '%s' array elements must be numbers."), FieldName);
					return false;
				}
				return CheckRange(X, Y, OutVec);
			}
		}
		OutError = FString::Printf(TEXT("Invalid '%s'; expected number, {x,y}, or [x,y]."), FieldName);
		return false;
	}

	bool JsonToMarginStrict(const TSharedPtr<FJsonValue>& Val, FMargin& OutMargin, float MinVal, float MaxVal, const TCHAR* FieldName, FString& OutError)
	{
		if (!Val.IsValid())
		{
			OutError = FString::Printf(TEXT("Invalid '%s'; expected number, [h,v], [l,t,r,b], or {left,top,right,bottom}."), FieldName);
			return false;
		}
		auto CheckSide = [MinVal, MaxVal, FieldName, &OutError](double Raw, float& Dst) -> bool
		{
			const float FV = static_cast<float>(Raw);
			if (!FMath::IsFinite(FV) || FV < MinVal || FV > MaxVal)
			{
				OutError = FString::Printf(TEXT("Field '%s' side value %.4f is out of range [%.2f, %.2f]."), FieldName, FV, MinVal, MaxVal);
				return false;
			}
			Dst = FV;
			return true;
		};
		float L = OutMargin.Left, T = OutMargin.Top, R = OutMargin.Right, B = OutMargin.Bottom;
		if (Val->Type == EJson::Number)
		{
			if (!CheckSide(Val->AsNumber(), L)) { return false; }
			OutMargin = FMargin(L);
			return true;
		}
		if (Val->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject>& Obj = Val->AsObject();
			double DL = L, DT = T, DR = R, DB = B;
			if (Obj->HasField(TEXT("left")) && !Obj->TryGetNumberField(TEXT("left"), DL)) { OutError = FString::Printf(TEXT("Field '%s.left' must be a number."), FieldName); return false; }
			if (Obj->HasField(TEXT("top")) && !Obj->TryGetNumberField(TEXT("top"), DT)) { OutError = FString::Printf(TEXT("Field '%s.top' must be a number."), FieldName); return false; }
			if (Obj->HasField(TEXT("right")) && !Obj->TryGetNumberField(TEXT("right"), DR)) { OutError = FString::Printf(TEXT("Field '%s.right' must be a number."), FieldName); return false; }
			if (Obj->HasField(TEXT("bottom")) && !Obj->TryGetNumberField(TEXT("bottom"), DB)) { OutError = FString::Printf(TEXT("Field '%s.bottom' must be a number."), FieldName); return false; }
			if (!CheckSide(DL, L) || !CheckSide(DT, T) || !CheckSide(DR, R) || !CheckSide(DB, B)) { return false; }
			OutMargin = FMargin(L, T, R, B);
			return true;
		}
		if (Val->Type == EJson::Array)
		{
			const TArray<TSharedPtr<FJsonValue>>& Arr = Val->AsArray();
			if (Arr.Num() == 2 && Arr[0].IsValid() && Arr[1].IsValid())
			{
				double DH = L, DV = T;
				if (!Arr[0]->TryGetNumber(DH) || !Arr[1]->TryGetNumber(DV)) { OutError = FString::Printf(TEXT("Field '%s' array elements must be numbers."), FieldName); return false; }
				if (!CheckSide(DH, L) || !CheckSide(DV, T)) { return false; }
				OutMargin = FMargin(L, T);
				return true;
			}
			if (Arr.Num() >= 4 && Arr[0].IsValid() && Arr[1].IsValid() && Arr[2].IsValid() && Arr[3].IsValid())
			{
				double DL = L, DT = T, DR = R, DB = B;
				if (!Arr[0]->TryGetNumber(DL) || !Arr[1]->TryGetNumber(DT) || !Arr[2]->TryGetNumber(DR) || !Arr[3]->TryGetNumber(DB))
				{
					OutError = FString::Printf(TEXT("Field '%s' array elements must be numbers."), FieldName);
					return false;
				}
				if (!CheckSide(DL, L) || !CheckSide(DT, T) || !CheckSide(DR, R) || !CheckSide(DB, B)) { return false; }
				OutMargin = FMargin(L, T, R, B);
				return true;
			}
		}
		OutError = FString::Printf(TEXT("Invalid '%s'; expected number, [h,v], [l,t,r,b], or {left,top,right,bottom}."), FieldName);
		return false;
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
		if (Val->Type == EJson::Number)
		{
			const float Uniform = SanitizeFiniteClamp(Val->AsNumber(), OutVec.X, MinVal, MaxVal);
			OutVec = FVector2D(Uniform, Uniform);
			return true;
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

	bool JsonToColorStrict(const TSharedPtr<FJsonValue>& Val, const TCHAR* FieldName, FLinearColor& OutColor, FString& OutError)
	{
		if (!Val.IsValid())
		{
			OutError = FString::Printf(TEXT("Field '%s' is missing or null."), FieldName);
			return false;
		}
		auto ValidateChannel = [FieldName, &OutError](const TSharedPtr<FJsonValue>& CVal, const TCHAR* ChName, float MinVal, float MaxVal, double& OutNum) -> bool
		{
			if (!CVal.IsValid() || CVal->Type != EJson::Number || !CVal->TryGetNumber(OutNum) || !FMath::IsFinite(OutNum))
			{
				OutError = FString::Printf(TEXT("Field '%s.%s' must be a finite number."), FieldName, ChName);
				return false;
			}
			if (OutNum < MinVal || OutNum > MaxVal)
			{
				OutError = FString::Printf(TEXT("Field '%s.%s' value %.3f is out of range [%.2f, %.2f]."), FieldName, ChName, OutNum, MinVal, MaxVal);
				return false;
			}
			return true;
		};
		if (Val->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject>& Obj = Val->AsObject();
			double R = 0.0, G = 0.0, B = 0.0, A = 1.0;
			if (!ValidateChannel(Obj->TryGetField(TEXT("r")), TEXT("r"), 0.0f, 10.0f, R)
				|| !ValidateChannel(Obj->TryGetField(TEXT("g")), TEXT("g"), 0.0f, 10.0f, G)
				|| !ValidateChannel(Obj->TryGetField(TEXT("b")), TEXT("b"), 0.0f, 10.0f, B))
			{
				return false;
			}
			if (Obj->HasField(TEXT("a")) && !ValidateChannel(Obj->TryGetField(TEXT("a")), TEXT("a"), 0.0f, 1.0f, A))
			{
				return false;
			}
			OutColor = FLinearColor(static_cast<float>(R), static_cast<float>(G), static_cast<float>(B), static_cast<float>(A));
			return true;
		}
		if (Val->Type == EJson::Array)
		{
			const TArray<TSharedPtr<FJsonValue>>& Arr = Val->AsArray();
			if (Arr.Num() != 3 && Arr.Num() != 4)
			{
				OutError = FString::Printf(TEXT("Field '%s' array must have 3 or 4 numeric elements."), FieldName);
				return false;
			}
			double R = 0.0, G = 0.0, B = 0.0, A = 1.0;
			if (!ValidateChannel(Arr[0], TEXT("r"), 0.0f, 10.0f, R)
				|| !ValidateChannel(Arr[1], TEXT("g"), 0.0f, 10.0f, G)
				|| !ValidateChannel(Arr[2], TEXT("b"), 0.0f, 10.0f, B))
			{
				return false;
			}
			if (Arr.Num() == 4 && !ValidateChannel(Arr[3], TEXT("a"), 0.0f, 1.0f, A))
			{
				return false;
			}
			OutColor = FLinearColor(static_cast<float>(R), static_cast<float>(G), static_cast<float>(B), static_cast<float>(A));
			return true;
		}
		OutError = FString::Printf(TEXT("Invalid '%s'; expected {r,g,b(,a)} or [r,g,b(,a)]."), FieldName);
		return false;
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
		return FUIForgePresetCatalog::StringToGenrePack(InStr, OutGenre);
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
		Obj->SetNumberField(TEXT("corner_radius"), Preset.CornerRadius);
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
		Obj->SetBoolField(TEXT("bIsOverlayEffect"), Layer.bIsOverlayEffect);
		Obj->SetObjectField(TEXT("OverlayPadding"), Vector2DToJson(Layer.OverlayPadding));
		Obj->SetNumberField(TEXT("OverlayScale"), Layer.OverlayScale);
		Obj->SetNumberField(TEXT("OverlayFeather"), Layer.OverlayFeather);
		Obj->SetNumberField(TEXT("OverlayCornerRadius"), Layer.OverlayCornerRadius);
		Obj->SetObjectField(TEXT("OverlayColor"), ColorToJson(Layer.OverlayColor));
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
		Obj->SetBoolField(TEXT("bClickThrough"), Style.bClickThrough);
		Obj->SetStringField(TEXT("FollowButtonElement"), Style.FollowButtonElement.IsNone() ? FString() : Style.FollowButtonElement.ToString());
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
		Obj->SetStringField(TEXT("FontObject"), AssetPathOrEmpty(Style.FontObject));
		Obj->SetStringField(TEXT("TypefaceName"), Style.TypefaceName.IsNone() ? FString() : Style.TypefaceName.ToString());
		Obj->SetStringField(TEXT("FontMaterial"), AssetPathOrEmpty(Style.FontMaterial));
		Obj->SetBoolField(TEXT("bOverrideTextShadow"), Style.bOverrideTextShadow);
		Obj->SetObjectField(TEXT("ShadowOffset"), Vector2DToJson(Style.ShadowOffset));
		Obj->SetObjectField(TEXT("ShadowColor"), ColorToJson(Style.ShadowColor));
		Obj->SetBoolField(TEXT("bOverrideJustification"), Style.bOverrideJustification);
		Obj->SetStringField(TEXT("TextJustification"), TextJustifyToString(Style.TextJustification));
		Obj->SetBoolField(TEXT("bOverrideAutoWrapText"), Style.bOverrideAutoWrapText);
		Obj->SetBoolField(TEXT("bAutoWrapText"), Style.bAutoWrapText);
		Obj->SetBoolField(TEXT("bAutoShrinkText"), Style.bAutoShrinkText);
		Obj->SetBoolField(TEXT("bEnableSliderActiveFill"), Style.bEnableSliderActiveFill);
		Obj->SetObjectField(TEXT("SliderFillColor"), ColorToJson(Style.SliderFillColor));
		Obj->SetStringField(TEXT("LinkedValueTextElement"), Style.LinkedValueTextElement.IsNone() ? FString() : Style.LinkedValueTextElement.ToString());
		Obj->SetStringField(TEXT("SliderValueFormat"), Style.SliderValueFormat);
		Obj->SetNumberField(TEXT("SliderFillHeight"), Style.SliderFillHeight);
		Obj->SetNumberField(TEXT("SliderFillInset"), Style.SliderFillInset);
		Obj->SetNumberField(TEXT("SliderFillOffsetY"), Style.SliderFillOffsetY);
		Obj->SetNumberField(TEXT("SliderFillCornerRadius"), Style.SliderFillCornerRadius);
		Obj->SetNumberField(TEXT("SliderThumbScale"), Style.SliderThumbScale);
		Obj->SetNumberField(TEXT("SliderTravelStart"), Style.SliderTravelStart);
		Obj->SetNumberField(TEXT("SliderTravelEnd"), Style.SliderTravelEnd);
		Obj->SetObjectField(TEXT("InputTextPadding"), Vector2DToJson(Style.InputTextPadding));

		// Nested blocks: nine_slice_px, material_fx, audio, accessibility
		TSharedPtr<FJsonObject> NineSlicePxObj = MakeShared<FJsonObject>();
		NineSlicePxObj->SetBoolField(TEXT("enabled"), Style.bUsePixelSliceMargin);
		NineSlicePxObj->SetNumberField(TEXT("left_px"), Style.SliceMarginPx.Left);
		NineSlicePxObj->SetNumberField(TEXT("top_px"), Style.SliceMarginPx.Top);
		NineSlicePxObj->SetNumberField(TEXT("right_px"), Style.SliceMarginPx.Right);
		NineSlicePxObj->SetNumberField(TEXT("bottom_px"), Style.SliceMarginPx.Bottom);
		NineSlicePxObj->SetNumberField(TEXT("border_scale"), Style.NineSliceBorderScale);
		Obj->SetObjectField(TEXT("nine_slice_px"), NineSlicePxObj);
		Obj->SetNumberField(TEXT("NineSliceBorderScale"), Style.NineSliceBorderScale);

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
		AccessObj->SetBoolField(TEXT("bOverrideAutoWrapText"), Style.bOverrideAutoWrapText);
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
		bool bEnableUIAudio = true;
		float UIAudioVolume = 0.85f;
		float UIAudioPitchJitter = 0.04f;
		TObjectPtr<USoundBase> ScreenMusic = nullptr;
		bool bLoopScreenMusic = true;
		float ScreenMusicVolume = 0.45f;
		float ScreenMusicFadeSec = 0.35f;
		TObjectPtr<USoundBase> ScreenOpenSound = nullptr;
		TObjectPtr<USoundBase> ScreenCloseSound = nullptr;
		TObjectPtr<USoundBase> DefaultHoverSound = nullptr;
		TObjectPtr<USoundBase> DefaultClickSound = nullptr;
		TObjectPtr<USoundBase> DefaultToggleSound = nullptr;
		TObjectPtr<USoundBase> DefaultSliderTickSound = nullptr;
		TObjectPtr<USoundBase> DefaultLockedSound = nullptr;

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
			bEnableUIAudio = Theme->bEnableUIAudio;
			UIAudioVolume = Theme->UIAudioVolume;
			UIAudioPitchJitter = Theme->UIAudioPitchJitter;
			ScreenMusic = Theme->ScreenMusic;
			bLoopScreenMusic = Theme->bLoopScreenMusic;
			ScreenMusicVolume = Theme->ScreenMusicVolume;
			ScreenMusicFadeSec = Theme->ScreenMusicFadeSec;
			ScreenOpenSound = Theme->ScreenOpenSound;
			ScreenCloseSound = Theme->ScreenCloseSound;
			DefaultHoverSound = Theme->DefaultHoverSound;
			DefaultClickSound = Theme->DefaultClickSound;
			DefaultToggleSound = Theme->DefaultToggleSound;
			DefaultSliderTickSound = Theme->DefaultSliderTickSound;
			DefaultLockedSound = Theme->DefaultLockedSound;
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
			Theme->bEnableUIAudio = bEnableUIAudio;
			Theme->UIAudioVolume = UIAudioVolume;
			Theme->UIAudioPitchJitter = UIAudioPitchJitter;
			Theme->ScreenMusic = ScreenMusic;
			Theme->bLoopScreenMusic = bLoopScreenMusic;
			Theme->ScreenMusicVolume = ScreenMusicVolume;
			Theme->ScreenMusicFadeSec = ScreenMusicFadeSec;
			Theme->ScreenOpenSound = ScreenOpenSound;
			Theme->ScreenCloseSound = ScreenCloseSound;
			Theme->DefaultHoverSound = DefaultHoverSound;
			Theme->DefaultClickSound = DefaultClickSound;
			Theme->DefaultToggleSound = DefaultToggleSound;
			Theme->DefaultSliderTickSound = DefaultSliderTickSound;
			Theme->DefaultLockedSound = DefaultLockedSound;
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

	bool ValidateOptionalFontPath(const TSharedPtr<FJsonObject>& Obj, const TCHAR* FieldName, bool (*PathCheck)(const FString&), FString (*NormalizeFn)(const FString&), TObjectPtr<UFont>& OutFont, bool& bOutSpecified, FString& OutErr)
	{
		const TSharedPtr<FJsonValue> FieldVal = Obj->TryGetField(FieldName);
		bOutSpecified = FieldVal.IsValid();
		if (!bOutSpecified)
		{
			return true;
		}
		if (FieldVal->Type == EJson::Null)
		{
			OutFont = nullptr;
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
			OutFont = nullptr;
			return true;
		}
		if (!PathCheck(PathStr))
		{
			OutErr = FString::Printf(TEXT("Unsafe asset path for '%s': %s"), FieldName, *PathStr);
			return false;
		}
		UFont* Font = LoadObject<UFont>(nullptr, *NormalizeFn(PathStr));
		if (!IsValid(Font))
		{
			OutErr = FString::Printf(TEXT("UFont not found for '%s': %s"), FieldName, *PathStr);
			return false;
		}
		OutFont = Font;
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

	bool IsReservedWidgetName(const FString& NameStr)
	{
		if (NameStr.Equals(TEXT("RootCanvas"), ESearchCase::IgnoreCase)
			|| NameStr.Equals(TEXT("RootSafeZone"), ESearchCase::IgnoreCase)
			|| NameStr.Equals(TEXT("SafeZone_Root"), ESearchCase::IgnoreCase)
			|| NameStr.Equals(TEXT("None"), ESearchCase::IgnoreCase)
			|| NameStr.Equals(TEXT("WidgetTree"), ESearchCase::IgnoreCase)
			|| NameStr.Equals(TEXT("Self"), ESearchCase::IgnoreCase)
			|| NameStr.Equals(TEXT("Slot"), ESearchCase::IgnoreCase))
		{
			return true;
		}
		return FUIForgePresetCatalog::IsWindowsReservedName(NameStr);
	}

	bool IsMutableGamePackage(const UObject* Obj)
	{
		if (!IsValid(Obj))
		{
			return false;
		}
		UPackage* Pkg = Obj->GetOutermost();
		return IsValid(Pkg)
			&& Pkg != GetTransientPackage()
			&& !Pkg->HasAnyFlags(RF_Transient)
			&& Pkg->GetName().StartsWith(TEXT("/Game/"));
	}

	bool IsValidBlueprintWidgetName(const FString& NameStr)
	{
		if (NameStr.IsEmpty() || NameStr.Len() > 128)
		{
			return false;
		}
		const TCHAR First = NameStr[0];
		if (!((First >= TEXT('A') && First <= TEXT('Z'))
			|| (First >= TEXT('a') && First <= TEXT('z'))
			|| First == TEXT('_')))
		{
			return false;
		}
		for (int32 i = 1; i < NameStr.Len(); ++i)
		{
			const TCHAR Ch = NameStr[i];
			const bool bAsciiAlnum = (Ch >= TEXT('A') && Ch <= TEXT('Z'))
				|| (Ch >= TEXT('a') && Ch <= TEXT('z'))
				|| (Ch >= TEXT('0') && Ch <= TEXT('9'))
				|| Ch == TEXT('_');
			if (!bAsciiAlnum)
			{
				return false;
			}
		}
		return !FName(*NameStr).IsNone();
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

	inline void NotifyWidgetRemoved(UWidgetBlueprint* WBP, FName OldName)
	{
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 6
		if (IsValid(WBP) && !OldName.IsNone() && WBP->WidgetVariableNameToGuidMap.Contains(OldName))
		{
			WBP->OnVariableRemoved(OldName);
		}
#endif
	}

	enum class EMCPAddWidgetKind : uint8
	{
		Panel,
		Button,
		Text,
		Image,
		Bar,
		Overlay,
		HorizontalBox,
		VerticalBox,
		SizeBox,
		ScrollBox,
		Slider,
		CheckBox,
		TextInput
	};

	bool ParseWidgetKind(
		const FString& InType,
		EMCPAddWidgetKind& OutKind,
		FString& OutCanonicalName,
		FString& OutDefaultPrefix,
		FVector2D& OutDefaultSize,
		FName& OutSemanticGroup)
	{
		const FString Trimmed = InType.TrimStartAndEnd();
		if (Trimmed.Equals(TEXT("Panel"), ESearchCase::IgnoreCase))
		{
			OutKind = EMCPAddWidgetKind::Panel;
			OutCanonicalName = TEXT("Panel");
			OutDefaultPrefix = TEXT("Panel");
			OutDefaultSize = FVector2D(260.0f, 160.0f);
			OutSemanticGroup = FName(TEXT("01. Panels & Cards"));
			return true;
		}
		if (Trimmed.Equals(TEXT("Button"), ESearchCase::IgnoreCase))
		{
			OutKind = EMCPAddWidgetKind::Button;
			OutCanonicalName = TEXT("Button");
			OutDefaultPrefix = TEXT("Btn");
			OutDefaultSize = FVector2D(180.0f, 56.0f);
			OutSemanticGroup = FName(TEXT("02. Buttons"));
			return true;
		}
		if (Trimmed.Equals(TEXT("Text"), ESearchCase::IgnoreCase))
		{
			OutKind = EMCPAddWidgetKind::Text;
			OutCanonicalName = TEXT("Text");
			OutDefaultPrefix = TEXT("Txt");
			OutDefaultSize = FVector2D(180.0f, 36.0f);
			OutSemanticGroup = FName(TEXT("05. Text Labels"));
			return true;
		}
		if (Trimmed.Equals(TEXT("Image"), ESearchCase::IgnoreCase))
		{
			OutKind = EMCPAddWidgetKind::Image;
			OutCanonicalName = TEXT("Image");
			OutDefaultPrefix = TEXT("Img");
			OutDefaultSize = FVector2D(160.0f, 160.0f);
			OutSemanticGroup = FName(TEXT("04. Images & Icons"));
			return true;
		}
		if (Trimmed.Equals(TEXT("Bar"), ESearchCase::IgnoreCase))
		{
			OutKind = EMCPAddWidgetKind::Bar;
			OutCanonicalName = TEXT("Bar");
			OutDefaultPrefix = TEXT("Bar");
			OutDefaultSize = FVector2D(280.0f, 24.0f);
			OutSemanticGroup = FName(TEXT("03. Bars & Gauges"));
			return true;
		}
		if (Trimmed.Equals(TEXT("Overlay"), ESearchCase::IgnoreCase))
		{
			OutKind = EMCPAddWidgetKind::Overlay;
			OutCanonicalName = TEXT("Overlay");
			OutDefaultPrefix = TEXT("Overlay");
			OutDefaultSize = FVector2D(260.0f, 160.0f);
			OutSemanticGroup = FName(TEXT("06. Containers & Inputs"));
			return true;
		}
		if (Trimmed.Equals(TEXT("HorizontalBox"), ESearchCase::IgnoreCase))
		{
			OutKind = EMCPAddWidgetKind::HorizontalBox;
			OutCanonicalName = TEXT("HorizontalBox");
			OutDefaultPrefix = TEXT("HBox");
			OutDefaultSize = FVector2D(360.0f, 72.0f);
			OutSemanticGroup = FName(TEXT("06. Containers & Inputs"));
			return true;
		}
		if (Trimmed.Equals(TEXT("VerticalBox"), ESearchCase::IgnoreCase))
		{
			OutKind = EMCPAddWidgetKind::VerticalBox;
			OutCanonicalName = TEXT("VerticalBox");
			OutDefaultPrefix = TEXT("VBox");
			OutDefaultSize = FVector2D(260.0f, 220.0f);
			OutSemanticGroup = FName(TEXT("06. Containers & Inputs"));
			return true;
		}
		if (Trimmed.Equals(TEXT("SizeBox"), ESearchCase::IgnoreCase))
		{
			OutKind = EMCPAddWidgetKind::SizeBox;
			OutCanonicalName = TEXT("SizeBox");
			OutDefaultPrefix = TEXT("SizeBox");
			OutDefaultSize = FVector2D(200.0f, 120.0f);
			OutSemanticGroup = FName(TEXT("06. Containers & Inputs"));
			return true;
		}
		if (Trimmed.Equals(TEXT("ScrollBox"), ESearchCase::IgnoreCase))
		{
			OutKind = EMCPAddWidgetKind::ScrollBox;
			OutCanonicalName = TEXT("ScrollBox");
			OutDefaultPrefix = TEXT("ScrollBox");
			OutDefaultSize = FVector2D(320.0f, 260.0f);
			OutSemanticGroup = FName(TEXT("06. Containers & Inputs"));
			return true;
		}
		if (Trimmed.Equals(TEXT("Slider"), ESearchCase::IgnoreCase))
		{
			OutKind = EMCPAddWidgetKind::Slider;
			OutCanonicalName = TEXT("Slider");
			OutDefaultPrefix = TEXT("Slider");
			OutDefaultSize = FVector2D(240.0f, 32.0f);
			OutSemanticGroup = FName(TEXT("06. Containers & Inputs"));
			return true;
		}
		if (Trimmed.Equals(TEXT("CheckBox"), ESearchCase::IgnoreCase))
		{
			OutKind = EMCPAddWidgetKind::CheckBox;
			OutCanonicalName = TEXT("CheckBox");
			OutDefaultPrefix = TEXT("CheckBox");
			OutDefaultSize = FVector2D(40.0f, 40.0f);
			OutSemanticGroup = FName(TEXT("06. Containers & Inputs"));
			return true;
		}
		if (Trimmed.Equals(TEXT("TextInput"), ESearchCase::IgnoreCase))
		{
			OutKind = EMCPAddWidgetKind::TextInput;
			OutCanonicalName = TEXT("TextInput");
			OutDefaultPrefix = TEXT("Input");
			OutDefaultSize = FVector2D(280.0f, 44.0f);
			OutSemanticGroup = FName(TEXT("06. Containers & Inputs"));
			return true;
		}
		return false;
	}

	bool ParseCanvasAnchorLayout(
		const FString& InAnchor,
		FAnchors& OutAnchors,
		FVector2D& OutAlignment,
		bool& bOutStretchFill,
		FString& OutCanonicalName)
	{
		const FString Trimmed = InAnchor.TrimStartAndEnd();
		bOutStretchFill = false;
		if (Trimmed.Equals(TEXT("TopLeft"), ESearchCase::IgnoreCase))
		{
			OutAnchors = FAnchors(0.0f, 0.0f, 0.0f, 0.0f);
			OutAlignment = FVector2D(0.0f, 0.0f);
			OutCanonicalName = TEXT("TopLeft");
			return true;
		}
		if (Trimmed.Equals(TEXT("TopCenter"), ESearchCase::IgnoreCase))
		{
			OutAnchors = FAnchors(0.5f, 0.0f, 0.5f, 0.0f);
			OutAlignment = FVector2D(0.5f, 0.0f);
			OutCanonicalName = TEXT("TopCenter");
			return true;
		}
		if (Trimmed.Equals(TEXT("TopRight"), ESearchCase::IgnoreCase))
		{
			OutAnchors = FAnchors(1.0f, 0.0f, 1.0f, 0.0f);
			OutAlignment = FVector2D(1.0f, 0.0f);
			OutCanonicalName = TEXT("TopRight");
			return true;
		}
		if (Trimmed.Equals(TEXT("CenterLeft"), ESearchCase::IgnoreCase))
		{
			OutAnchors = FAnchors(0.0f, 0.5f, 0.0f, 0.5f);
			OutAlignment = FVector2D(0.0f, 0.5f);
			OutCanonicalName = TEXT("CenterLeft");
			return true;
		}
		if (Trimmed.Equals(TEXT("Center"), ESearchCase::IgnoreCase))
		{
			OutAnchors = FAnchors(0.5f, 0.5f, 0.5f, 0.5f);
			OutAlignment = FVector2D(0.5f, 0.5f);
			OutCanonicalName = TEXT("Center");
			return true;
		}
		if (Trimmed.Equals(TEXT("CenterRight"), ESearchCase::IgnoreCase))
		{
			OutAnchors = FAnchors(1.0f, 0.5f, 1.0f, 0.5f);
			OutAlignment = FVector2D(1.0f, 0.5f);
			OutCanonicalName = TEXT("CenterRight");
			return true;
		}
		if (Trimmed.Equals(TEXT("BottomLeft"), ESearchCase::IgnoreCase))
		{
			OutAnchors = FAnchors(0.0f, 1.0f, 0.0f, 1.0f);
			OutAlignment = FVector2D(0.0f, 1.0f);
			OutCanonicalName = TEXT("BottomLeft");
			return true;
		}
		if (Trimmed.Equals(TEXT("BottomCenter"), ESearchCase::IgnoreCase))
		{
			OutAnchors = FAnchors(0.5f, 1.0f, 0.5f, 1.0f);
			OutAlignment = FVector2D(0.5f, 1.0f);
			OutCanonicalName = TEXT("BottomCenter");
			return true;
		}
		if (Trimmed.Equals(TEXT("BottomRight"), ESearchCase::IgnoreCase))
		{
			OutAnchors = FAnchors(1.0f, 1.0f, 1.0f, 1.0f);
			OutAlignment = FVector2D(1.0f, 1.0f);
			OutCanonicalName = TEXT("BottomRight");
			return true;
		}
		if (Trimmed.Equals(TEXT("StretchFill"), ESearchCase::IgnoreCase))
		{
			OutAnchors = FAnchors(0.0f, 0.0f, 1.0f, 1.0f);
			OutAlignment = FVector2D(0.0f, 0.0f);
			bOutStretchFill = true;
			OutCanonicalName = TEXT("StretchFill");
			return true;
		}
		return false;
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
	BindRoute(TEXT("/uiforge/v1/materials"), EHttpServerRequestVerbs::VERB_GET, &UUIForgeMCPEditorSubsystem::HandleListMaterials);
	BindRoute(TEXT("/uiforge/v1/textures"), EHttpServerRequestVerbs::VERB_GET, &UUIForgeMCPEditorSubsystem::HandleListTextures);
	BindRoute(TEXT("/uiforge/v1/pending_batch"), EHttpServerRequestVerbs::VERB_GET, &UUIForgeMCPEditorSubsystem::HandleGetPendingBatch);
	BindRoute(TEXT("/uiforge/v1/presets"), EHttpServerRequestVerbs::VERB_GET, &UUIForgeMCPEditorSubsystem::HandleListPresets);
	BindRoute(TEXT("/uiforge/v1/inspect_theme"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleInspectTheme);
	BindRoute(TEXT("/uiforge/v1/scan_widget"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleScanWidget);
	BindRoute(TEXT("/uiforge/v1/set_element_style"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleSetElementStyle);
	BindRoute(TEXT("/uiforge/v1/remove_element_style"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleRemoveElementStyle);
	BindRoute(TEXT("/uiforge/v1/set_global_settings"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleSetGlobalSettings);
	BindRoute(TEXT("/uiforge/v1/save_theme"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleSaveTheme);

	// Batch, FX layers & quick preset endpoints
	BindRoute(TEXT("/uiforge/v1/batch"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleBatch);
	BindRoute(TEXT("/uiforge/v1/commit_batch"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleCommitBatch);
	BindRoute(TEXT("/uiforge/v1/rollback_batch"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleRollbackBatch);
	BindRoute(TEXT("/uiforge/v1/add_fx_layer"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleAddFXLayer);
	BindRoute(TEXT("/uiforge/v1/remove_fx_layer"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleRemoveFXLayer);
	BindRoute(TEXT("/uiforge/v1/clear_fx_layers"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleClearFXLayers);
	BindRoute(TEXT("/uiforge/v1/apply_quick_preset"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleApplyQuickPreset);
	BindRoute(TEXT("/uiforge/v1/apply_overlay_preset"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleApplyOverlayPreset);
	BindRoute(TEXT("/uiforge/v1/apply_custom_motion_preset"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleApplyCustomMotionPreset);

	// Custom motion presets, overlay presets & UI project routes
	BindRoute(TEXT("/uiforge/v1/presets/motion"), EHttpServerRequestVerbs::VERB_GET, &UUIForgeMCPEditorSubsystem::HandleGetMotionPresets);
	BindRoute(TEXT("/uiforge/v1/presets/motion"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleAddMotionPresets);
	BindRoute(TEXT("/uiforge/v1/presets/motion/request"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleRequestMotionPresets);
	BindRoute(TEXT("/uiforge/v1/presets/motion/delete"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleDeleteMotionPreset);
	BindRoute(TEXT("/uiforge/v1/presets/overlay"), EHttpServerRequestVerbs::VERB_GET, &UUIForgeMCPEditorSubsystem::HandleGetOverlayPresets);
	BindRoute(TEXT("/uiforge/v1/presets/overlay"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleAddOverlayPresets);
	BindRoute(TEXT("/uiforge/v1/presets/overlay/request"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleRequestOverlayPresets);
	BindRoute(TEXT("/uiforge/v1/presets/overlay/delete"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleDeleteOverlayPreset);
	BindRoute(TEXT("/uiforge/v1/projects"), EHttpServerRequestVerbs::VERB_GET, &UUIForgeMCPEditorSubsystem::HandleListProjects);
	BindRoute(TEXT("/uiforge/v1/projects/create"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleCreateProject);
	BindRoute(TEXT("/uiforge/v1/projects/duplicate_variant"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleDuplicateProjectVariant);

	// Audit & SafeZone routes
	BindRoute(TEXT("/uiforge/v1/audit/checklist"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleAuditChecklist);
	BindRoute(TEXT("/uiforge/v1/audit/contrast"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleAuditContrast);
	BindRoute(TEXT("/uiforge/v1/audit/auto_fix_contrast"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleAuditAutoFixContrast);
	BindRoute(TEXT("/uiforge/v1/audit/binding"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleAuditBinding);
	BindRoute(TEXT("/uiforge/v1/wrap_safe_zone"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleWrapSafeZone);

	// Live WidgetTree CRUD routes
	BindRoute(TEXT("/uiforge/v1/inspect_widget_tree"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleInspectWidgetTree);
	BindRoute(TEXT("/uiforge/v1/add_widget"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleAddWidget);
	BindRoute(TEXT("/uiforge/v1/remove_widget"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleRemoveWidget);
	BindRoute(TEXT("/uiforge/v1/duplicate_widget"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleDuplicateWidget);
	BindRoute(TEXT("/uiforge/v1/rename_widget"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleRenameWidget);
	BindRoute(TEXT("/uiforge/v1/reparent_widget"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleReparentWidget);
	BindRoute(TEXT("/uiforge/v1/save_widget"), EHttpServerRequestVerbs::VERB_POST, &UUIForgeMCPEditorSubsystem::HandleSaveWidget);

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
		UE_LOG(LogUIForgeStudioEditor, Log, TEXT("UI Forge Studio MCP HTTP bridge stopped."));
		OnBridgeStateChanged.Broadcast();
	}
}

void UUIForgeMCPEditorSubsystem::ClearRequestLogs()
{
	RecentLogs.Reset();
	OnBridgeStateChanged.Broadcast();
}

bool UUIForgeMCPEditorSubsystem::HasRecentAgentActivity(double MaxAgeSeconds) const
{
	return LastAgentPollTimeSeconds > 0.0
		&& (FPlatformTime::Seconds() - LastAgentPollTimeSeconds) <= MaxAgeSeconds;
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

bool UUIForgeMCPEditorSubsystem::CommitPendingBatch(FString& OutError, int32& OutAppliedCount, bool bAllowPluginContent)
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

	if (PendingBatchThemePath.StartsWith(TEXT("/UIForgeStudio/")))
	{
		if (!bAllowPluginContent)
		{
			OutError = TEXT("Read-only plugin asset. Pass allow_plugin_content: true to override, or copy to /Game/.");
			return false;
		}
	}
	else if (!FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
	{
		OutError = TEXT("Target theme asset must belong to a mutable non-transient /Game/ package.");
		return false;
	}

	const FString TxLabel = PendingBatchTransactionName.IsEmpty()
		? TEXT("UI Forge MCP: Commit Batch")
		: PendingBatchTransactionName;
	const TArray<FUIForgePendingBatchOp> OpsToApply = PendingBatchOps;
	FString CommitFailErr;
	bool bCommitOk = true;
	{
		UIForgeMCPPrivate::FThemeBackup Backup;
		Backup.Capture(Theme);
		FScopedTransaction Transaction(FText::FromString(TxLabel));
		Theme->Modify();

		for (const FUIForgePendingBatchOp& Op : OpsToApply)
		{
			FString OpErr;
			if (!ApplyValidatedOpToTheme(Theme, Op, OpErr))
			{
				Backup.Restore(Theme);
				Transaction.Cancel();
				OutAppliedCount = 0;
				CommitFailErr = OpErr;
				bCommitOk = false;
				break;
			}
			OutAppliedCount++;
		}

		if (bCommitOk)
		{
			Theme->MarkPackageDirty();
		}
	}

	if (!bCommitOk)
	{
		OutError = CommitFailErr;
		AppendLog(TEXT("/uiforge/v1/commit_batch"), TEXT("ERROR"), CommitFailErr, true, false);
		OnBridgeStateChanged.Broadcast();
		return false;
	}

	// Clear pending state BEFORE broadcasting OnThemeChanged to prevent re-entrant double commits.
	const FString CommittedId = PendingBatchId;
	PendingBatchId.Reset();
	PendingBatchThemePath.Reset();
	PendingBatchTransactionName.Reset();
	PendingBatchOps.Reset();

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
		OnBridgeStateChanged.Broadcast();
	}
}

void UUIForgeMCPEditorSubsystem::EnqueueMotionRequest(const FString& Prompt, int32 Count, FString& OutRequestId, FString& OutFullPrompt, const FString& TargetElementName, const FString& TargetThemePath)
{
	const int32 SafeCount = FMath::Clamp(Count, 1, 12);
	const FString SafePrompt = Prompt.TrimStartAndEnd().Left(512);
	FString SafeElem = TargetElementName.TrimStartAndEnd();
	if (!SafeElem.IsEmpty() && !UIForgeMCPPrivate::IsValidIdentifierName(SafeElem))
	{
		SafeElem.Reset();
	}
	FString SafeTheme = TargetThemePath.TrimStartAndEnd();
	if (!SafeTheme.IsEmpty() && !IsSafeContentAssetPath(SafeTheme))
	{
		SafeTheme.Reset();
	}
	OutRequestId = FString::Printf(TEXT("motion_req_%u"), NextMotionRequestSeq++);
	OutFullPrompt = FUIForgePresetCatalog::BuildMotionAgentPrompt(SafePrompt, SafeCount);

	FUIForgeMotionRequest Req;
	Req.RequestId = OutRequestId;
	Req.Prompt = SafePrompt;
	Req.Count = SafeCount;
	Req.Timestamp = FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M:%S"));
	Req.ElementName = SafeElem;
	Req.ThemePath = SafeTheme;
	PendingMotionRequests.Add(MoveTemp(Req));
	if (PendingMotionRequests.Num() > 32)
	{
		PendingMotionRequests.RemoveAt(0);
	}

	const FString LogDetail = SafeElem.IsEmpty()
		? FString::Printf(TEXT("%s (%d preset%s)"), *OutRequestId, SafeCount, SafeCount == 1 ? TEXT("") : TEXT("s"))
		: FString::Printf(TEXT("%s (%d preset%s, element=%s)"), *OutRequestId, SafeCount, SafeCount == 1 ? TEXT("") : TEXT("s"), *SafeElem);
	AppendLog(TEXT("/uiforge/v1/presets/motion/request"), TEXT("QUEUED"), LogDetail);
	OnBridgeStateChanged.Broadcast();
}

FString UUIForgeMCPEditorSubsystem::QueueMotionPresetRequest(const FString& Prompt, int32 Count, FString& OutFullPrompt, const FString& TargetElementName, const FString& TargetThemePath)
{
	FString ReqId;
	EnqueueMotionRequest(Prompt, Count, ReqId, OutFullPrompt, TargetElementName, TargetThemePath);
	return ReqId;
}

void UUIForgeMCPEditorSubsystem::ClearPendingOverlayRequests()
{
	if (PendingOverlayRequests.Num() > 0)
	{
		PendingOverlayRequests.Reset();
		OnBridgeStateChanged.Broadcast();
	}
}

void UUIForgeMCPEditorSubsystem::EnqueueOverlayRequest(const FString& Prompt, int32 Count, FString& OutRequestId, FString& OutFullPrompt, const FString& TargetElementName, const FString& TargetThemePath)
{
	const int32 SafeCount = FMath::Clamp(Count, 1, 12);
	const FString SafePrompt = Prompt.TrimStartAndEnd().Left(512);
	FString SafeElem = TargetElementName.TrimStartAndEnd();
	if (!SafeElem.IsEmpty() && !UIForgeMCPPrivate::IsValidIdentifierName(SafeElem))
	{
		SafeElem.Reset();
	}
	FString SafeTheme = TargetThemePath.TrimStartAndEnd();
	if (!SafeTheme.IsEmpty() && !IsSafeContentAssetPath(SafeTheme))
	{
		SafeTheme.Reset();
	}
	OutRequestId = FString::Printf(TEXT("overlay_req_%u"), NextOverlayRequestSeq++);
	OutFullPrompt = FUIForgePresetCatalog::BuildOverlayAgentPrompt(SafePrompt, SafeCount);

	FUIForgeMotionRequest Req;
	Req.RequestId = OutRequestId;
	Req.Prompt = SafePrompt;
	Req.Count = SafeCount;
	Req.Timestamp = FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M:%S"));
	Req.ElementName = SafeElem;
	Req.ThemePath = SafeTheme;
	PendingOverlayRequests.Add(MoveTemp(Req));
	if (PendingOverlayRequests.Num() > 32)
	{
		PendingOverlayRequests.RemoveAt(0);
	}

	const FString LogDetail = SafeElem.IsEmpty()
		? FString::Printf(TEXT("%s (%d preset%s)"), *OutRequestId, SafeCount, SafeCount == 1 ? TEXT("") : TEXT("s"))
		: FString::Printf(TEXT("%s (%d preset%s, element=%s)"), *OutRequestId, SafeCount, SafeCount == 1 ? TEXT("") : TEXT("s"), *SafeElem);
	AppendLog(TEXT("/uiforge/v1/presets/overlay/request"), TEXT("QUEUED"), LogDetail);
	OnBridgeStateChanged.Broadcast();
}

FString UUIForgeMCPEditorSubsystem::QueueOverlayPresetRequest(const FString& Prompt, int32 Count, FString& OutFullPrompt, const FString& TargetElementName, const FString& TargetThemePath)
{
	FString ReqId;
	EnqueueOverlayRequest(Prompt, Count, ReqId, OutFullPrompt, TargetElementName, TargetThemePath);
	return ReqId;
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

bool UUIForgeMCPEditorSubsystem::IsAllowedMutableThemePath(const TSharedPtr<FJsonObject>& Body, const FString& ThemePath, FString& OutError)
{
	if (!IsSafeContentAssetPath(ThemePath))
	{
		OutError = TEXT("Invalid or missing 'theme_path'. Must be a valid /Game/ or /UIForgeStudio/ asset path.");
		return false;
	}
	if (ThemePath.StartsWith(TEXT("/UIForgeStudio/")))
	{
		bool bAllowPlugin = false;
		if (Body.IsValid())
		{
			Body->TryGetBoolField(TEXT("allow_plugin_content"), bAllowPlugin);
		}
		if (!bAllowPlugin)
		{
			OutError = TEXT("Read-only plugin asset. Pass allow_plugin_content: true to override, or copy to /Game/.");
			return false;
		}
	}
	return true;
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
		if (!UIForgeMCPPrivate::IsValidGroupName(GroupStr))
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
		TObjectPtr<USoundBase> DummySnd = nullptr;
		if (!UIForgeMCPPrivate::ValidateOptionalSoundPath(SObj, TEXT("ScreenMusic"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummySnd, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(SObj, TEXT("ScreenOpenSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummySnd, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(SObj, TEXT("ScreenCloseSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummySnd, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(SObj, TEXT("DefaultHoverSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummySnd, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(SObj, TEXT("DefaultClickSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummySnd, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(SObj, TEXT("DefaultToggleSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummySnd, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(SObj, TEXT("DefaultSliderTickSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummySnd, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(SObj, TEXT("DefaultLockedSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummySnd, bDummy, OutError))
		{
			return false;
		}
		auto ReadStrictBool = [&OutError](const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key) -> bool
		{
			if (!Obj->HasField(Key)) { return true; }
			const TSharedPtr<FJsonValue> V = Obj->TryGetField(Key);
			if (!V.IsValid() || V->Type != EJson::Boolean)
			{
				OutError = FString::Printf(TEXT("Field '%s' must be a boolean."), Key);
				return false;
			}
			return true;
		};
		auto ReadStrictRange = [&OutError](const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, double MinV, double MaxV) -> bool
		{
			if (!Obj->HasField(Key)) { return true; }
			const TSharedPtr<FJsonValue> V = Obj->TryGetField(Key);
			if (!V.IsValid() || V->Type != EJson::Number)
			{
				OutError = FString::Printf(TEXT("Field '%s' must be a number."), Key);
				return false;
			}
			const double N = V->AsNumber();
			if (!FMath::IsFinite(N) || N < MinV || N > MaxV)
			{
				OutError = FString::Printf(TEXT("Field '%s' must be a finite number between %.2f and %.2f."), Key, MinV, MaxV);
				return false;
			}
			return true;
		};
		if (!ReadStrictBool(SObj, TEXT("bEnableUIAudio"))
			|| !ReadStrictBool(SObj, TEXT("bLoopScreenMusic"))
			|| !ReadStrictRange(SObj, TEXT("UIAudioVolume"), 0.0, 2.0)
			|| !ReadStrictRange(SObj, TEXT("UIAudioPitchJitter"), 0.0, 0.25)
			|| !ReadStrictRange(SObj, TEXT("ScreenMusicVolume"), 0.0, 2.0)
			|| !ReadStrictRange(SObj, TEXT("ScreenMusicFadeSec"), 0.0, 4.0))
		{
			return false;
		}
		if (SObj->HasField(TEXT("GenrePack")))
		{
			FString GenreStr;
			if (!SObj->TryGetStringField(TEXT("GenrePack"), GenreStr) || GenreStr.IsEmpty())
			{
				OutError = TEXT("Field 'GenrePack' must be a non-empty string.");
				return false;
			}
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
			if (!UIForgeMCPPrivate::JsonToMarginStrict(SObj->TryGetField(TEXT("Default9SliceMargin")), TmpMargin, 0.0f, 0.49f, TEXT("Default9SliceMargin"), OutError))
			{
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
		TObjectPtr<UFont> DummyFont = nullptr;
		bool bDummy = false;
		if (!UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("IdleMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyMat, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("HoveredMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyMat, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("PressedMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyMat, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("ActiveMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyMat, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("FontMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyMat, bDummy, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalFontPath(StyleObj, TEXT("FontObject"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, DummyFont, bDummy, OutError)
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
		if (StyleObj->HasField(TEXT("TypefaceName")))
		{
			const TSharedPtr<FJsonValue> TFVal = StyleObj->TryGetField(TEXT("TypefaceName"));
			if (!TFVal.IsValid() || TFVal->Type != EJson::String)
			{
				OutError = TEXT("Field 'TypefaceName' must be a string.");
				return false;
			}
			const FString TFStr = TFVal->AsString();
			if (!TFStr.IsEmpty() && !UIForgeMCPPrivate::IsValidIdentifierName(TFStr))
			{
				OutError = FString::Printf(TEXT("Invalid 'TypefaceName': '%s'."), *TFStr);
				return false;
			}
		}
		if (StyleObj->HasField(TEXT("bOverrideTextShadow")))
		{
			const TSharedPtr<FJsonValue> ShadBoolVal = StyleObj->TryGetField(TEXT("bOverrideTextShadow"));
			if (!ShadBoolVal.IsValid() || ShadBoolVal->Type != EJson::Boolean)
			{
				OutError = TEXT("Field 'bOverrideTextShadow' must be a boolean.");
				return false;
			}
		}
		if (StyleObj->HasField(TEXT("bClickThrough")))
		{
			const TSharedPtr<FJsonValue> CTVal = StyleObj->TryGetField(TEXT("bClickThrough"));
			if (!CTVal.IsValid() || CTVal->Type != EJson::Boolean)
			{
				OutError = TEXT("Field 'bClickThrough' must be a boolean.");
				return false;
			}
		}
		if (StyleObj->HasField(TEXT("FollowButtonElement")))
		{
			const TSharedPtr<FJsonValue> FBVal = StyleObj->TryGetField(TEXT("FollowButtonElement"));
			if (!FBVal.IsValid() || FBVal->Type != EJson::String)
			{
				OutError = TEXT("Field 'FollowButtonElement' must be a string.");
				return false;
			}
			const FString FBStr = FBVal->AsString().TrimStartAndEnd();
			if (!FBStr.IsEmpty() && !UIForgeMCPPrivate::IsValidIdentifierName(FBStr))
			{
				OutError = FString::Printf(TEXT("Invalid 'FollowButtonElement': '%s'."), *FBStr);
				return false;
			}
			if (!FBStr.IsEmpty() && FBStr.Equals(ElemStr, ESearchCase::IgnoreCase))
			{
				OutError = TEXT("Field 'FollowButtonElement' cannot reference the element itself.");
				return false;
			}
		}
		if (StyleObj->HasField(TEXT("ShadowOffset")))
		{
			FVector2D TmpVec(0.0f, 3.0f);
			if (!UIForgeMCPPrivate::JsonToVector2DStrict(StyleObj->TryGetField(TEXT("ShadowOffset")), TmpVec, -32.0f, 32.0f, TEXT("ShadowOffset"), OutError))
			{
				return false;
			}
		}
		if (StyleObj->HasField(TEXT("PositionOffset")))
		{
			FVector2D TmpVec = FVector2D::ZeroVector;
			if (!UIForgeMCPPrivate::JsonToVector2DStrict(StyleObj->TryGetField(TEXT("PositionOffset")), TmpVec, -4000.0f, 4000.0f, TEXT("PositionOffset"), OutError))
			{
				return false;
			}
		}
		if (StyleObj->HasField(TEXT("SizeOverride")))
		{
			FVector2D TmpVec = FVector2D::ZeroVector;
			if (!UIForgeMCPPrivate::JsonToVector2DStrict(StyleObj->TryGetField(TEXT("SizeOverride")), TmpVec, 0.0f, 4096.0f, TEXT("SizeOverride"), OutError))
			{
				return false;
			}
		}
		if (StyleObj->HasField(TEXT("Scale2D")))
		{
			FVector2D TmpVec = FVector2D(1.0f, 1.0f);
			if (!UIForgeMCPPrivate::JsonToVector2DStrict(StyleObj->TryGetField(TEXT("Scale2D")), TmpVec, 0.1f, 4.0f, TEXT("Scale2D"), OutError))
			{
				return false;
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
		if (StyleObj->HasField(TEXT("ShadowColor")))
		{
			FLinearColor TmpShadow = FLinearColor::Black;
			if (!UIForgeMCPPrivate::JsonToColorStrict(StyleObj->TryGetField(TEXT("ShadowColor")), TEXT("ShadowColor"), TmpShadow, OutError))
			{
				return false;
			}
		}
		if (StyleObj->HasField(TEXT("SliceMargin")))
		{
			FMargin TmpMargin;
			if (!UIForgeMCPPrivate::JsonToMarginStrict(StyleObj->TryGetField(TEXT("SliceMargin")), TmpMargin, 0.0f, 0.49f, TEXT("SliceMargin"), OutError))
			{
				return false;
			}
		}
		auto ValidateBorderScaleField = [&OutError](const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, const TCHAR* Label) -> bool
		{
			if (!Obj.IsValid() || !Obj->HasField(Key)) { return true; }
			const TSharedPtr<FJsonValue> Val = Obj->TryGetField(Key);
			double Num = 1.0;
			if (!Val.IsValid() || Val->Type != EJson::Number || !Val->TryGetNumber(Num) || !FMath::IsFinite(Num) || Num < 0.05 || Num > 2.0)
			{
				OutError = FString::Printf(TEXT("Field '%s' must be a finite number in [0.05, 2.0]."), Label);
				return false;
			}
			return true;
		};
		if (!ValidateBorderScaleField(StyleObj, TEXT("NineSliceBorderScale"), TEXT("NineSliceBorderScale"))
			|| !ValidateBorderScaleField(StyleObj, TEXT("nine_slice_border_scale"), TEXT("nine_slice_border_scale")))
		{
			return false;
		}
		if (const TSharedPtr<FJsonObject>* NSObjPtr = RequireObjectIfPresent(TEXT("nine_slice_px")))
		{
			if (!ValidateBorderScaleField(*NSObjPtr, TEXT("border_scale"), TEXT("nine_slice_px.border_scale")))
			{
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
		if (LObj->HasField(TEXT("OverlayColor")))
		{
			FLinearColor TmpColor = FLinearColor::White;
			if (!UIForgeMCPPrivate::JsonToColor(LObj->TryGetField(TEXT("OverlayColor")), TmpColor))
			{
				OutError = TEXT("Invalid FX layer 'OverlayColor'; expected {r,g,b,a} or [r,g,b(,a)].");
				return false;
			}
		}
		const TSharedPtr<FJsonValue> OverlayPadField = LObj->HasField(TEXT("OverlayPadding"))
			? LObj->TryGetField(TEXT("OverlayPadding"))
			: LObj->TryGetField(TEXT("overlay_padding"));
		if (OverlayPadField.IsValid())
		{
			FVector2D TmpPad(24.0f, 24.0f);
			if (!UIForgeMCPPrivate::JsonToVector2DStrict(OverlayPadField, TmpPad, -256.0f, 512.0f, TEXT("OverlayPadding"), OutError))
			{
				return false;
			}
		}
		{
			bool bPresent = false;
			float TmpNum = 0.0f;
			if (!UIForgeMCPPrivate::TryGetFiniteNumberStrict(LObj, TEXT("OverlayScale"), 0.05f, 16.0f, bPresent, TmpNum, OutError)
				|| !UIForgeMCPPrivate::TryGetFiniteNumberStrict(LObj, TEXT("OverlayFeather"), 0.0f, 1.0f, bPresent, TmpNum, OutError)
				|| !UIForgeMCPPrivate::TryGetFiniteNumberStrict(LObj, TEXT("OverlayCornerRadius"), 0.0f, 0.5f, bPresent, TmpNum, OutError)
				|| !UIForgeMCPPrivate::TryGetFiniteNumberStrict(LObj, TEXT("corner_radius"), 0.0f, 0.5f, bPresent, TmpNum, OutError))
			{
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
		const FName PresetFName(*PresetId);
		for (const FUIForgeQuickPreset& P : FUIForgePresetCatalog::GetQuickPresets())
		{
			if (P.PresetId == PresetFName)
			{
				bFound = true;
				break;
			}
		}
		if (!bFound)
		{
			TArray<FUIForgeCustomMotionRecipe> CustomRecipes;
			if (FUIForgePresetCatalog::LoadCustomMotionPresets(CustomRecipes))
			{
				for (const FUIForgeCustomMotionRecipe& R : CustomRecipes)
				{
					if (R.PresetId == PresetFName)
					{
						bFound = true;
						break;
					}
				}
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

	if (OpType == TEXT("apply_overlay_preset"))
	{
		FString PresetId;
		if (!RawOp->TryGetStringField(TEXT("preset_id"), PresetId) || !UIForgeMCPPrivate::IsValidIdentifierName(PresetId))
		{
			OutError = TEXT("apply_overlay_preset requires valid 'preset_id'.");
			return false;
		}
		const FName PresetFName(*PresetId);
		bool bFound = false;
		for (const FUIForgeOverlayPresetInfo& P : FUIForgePresetCatalog::GetOverlayFXPresets())
		{
			if (P.PresetId == PresetFName)
			{
				bFound = true;
				break;
			}
		}
		if (!bFound)
		{
			TArray<FUIForgeCustomOverlayPreset> CustomPresets;
			if (FUIForgePresetCatalog::LoadCustomOverlayPresets(CustomPresets))
			{
				for (const FUIForgeCustomOverlayPreset& P : CustomPresets)
				{
					if (P.PresetId == PresetFName)
					{
						bFound = true;
						break;
					}
				}
			}
		}
		if (!bFound)
		{
			OutError = FString::Printf(TEXT("Unknown overlay preset_id '%s'."), *PresetId);
			return false;
		}
		OutOp.BeforeText = Existing ? FString::Printf(TEXT("FXLayers=%d"), Existing->FXLayers.Num()) : TEXT("<new element>");
		OutOp.AfterText = FString::Printf(TEXT("Apply overlay preset '%s'"), *PresetId);
		OutOp.Summary = FString::Printf(TEXT("apply_overlay_preset %s -> '%s'"), *ElemStr, *PresetId);
		return true;
	}

	if (OpType == TEXT("apply_custom_motion_preset"))
	{
		FString PresetId;
		if (!RawOp->TryGetStringField(TEXT("preset_id"), PresetId) || !UIForgeMCPPrivate::IsValidIdentifierName(PresetId))
		{
			OutError = TEXT("apply_custom_motion_preset requires valid 'preset_id'.");
			return false;
		}
		const FName PresetFName(*PresetId);
		bool bFound = false;
		TArray<FUIForgeCustomMotionRecipe> CustomRecipes;
		if (FUIForgePresetCatalog::LoadCustomMotionPresets(CustomRecipes))
		{
			for (const FUIForgeCustomMotionRecipe& R : CustomRecipes)
			{
				if (R.PresetId == PresetFName)
				{
					bFound = true;
					break;
				}
			}
		}
		if (!bFound)
		{
			OutError = FString::Printf(TEXT("Unknown custom motion preset_id '%s'."), *PresetId);
			return false;
		}
		OutOp.BeforeText = Existing ? FString::Printf(TEXT("FXLayers=%d"), Existing->FXLayers.Num()) : TEXT("<new element>");
		OutOp.AfterText = FString::Printf(TEXT("Apply custom motion preset '%s'"), *PresetId);
		OutOp.Summary = FString::Printf(TEXT("apply_custom_motion_preset %s -> '%s'"), *ElemStr, *PresetId);
		return true;
	}

	if (OpType == TEXT("remove_element_style"))
	{
		OutOp.BeforeText = Existing ? TEXT("present") : TEXT("<not present>");
		OutOp.AfterText = TEXT("<removed>");
		OutOp.Summary = FString::Printf(TEXT("remove_element_style %s"), *ElemStr);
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
		if (SettingsObj->HasField(TEXT("Default9SliceMargin")) && !UIForgeMCPPrivate::JsonToMarginStrict(SettingsObj->TryGetField(TEXT("Default9SliceMargin")), Theme->Default9SliceMargin, 0.0f, 0.49f, TEXT("Default9SliceMargin"), OutError))
		{
			return false;
		}
		if (bSetBtn) { Theme->DefaultButtonMaterial = BtnMat; }
		if (bSetCard) { Theme->DefaultCardMaterial = CardMat; }
		if (bSetBar) { Theme->DefaultProgressBarMaterial = BarMat; }

		if (SettingsObj->TryGetBoolField(TEXT("bEnableUIAudio"), bVal)) { Theme->bEnableUIAudio = bVal; }
		if (SettingsObj->TryGetNumberField(TEXT("UIAudioVolume"), NumVal)) { Theme->UIAudioVolume = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Theme->UIAudioVolume, 0.0f, 2.0f); }
		if (SettingsObj->TryGetNumberField(TEXT("UIAudioPitchJitter"), NumVal)) { Theme->UIAudioPitchJitter = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Theme->UIAudioPitchJitter, 0.0f, 0.25f); }
		if (SettingsObj->TryGetBoolField(TEXT("bLoopScreenMusic"), bVal)) { Theme->bLoopScreenMusic = bVal; }
		if (SettingsObj->TryGetNumberField(TEXT("ScreenMusicVolume"), NumVal)) { Theme->ScreenMusicVolume = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Theme->ScreenMusicVolume, 0.0f, 2.0f); }
		if (SettingsObj->TryGetNumberField(TEXT("ScreenMusicFadeSec"), NumVal)) { Theme->ScreenMusicFadeSec = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Theme->ScreenMusicFadeSec, 0.0f, 4.0f); }
		TObjectPtr<USoundBase> SndMusic = nullptr, SndOpen = nullptr, SndClose = nullptr, SndHov = nullptr, SndClk = nullptr, SndTog = nullptr, SndTick = nullptr, SndLock = nullptr;
		bool bSetMusic = false, bSetOpen = false, bSetClose = false, bSetHov = false, bSetClk = false, bSetTog = false, bSetTick = false, bSetLock = false;
		if (!UIForgeMCPPrivate::ValidateOptionalSoundPath(SettingsObj, TEXT("ScreenMusic"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, SndMusic, bSetMusic, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(SettingsObj, TEXT("ScreenOpenSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, SndOpen, bSetOpen, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(SettingsObj, TEXT("ScreenCloseSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, SndClose, bSetClose, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(SettingsObj, TEXT("DefaultHoverSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, SndHov, bSetHov, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(SettingsObj, TEXT("DefaultClickSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, SndClk, bSetClk, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(SettingsObj, TEXT("DefaultToggleSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, SndTog, bSetTog, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(SettingsObj, TEXT("DefaultSliderTickSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, SndTick, bSetTick, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalSoundPath(SettingsObj, TEXT("DefaultLockedSound"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, SndLock, bSetLock, OutError))
		{
			return false;
		}
		if (bSetMusic) { Theme->ScreenMusic = SndMusic; }
		if (bSetOpen)  { Theme->ScreenOpenSound = SndOpen; }
		if (bSetClose) { Theme->ScreenCloseSound = SndClose; }
		if (bSetHov)   { Theme->DefaultHoverSound = SndHov; }
		if (bSetClk)   { Theme->DefaultClickSound = SndClk; }
		if (bSetTog)   { Theme->DefaultToggleSound = SndTog; }
		if (bSetTick)  { Theme->DefaultSliderTickSound = SndTick; }
		if (bSetLock)  { Theme->DefaultLockedSound = SndLock; }
		return true;
	}

	if (Op.OpType == TEXT("remove_element_style"))
	{
		const FName TargetElem(*Op.ElementName);
		for (FUIForgeElementGroup& Group : Theme->ScreenGroups)
		{
			Group.Elements.Remove(TargetElem);
		}
		bool bPruneEmpty = false;
		Op.Payload->TryGetBoolField(TEXT("prune_empty_groups"), bPruneEmpty);
		if (bPruneEmpty)
		{
			Theme->ScreenGroups.RemoveAll([](const FUIForgeElementGroup& G) { return G.Elements.Num() == 0; });
		}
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
		TObjectPtr<UMaterialInterface> NewIdleMat = nullptr, NewHoveredMat = nullptr, NewPressedMat = nullptr, NewActiveMat = nullptr, NewFontMat = nullptr;
		TObjectPtr<UFont> NewFontObj = nullptr;
		TObjectPtr<UTexture2D> NewIdleSprite = nullptr, NewHoveredSprite = nullptr, NewPressedSprite = nullptr, NewDisabledSprite = nullptr;
		TObjectPtr<UTexture2D> NewActiveSprite = nullptr, NewActiveHoveredSprite = nullptr, NewActivePressedSprite = nullptr, NewActiveDisabledSprite = nullptr;
		bool bSetIM = false, bSetHM = false, bSetPM = false, bSetAM = false, bSetFM = false, bSetFO = false;
		bool bSetIS = false, bSetHS = false, bSetPS = false, bSetDS = false;
		bool bSetAS = false, bSetAHS = false, bSetAPS = false, bSetADS = false;
		if (!UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("IdleMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewIdleMat, bSetIM, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("HoveredMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewHoveredMat, bSetHM, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("PressedMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewPressedMat, bSetPM, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("ActiveMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewActiveMat, bSetAM, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalMaterialPath(StyleObj, TEXT("FontMaterial"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewFontMat, bSetFM, OutError)
			|| !UIForgeMCPPrivate::ValidateOptionalFontPath(StyleObj, TEXT("FontObject"), &UUIForgeMCPEditorSubsystem::IsSafeContentAssetPath, &UUIForgeMCPEditorSubsystem::NormalizeObjectPath, NewFontObj, bSetFO, OutError)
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
		if (StyleObj->HasField(TEXT("PositionOffset")) && !UIForgeMCPPrivate::JsonToVector2DStrict(StyleObj->TryGetField(TEXT("PositionOffset")), Style.PositionOffset, -4000.0f, 4000.0f, TEXT("PositionOffset"), OutError)) { return false; }
		if (StyleObj->HasField(TEXT("SizeOverride")) && !UIForgeMCPPrivate::JsonToVector2DStrict(StyleObj->TryGetField(TEXT("SizeOverride")), Style.SizeOverride, 0.0f, 4096.0f, TEXT("SizeOverride"), OutError)) { return false; }
		if (StyleObj->HasField(TEXT("Scale2D")) && !UIForgeMCPPrivate::JsonToVector2DStrict(StyleObj->TryGetField(TEXT("Scale2D")), Style.Scale2D, 0.1f, 4.0f, TEXT("Scale2D"), OutError)) { return false; }
		if (StyleObj->TryGetNumberField(TEXT("RotationAngle"), NumVal)) { Style.RotationAngle = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.RotationAngle, -360.0f, 360.0f); }
		if (StyleObj->TryGetBoolField(TEXT("bOverrideZOrder"), bVal)) { Style.bOverrideZOrder = bVal; }
		if (StyleObj->TryGetNumberField(TEXT("ZOrder"), NumVal)) { Style.ZOrder = FMath::RoundToInt(UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, static_cast<float>(Style.ZOrder), -100.0f, 1000.0f)); }
		if (StyleObj->TryGetBoolField(TEXT("bAllowOverhang"), bVal)) { Style.bAllowOverhang = bVal; }
		if (StyleObj->TryGetBoolField(TEXT("bClickThrough"), bVal)) { Style.bClickThrough = bVal; }
		FString FBStr;
		if (StyleObj->TryGetStringField(TEXT("FollowButtonElement"), FBStr))
		{
			FBStr.TrimStartAndEndInline();
			Style.FollowButtonElement = FBStr.IsEmpty() ? NAME_None : FName(*FBStr);
			if (!Style.FollowButtonElement.IsNone())
			{
				Style.bClickThrough = true;
			}
		}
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
		if (StyleObj->HasField(TEXT("SliceMargin")) && !UIForgeMCPPrivate::JsonToMarginStrict(StyleObj->TryGetField(TEXT("SliceMargin")), Style.SliceMargin, 0.0f, 0.49f, TEXT("SliceMargin"), OutError)) { return false; }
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
		if (bSetFO)
		{
			Style.FontObject = NewFontObj;
			if (!IsValid(NewFontObj) && !StyleObj->HasField(TEXT("TypefaceName")))
			{
				Style.TypefaceName = NAME_None;
			}
		}
		if (StyleObj->HasField(TEXT("TypefaceName")))
		{
			const TSharedPtr<FJsonValue> TFVal = StyleObj->TryGetField(TEXT("TypefaceName"));
			if (!TFVal.IsValid() || TFVal->Type != EJson::String) { OutError = TEXT("Field 'TypefaceName' must be a string."); return false; }
			const FString TFStr = TFVal->AsString();
			if (!TFStr.IsEmpty() && !UIForgeMCPPrivate::IsValidIdentifierName(TFStr)) { OutError = TEXT("Invalid 'TypefaceName'."); return false; }
			Style.TypefaceName = TFStr.IsEmpty() ? NAME_None : FName(*TFStr);
		}
		if (bSetFM) { Style.FontMaterial = NewFontMat; }
		if (StyleObj->HasField(TEXT("ShadowOffset")) && !UIForgeMCPPrivate::JsonToVector2DStrict(StyleObj->TryGetField(TEXT("ShadowOffset")), Style.ShadowOffset, -32.0f, 32.0f, TEXT("ShadowOffset"), OutError)) { return false; }
		if (StyleObj->HasField(TEXT("ShadowColor")) && !UIForgeMCPPrivate::JsonToColorStrict(StyleObj->TryGetField(TEXT("ShadowColor")), TEXT("ShadowColor"), Style.ShadowColor, OutError)) { return false; }
		if (StyleObj->TryGetBoolField(TEXT("bOverrideJustification"), bVal)) { Style.bOverrideJustification = bVal; }
		if (StyleObj->TryGetStringField(TEXT("TextJustification"), StrVal))
		{
			TEnumAsByte<ETextJustify::Type> Justify;
			if (!UIForgeMCPPrivate::StringToTextJustify(StrVal, Justify)) { OutError = TEXT("Invalid 'TextJustification'."); return false; }
			Style.TextJustification = Justify;
		}
		auto ReadStrictBoolField = [&OutError](const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, const FString& DisplayKey, bool& OutVal, bool& bOutPresent) -> bool
		{
			bOutPresent = false;
			if (!Obj->HasField(Key)) { return true; }
			const TSharedPtr<FJsonValue> Field = Obj->TryGetField(Key);
			if (!Field.IsValid() || Field->Type != EJson::Boolean)
			{
				OutError = FString::Printf(TEXT("Field '%s' must be a boolean."), *DisplayKey);
				return false;
			}
			OutVal = Field->AsBool();
			bOutPresent = true;
			return true;
		};
		bool bPresent = false;
		if (!ReadStrictBoolField(StyleObj, TEXT("bOverrideTextShadow"), TEXT("bOverrideTextShadow"), bVal, bPresent)) { return false; }
		if (bPresent) { Style.bOverrideTextShadow = bVal; }
		if (!ReadStrictBoolField(StyleObj, TEXT("bOverrideAutoWrapText"), TEXT("bOverrideAutoWrapText"), bVal, bPresent)) { return false; }
		if (bPresent) { Style.bOverrideAutoWrapText = bVal; }
		if (!ReadStrictBoolField(StyleObj, TEXT("bAutoWrapText"), TEXT("bAutoWrapText"), bVal, bPresent)) { return false; }
		if (bPresent) { Style.bAutoWrapText = bVal; }
		if (!ReadStrictBoolField(StyleObj, TEXT("bAutoShrinkText"), TEXT("bAutoShrinkText"), bVal, bPresent)) { return false; }
		if (bPresent) { Style.bAutoShrinkText = bVal; }

		// Interactive Controls (USlider & UEditableTextBox)
		if (!ReadStrictBoolField(StyleObj, TEXT("bEnableSliderActiveFill"), TEXT("bEnableSliderActiveFill"), bVal, bPresent)) { return false; }
		if (bPresent) { Style.bEnableSliderActiveFill = bVal; }
		if (StyleObj->HasField(TEXT("SliderFillColor")) && !UIForgeMCPPrivate::JsonToColorStrict(StyleObj->TryGetField(TEXT("SliderFillColor")), TEXT("SliderFillColor"), Style.SliderFillColor, OutError)) { return false; }
		if (StyleObj->HasField(TEXT("LinkedValueTextElement")))
		{
			const TSharedPtr<FJsonValue> LVVal = StyleObj->TryGetField(TEXT("LinkedValueTextElement"));
			if (!LVVal.IsValid() || LVVal->Type != EJson::String) { OutError = TEXT("Field 'LinkedValueTextElement' must be a string."); return false; }
			const FString LVStr = LVVal->AsString().TrimStartAndEnd();
			if (!LVStr.IsEmpty() && !UIForgeMCPPrivate::IsValidIdentifierName(LVStr)) { OutError = TEXT("Invalid 'LinkedValueTextElement'."); return false; }
			Style.LinkedValueTextElement = LVStr.IsEmpty() ? NAME_None : FName(*LVStr);
		}
		auto ReadStrictFiniteFloat = [&OutError](const TSharedPtr<FJsonObject>& Obj, const TCHAR* Key, float MinV, float MaxV, float& OutVal) -> bool
		{
			if (!Obj->HasField(Key)) { return true; }
			const TSharedPtr<FJsonValue> Val = Obj->TryGetField(Key);
			if (!Val.IsValid() || Val->Type != EJson::Number)
			{
				OutError = FString::Printf(TEXT("Field '%s' must be a number."), Key);
				return false;
			}
			const double Num = Val->AsNumber();
			if (!FMath::IsFinite(Num) || Num < static_cast<double>(MinV) || Num > static_cast<double>(MaxV))
			{
				OutError = FString::Printf(TEXT("Field '%s' must be a finite number between %.2f and %.2f."), Key, MinV, MaxV);
				return false;
			}
			OutVal = static_cast<float>(Num);
			return true;
		};
		if (StyleObj->HasField(TEXT("SliderValueFormat")))
		{
			const TSharedPtr<FJsonValue> FmtVal = StyleObj->TryGetField(TEXT("SliderValueFormat"));
			if (!FmtVal.IsValid() || FmtVal->Type != EJson::String)
			{
				OutError = TEXT("Field 'SliderValueFormat' must be a string.");
				return false;
			}
			Style.SliderValueFormat = FmtVal->AsString().Left(64);
		}
		if (!ReadStrictFiniteFloat(StyleObj, TEXT("SliderFillHeight"), 0.0f, 64.0f, Style.SliderFillHeight)) { return false; }
		if (!ReadStrictFiniteFloat(StyleObj, TEXT("SliderFillInset"), -1.0f, 256.0f, Style.SliderFillInset)) { return false; }
		if (!ReadStrictFiniteFloat(StyleObj, TEXT("SliderFillOffsetY"), -64.0f, 64.0f, Style.SliderFillOffsetY)) { return false; }
		if (!ReadStrictFiniteFloat(StyleObj, TEXT("SliderFillCornerRadius"), 0.0f, 32.0f, Style.SliderFillCornerRadius)) { return false; }
		if (!ReadStrictFiniteFloat(StyleObj, TEXT("SliderThumbScale"), 0.25f, 3.0f, Style.SliderThumbScale)) { return false; }
		if (!ReadStrictFiniteFloat(StyleObj, TEXT("SliderTravelStart"), -1.0f, 256.0f, Style.SliderTravelStart)) { return false; }
		if (!ReadStrictFiniteFloat(StyleObj, TEXT("SliderTravelEnd"), -1.0f, 256.0f, Style.SliderTravelEnd)) { return false; }
		if (StyleObj->HasField(TEXT("InputTextPadding")))
		{
			FVector2D PadVec = Style.InputTextPadding;
			if (!UIForgeMCPPrivate::JsonToVector2DStrict(StyleObj->TryGetField(TEXT("InputTextPadding")), PadVec, -1.0f, 256.0f, TEXT("InputTextPadding"), OutError)) { return false; }
			if (PadVec.Y > 128.0f)
			{
				OutError = TEXT("Field 'InputTextPadding.y' must be between -1.00 and 128.00.");
				return false;
			}
			Style.InputTextPadding = PadVec;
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
			if (NSObj->TryGetNumberField(TEXT("border_scale"), NumVal)) { Style.NineSliceBorderScale = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.NineSliceBorderScale, 0.05f, 2.0f); }
		}
		if (StyleObj->TryGetNumberField(TEXT("NineSliceBorderScale"), NumVal))    { Style.NineSliceBorderScale = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.NineSliceBorderScale, 0.05f, 2.0f); }
		if (StyleObj->TryGetNumberField(TEXT("nine_slice_border_scale"), NumVal)) { Style.NineSliceBorderScale = UIForgeMCPPrivate::SanitizeFiniteClamp(NumVal, Style.NineSliceBorderScale, 0.05f, 2.0f); }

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
			if (!ReadStrictBoolField(AccObj, TEXT("bOverrideAutoWrapText"), TEXT("accessibility.bOverrideAutoWrapText"), bVal, bPresent)) { return false; }
			if (bPresent) { Style.bOverrideAutoWrapText = bVal; }
			if (!ReadStrictBoolField(AccObj, TEXT("bAutoWrapText"), TEXT("accessibility.bAutoWrapText"), bVal, bPresent)) { return false; }
			if (bPresent) { Style.bAutoWrapText = bVal; }
			if (!ReadStrictBoolField(AccObj, TEXT("bAutoShrinkText"), TEXT("accessibility.bAutoShrinkText"), bVal, bPresent)) { return false; }
			if (bPresent) { Style.bAutoShrinkText = bVal; }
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
		if (LObj->TryGetBoolField(TEXT("bIsOverlayEffect"), bVal)) { TargetLayer->bIsOverlayEffect = bVal; }
		const TSharedPtr<FJsonValue> OverlayPadField = LObj->HasField(TEXT("OverlayPadding"))
			? LObj->TryGetField(TEXT("OverlayPadding"))
			: LObj->TryGetField(TEXT("overlay_padding"));
		if (OverlayPadField.IsValid() && !UIForgeMCPPrivate::JsonToVector2DStrict(OverlayPadField, TargetLayer->OverlayPadding, -256.0f, 512.0f, TEXT("OverlayPadding"), OutError))
		{
			return false;
		}
		{
			bool bPresent = false;
			float TmpNum = 0.0f;
			if (!UIForgeMCPPrivate::TryGetFiniteNumberStrict(LObj, TEXT("OverlayScale"), 0.05f, 16.0f, bPresent, TmpNum, OutError)) { return false; }
			if (bPresent) { TargetLayer->OverlayScale = TmpNum; }
			if (!UIForgeMCPPrivate::TryGetFiniteNumberStrict(LObj, TEXT("OverlayFeather"), 0.0f, 1.0f, bPresent, TmpNum, OutError)) { return false; }
			if (bPresent) { TargetLayer->OverlayFeather = TmpNum; }
			if (!UIForgeMCPPrivate::TryGetFiniteNumberStrict(LObj, TEXT("OverlayCornerRadius"), 0.0f, 0.5f, bPresent, TmpNum, OutError)) { return false; }
			if (bPresent) { TargetLayer->OverlayCornerRadius = TmpNum; }
			if (!UIForgeMCPPrivate::TryGetFiniteNumberStrict(LObj, TEXT("corner_radius"), 0.0f, 0.5f, bPresent, TmpNum, OutError)) { return false; }
			if (bPresent) { TargetLayer->OverlayCornerRadius = TmpNum; }
		}
		if (LObj->HasField(TEXT("OverlayColor")) && !UIForgeMCPPrivate::JsonToColor(LObj->TryGetField(TEXT("OverlayColor")), TargetLayer->OverlayColor)) { OutError = TEXT("Invalid FX layer 'OverlayColor'."); return false; }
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
		bool bClearMaterials = false;
		Op.Payload->TryGetBoolField(TEXT("clear_materials"), bClearMaterials);
		FString Summary;
		if (!FUIForgePresetCatalog::ApplyQuickPresetToStyle(Style, FName(*PresetId), Summary, bClearMaterials))
		{
			OutError = Summary;
			return false;
		}
		return true;
	}

	if (Op.OpType == TEXT("apply_overlay_preset"))
	{
		FString PresetId;
		Op.Payload->TryGetStringField(TEXT("preset_id"), PresetId);
		const FName PresetFName(*PresetId);
		if (FUIForgePresetCatalog::ApplyOverlayFXPresetToStyle(Style, PresetFName))
		{
			return true;
		}
		TArray<FUIForgeCustomOverlayPreset> CustomPresets;
		if (FUIForgePresetCatalog::LoadCustomOverlayPresets(CustomPresets))
		{
			for (const FUIForgeCustomOverlayPreset& P : CustomPresets)
			{
				if (P.PresetId == PresetFName)
				{
					if (!FUIForgePresetCatalog::ApplyCustomOverlayPresetToStyle(Style, P))
					{
						OutError = FString::Printf(TEXT("Failed to apply custom overlay preset '%s' (missing/invalid MD_UI material or max 16 FX layers reached)."), *PresetId);
						return false;
					}
					return true;
				}
			}
		}
		OutError = FString::Printf(TEXT("Overlay preset '%s' not found or failed to load its MD_UI material."), *PresetId);
		return false;
	}

	if (Op.OpType == TEXT("apply_custom_motion_preset"))
	{
		FString PresetId;
		Op.Payload->TryGetStringField(TEXT("preset_id"), PresetId);
		const FName PresetFName(*PresetId);
		TArray<FUIForgeCustomMotionRecipe> CustomRecipes;
		if (FUIForgePresetCatalog::LoadCustomMotionPresets(CustomRecipes))
		{
			for (const FUIForgeCustomMotionRecipe& R : CustomRecipes)
			{
				if (R.PresetId == PresetFName)
				{
					if (!FUIForgePresetCatalog::ApplyCustomMotionPresetToStyle(Style, R))
					{
						OutError = FString::Printf(TEXT("Failed to apply custom motion preset '%s' (max 16 FX layers reached)."), *PresetId);
						return false;
					}
					return true;
				}
			}
		}
		OutError = FString::Printf(TEXT("Custom motion preset '%s' not found."), *PresetId);
		return false;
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

	LastAgentPollTimeSeconds = FPlatformTime::Seconds();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("plugin"), TEXT("UIForgeStudio"));
	Resp->SetStringField(TEXT("version"), TEXT("2.9.0"));
	Resp->SetStringField(TEXT("engine"), FString::Printf(TEXT("%d.%d"), ENGINE_MAJOR_VERSION, ENGINE_MINOR_VERSION));
	Resp->SetNumberField(TEXT("port"), BoundPort);
	Resp->SetBoolField(TEXT("agent_connected"), HasRecentAgentActivity(15.0));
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

	LastAgentPollTimeSeconds = FPlatformTime::Seconds();

	// Populate plugin asset caches once (zero per-request full AssetRegistry rescan unless ?refresh=1).
	bool bForceRefresh = false;
	if (const FString* RefreshParam = Request.QueryParams.Find(TEXT("refresh")))
	{
		bForceRefresh = RefreshParam->Equals(TEXT("1"), ESearchCase::IgnoreCase)
			|| RefreshParam->Equals(TEXT("true"), ESearchCase::IgnoreCase);
	}
	if (!bCatalogCacheValid || bForceRefresh)
	{
		FUIForgePresetCatalog::DiscoverMaterialsByScope(EUIForgeAssetScope::Plugin, CachedCatalogMaterials, 2000);
		FUIForgePresetCatalog::DiscoverTexturesByScope(EUIForgeAssetScope::Plugin, CachedCatalogTextures, 2000);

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
		MakeRoute(TEXT("GET"),  TEXT("/uiforge/v1/ping"),                        TEXT("Health check, plugin version, bound port, and pending batch status.")),
		MakeRoute(TEXT("GET"),  TEXT("/uiforge/v1/catalog"),                     TEXT("Compact discovery schema, cached plugin counts, presets, and sample MD_UI materials. Supports ?refresh=1.")),
		MakeRoute(TEXT("GET"),  TEXT("/uiforge/v1/themes"),                      TEXT("List all UUIForgeThemeDataAsset assets in /UIForgeStudio and /Game.")),
		MakeRoute(TEXT("GET"),  TEXT("/uiforge/v1/materials"),                   TEXT("List discovered MD_UI materials by scope (plugin|project|all) with limit/offset pagination.")),
		MakeRoute(TEXT("GET"),  TEXT("/uiforge/v1/textures"),                    TEXT("List discovered Texture2D assets by scope (plugin|project|all) with limit/offset pagination.")),
		MakeRoute(TEXT("GET"),  TEXT("/uiforge/v1/pending_batch"),               TEXT("Inspect currently staged dry-run batch id, theme path, and pending operations.")),
		MakeRoute(TEXT("GET"),  TEXT("/uiforge/v1/presets"),                     TEXT("List MD_UI materials with scalar/vector params plus quick presets.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/inspect_theme"),               TEXT("Return full theme settings, groups, and per-element styles.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/scan_widget"),                 TEXT("Discover widgets (leaves, containers, inputs) with slot metadata via FUIForgeWidgetTreeHelper; optionally seed theme.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/set_element_style"),           TEXT("Update one element style (supports nine_slice_px, material_fx, audio, accessibility, dry_run).")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/remove_element_style"),        TEXT("Remove an element style entry from a theme (optional prune_empty_groups, dry_run).")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/set_global_settings"),         TEXT("Update theme-wide animation, juice, sprite preference, and fallback materials.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/save_theme"),                  TEXT("Save the modified theme UPackage to disk.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/add_fx_layer"),                TEXT("Add or update a stackable FX animation layer on an element (max 16).")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/remove_fx_layer"),             TEXT("Remove a named FX layer from an element.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/clear_fx_layers"),             TEXT("Remove all FX layers from an element.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/apply_quick_preset"),          TEXT("Apply a built-in quick preset or custom motion recipe to an element (optional clear_materials on None).")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/apply_overlay_preset"),        TEXT("Apply a built-in or custom overlay/aura preset to an element.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/apply_custom_motion_preset"),  TEXT("Apply a custom motion recipe preset to an element.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/batch"),                       TEXT("Validate and apply or stage (dry_run=true) up to 256 ops in one FScopedTransaction.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/commit_batch"),                TEXT("Commit the currently staged dry-run batch atomically.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/rollback_batch"),              TEXT("Discard the currently staged dry-run batch without modifying assets.")),
		MakeRoute(TEXT("GET"),  TEXT("/uiforge/v1/presets/motion"),              TEXT("Return built-in + custom agent motion recipes and pending generation requests.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/presets/motion"),              TEXT("Validate and upsert custom motion preset JSON into Saved/UIForgeStudio/CustomMotionPresets.json.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/presets/motion/request"),      TEXT("Queue a motion preset request and return a self-contained agent prompt.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/presets/motion/delete"),       TEXT("Delete a custom motion preset by preset_id.")),
		MakeRoute(TEXT("GET"),  TEXT("/uiforge/v1/presets/overlay"),             TEXT("Return built-in 11 + custom agent overlay/aura presets and pending generation requests.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/presets/overlay"),             TEXT("Validate and upsert custom overlay preset JSON into Saved/UIForgeStudio/CustomOverlayPresets.json.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/presets/overlay/request"),     TEXT("Queue an overlay preset request and return a self-contained agent prompt.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/presets/overlay/delete"),      TEXT("Delete a custom overlay preset by preset_id.")),
		MakeRoute(TEXT("GET"),  TEXT("/uiforge/v1/projects"),                    TEXT("List UI project folders under /Game/UI/ with screens, default themes, and variant names.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/projects/create"),             TEXT("Create a new UI project folder scaffold under /Game/UI/.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/projects/duplicate_variant"),  TEXT("Duplicate an existing UI project's themes into a named variant subfolder.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/audit/checklist"),             TEXT("Run the 7-point Pro UI Checklist audit on a WBP_* and optional theme.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/audit/contrast"),              TEXT("Run WCAG 2.1 text contrast audit across a theme and optional WBP_*.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/audit/auto_fix_contrast"),     TEXT("Auto-apply outline legibility fixes for low-contrast text elements in a theme.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/audit/binding"),               TEXT("Run controller and element binding audit on a WBP_* and optional theme.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/wrap_safe_zone"),              TEXT("Wrap a mutable /Game/ WBP_* root widget in a USafeZone.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/inspect_widget_tree"),         TEXT("Return full recursive WidgetTree hierarchy with slot metadata.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/add_widget"),                  TEXT("Construct a UMG widget inside a mutable /Game/ WBP_* via FUIForgeWidgetTreeHelper.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/remove_widget"),               TEXT("Remove a widget (and descendants) from a mutable /Game/ WBP_* via FUIForgeWidgetTreeHelper.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/duplicate_widget"),            TEXT("Duplicate a widget (and descendants) inside a mutable /Game/ WBP_*.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/rename_widget"),               TEXT("Rename a widget in a mutable /Game/ WBP_* and update optional theme key.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/reparent_widget"),             TEXT("Reparent a widget inside a mutable /Game/ WBP_* with optional slot spec.")),
		MakeRoute(TEXT("POST"), TEXT("/uiforge/v1/save_widget"),                 TEXT("Save a mutable /Game/ WBP_* package to disk."))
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
		TEXT("enabled"), TEXT("left_px"), TEXT("top_px"), TEXT("right_px"), TEXT("bottom_px"), TEXT("border_scale")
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
		TEXT("DoubleTapCooldownSec"), TEXT("bOverrideAutoWrapText"), TEXT("bAutoWrapText"), TEXT("bAutoShrinkText")
	}));
	SchemaObj->SetArrayField(TEXT("sprites"), MakeStringArray({
		TEXT("IdleSprite"), TEXT("HoveredSprite"), TEXT("PressedSprite"), TEXT("DisabledSprite"),
		TEXT("ActiveSprite"), TEXT("ActiveHoveredSprite"), TEXT("ActivePressedSprite"), TEXT("ActiveDisabledSprite")
	}));
	SchemaObj->SetArrayField(TEXT("text"), MakeStringArray({
		TEXT("bOverrideText"), TEXT("TextOverride"), TEXT("bOverrideTextColor"), TEXT("TextColor"),
		TEXT("bOverrideFontSize"), TEXT("FontSize"), TEXT("bOverrideTextOutline"), TEXT("OutlineSize"),
		TEXT("OutlineColor"), TEXT("FontObject"), TEXT("TypefaceName"), TEXT("FontMaterial"),
		TEXT("bOverrideTextShadow"), TEXT("ShadowOffset"), TEXT("ShadowColor"),
		TEXT("bOverrideJustification"), TEXT("TextJustification"),
		TEXT("bOverrideAutoWrapText"), TEXT("bAutoWrapText"), TEXT("bAutoShrinkText")
	}));
	SchemaObj->SetArrayField(TEXT("color_state"), MakeStringArray({
		TEXT("TintColor"), TEXT("HueShift"), TEXT("Saturation"), TEXT("Brightness"), TEXT("bLocked")
	}));
	SchemaObj->SetArrayField(TEXT("interactive_controls"), MakeStringArray({
		TEXT("bEnableSliderActiveFill"), TEXT("SliderFillColor"), TEXT("LinkedValueTextElement"), TEXT("SliderValueFormat"),
		TEXT("SliderFillHeight"), TEXT("SliderFillInset"), TEXT("SliderFillOffsetY"), TEXT("SliderFillCornerRadius"),
		TEXT("SliderThumbScale"), TEXT("SliderTravelStart"), TEXT("SliderTravelEnd"), TEXT("InputTextPadding")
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
	Resp->SetStringField(TEXT("version"), TEXT("2.9.0"));
	Resp->SetStringField(TEXT("engine"), FString::Printf(TEXT("%d.%d"), ENGINE_MAJOR_VERSION, ENGINE_MINOR_VERSION));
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
	SettingsObj->SetStringField(TEXT("GenrePack"), FUIForgePresetCatalog::GenrePackToEnumString(Theme->GenrePack));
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
	SettingsObj->SetBoolField(TEXT("bEnableUIAudio"), Theme->bEnableUIAudio);
	SettingsObj->SetNumberField(TEXT("UIAudioVolume"), Theme->UIAudioVolume);
	SettingsObj->SetNumberField(TEXT("UIAudioPitchJitter"), Theme->UIAudioPitchJitter);
	SettingsObj->SetStringField(TEXT("ScreenMusic"), UIForgeMCPPrivate::AssetPathOrEmpty(Theme->ScreenMusic));
	SettingsObj->SetBoolField(TEXT("bLoopScreenMusic"), Theme->bLoopScreenMusic);
	SettingsObj->SetNumberField(TEXT("ScreenMusicVolume"), Theme->ScreenMusicVolume);
	SettingsObj->SetNumberField(TEXT("ScreenMusicFadeSec"), Theme->ScreenMusicFadeSec);
	SettingsObj->SetStringField(TEXT("ScreenOpenSound"), UIForgeMCPPrivate::AssetPathOrEmpty(Theme->ScreenOpenSound));
	SettingsObj->SetStringField(TEXT("ScreenCloseSound"), UIForgeMCPPrivate::AssetPathOrEmpty(Theme->ScreenCloseSound));
	SettingsObj->SetStringField(TEXT("DefaultHoverSound"), UIForgeMCPPrivate::AssetPathOrEmpty(Theme->DefaultHoverSound));
	SettingsObj->SetStringField(TEXT("DefaultClickSound"), UIForgeMCPPrivate::AssetPathOrEmpty(Theme->DefaultClickSound));
	SettingsObj->SetStringField(TEXT("DefaultToggleSound"), UIForgeMCPPrivate::AssetPathOrEmpty(Theme->DefaultToggleSound));
	SettingsObj->SetStringField(TEXT("DefaultSliderTickSound"), UIForgeMCPPrivate::AssetPathOrEmpty(Theme->DefaultSliderTickSound));
	SettingsObj->SetStringField(TEXT("DefaultLockedSound"), UIForgeMCPPrivate::AssetPathOrEmpty(Theme->DefaultLockedSound));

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
	if (bHasThemePath)
	{
		FString MutableErr;
		if (!IsAllowedMutableThemePath(Body, ThemePath, MutableErr))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, MutableErr);
			return true;
		}
	}

	FString GroupNameStr = TEXT("Default");
	if (Body->TryGetStringField(TEXT("group_name"), GroupNameStr) && !GroupNameStr.IsEmpty())
	{
		if (!UIForgeMCPPrivate::IsValidGroupName(GroupNameStr))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid 'group_name'. Use <=128 ASCII alphanumeric, '_', '-', '.', '&', or space characters."));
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
		if (!ThemePath.StartsWith(TEXT("/UIForgeStudio/")) && !FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Target theme asset must belong to a mutable non-transient /Game/ package."));
			return true;
		}
	}

	TSharedPtr<FJsonObject> ScanJson;
	FString ScanErr;
	if (!FUIForgeWidgetTreeHelper::ScanWidgetElements(WidgetBP, ScanJson, ScanErr) || !ScanJson.IsValid())
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::ServerError, ScanErr.IsEmpty() ? TEXT("Failed to scan WidgetBlueprint.") : ScanErr);
		return true;
	}

	TArray<FName> SeedNames;
	const TArray<TSharedPtr<FJsonValue>>* ElemArr = nullptr;
	if (ScanJson->TryGetArrayField(TEXT("elements"), ElemArr) && ElemArr)
	{
		for (const TSharedPtr<FJsonValue>& Val : *ElemArr)
		{
			if (!Val.IsValid() || Val->Type != EJson::Object) { continue; }
			const TSharedPtr<FJsonObject>& ItemObj = Val->AsObject();
			bool bIsContainer = false;
			ItemObj->TryGetBoolField(TEXT("is_container"), bIsContainer);
			if (bIsContainer) { continue; }
			FString NameStr;
			if (ItemObj->TryGetStringField(TEXT("name"), NameStr) && !NameStr.IsEmpty())
			{
				SeedNames.AddUnique(FName(*NameStr));
			}
		}
	}

	if (IsValid(Theme) && SeedNames.Num() > 0)
	{
		{
			FScopedTransaction Transaction(NSLOCTEXT("UIForgeStudio", "MCPScanWidget", "UI Forge MCP: Scan Widget Into Theme"));
			Theme->Modify();

			for (const FName& ElemName : SeedNames)
			{
				Theme->FindOrAddElementStyle(GroupName, ElemName);
			}

			Theme->MarkPackageDirty();
		}
		Theme->OnThemeChanged.Broadcast(Theme);
	}

	int32 Count = 0;
	double CountNum = 0.0;
	if (ScanJson->TryGetNumberField(TEXT("count"), CountNum))
	{
		Count = FMath::RoundToInt(CountNum);
	}

	AppendLog(TEXT("/uiforge/v1/scan_widget"), TEXT("200"), FString::Printf(TEXT("%s (%d widgets)"), *WidgetBP->GetName(), Count));
	OnBridgeStateChanged.Broadcast();

	ScanJson->SetBoolField(TEXT("ok"), true);
	ScanJson->SetStringField(TEXT("widget_path"), WidgetBP->GetPathName());
	if (IsValid(Theme))
	{
		ScanJson->SetStringField(TEXT("updated_theme"), Theme->GetPathName());
		ScanJson->SetStringField(TEXT("group_name"), GroupName.ToString());
		ScanJson->SetNumberField(TEXT("seeded_count"), SeedNames.Num());
	}
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, ScanJson);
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
	FString MutableErr;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsAllowedMutableThemePath(Body, ThemePath, MutableErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, MutableErr.IsEmpty() ? TEXT("Invalid or missing 'theme_path'.") : MutableErr);
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}
	if (!ThemePath.StartsWith(TEXT("/UIForgeStudio/")) && !FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Target theme asset must belong to a mutable non-transient /Game/ package."));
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

	bool bApplied = false;
	{
		UIForgeMCPPrivate::FThemeBackup Backup;
		Backup.Capture(Theme);
		FScopedTransaction Transaction(NSLOCTEXT("UIForgeStudio", "MCPSetElementStyle", "UI Forge MCP: Set Element Style"));
		Theme->Modify();
		if (!ApplyValidatedOpToTheme(Theme, Op, ValErr))
		{
			Backup.Restore(Theme);
			Transaction.Cancel();
		}
		else
		{
			Theme->MarkPackageDirty();
			bApplied = true;
		}
	}
	if (!bApplied)
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}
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
	FString MutableErr;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsAllowedMutableThemePath(Body, ThemePath, MutableErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, MutableErr.IsEmpty() ? TEXT("Invalid or missing 'theme_path'.") : MutableErr);
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}
	if (!ThemePath.StartsWith(TEXT("/UIForgeStudio/")) && !FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Target theme asset must belong to a mutable non-transient /Game/ package."));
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

	bool bApplied = false;
	{
		UIForgeMCPPrivate::FThemeBackup Backup;
		Backup.Capture(Theme);
		FScopedTransaction Transaction(NSLOCTEXT("UIForgeStudio", "MCPSetGlobalSettings", "UI Forge MCP: Set Global Theme Settings"));
		Theme->Modify();
		if (!ApplyValidatedOpToTheme(Theme, Op, ValErr))
		{
			Backup.Restore(Theme);
			Transaction.Cancel();
		}
		else
		{
			Theme->MarkPackageDirty();
			bApplied = true;
		}
	}
	if (!bApplied)
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}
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
	FString MutableErr;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsAllowedMutableThemePath(Body, ThemePath, MutableErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, MutableErr.IsEmpty() ? TEXT("Invalid or missing 'theme_path'.") : MutableErr);
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}
	if (!ThemePath.StartsWith(TEXT("/UIForgeStudio/")) && !FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Target theme asset must belong to a mutable non-transient /Game/ package."));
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
	FString MutableErr;
	if (!IsAllowedMutableThemePath(Body, ThemePath, MutableErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, MutableErr);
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
	if (!ThemePath.StartsWith(TEXT("/UIForgeStudio/")) && !FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Target theme asset must belong to a mutable non-transient /Game/ package."));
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
		if (!Op.ElementName.IsEmpty() && Op.OpType == TEXT("remove_element_style"))
		{
			SimulatedFXLayers.FindOrAdd(FName(*Op.ElementName)).Reset();
		}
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

	bool bBatchOk = true;
	FString BatchFailMsg;
	{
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
				BatchFailMsg = FString::Printf(TEXT("Op[%d] failed: %s"), Idx, *ApplyErr);
				bBatchOk = false;
				break;
			}
		}
		if (bBatchOk)
		{
			Theme->MarkPackageDirty();
		}
	}
	if (!bBatchOk)
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::ServerError, BatchFailMsg);
		return true;
	}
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

	bool bAllowPluginContent = false;
	if (Request.Body.Num() > 0)
	{
		TSharedPtr<FJsonObject> Body;
		FString ParseErr;
		if (!ParseJsonBody(Request, Body, ParseErr))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ParseErr);
			return true;
		}
		if (Body->HasField(TEXT("allow_plugin_content")))
		{
			if (!Body->TryGetBoolField(TEXT("allow_plugin_content"), bAllowPluginContent))
			{
				SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Field 'allow_plugin_content' must be a boolean."));
				return true;
			}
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
	if (!CommitPendingBatch(CommitErr, AppliedCount, bAllowPluginContent))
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
	FString MutableErr;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsAllowedMutableThemePath(Body, ThemePath, MutableErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, MutableErr.IsEmpty() ? TEXT("Invalid or missing 'theme_path'.") : MutableErr);
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}
	if (!ThemePath.StartsWith(TEXT("/UIForgeStudio/")) && !FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Target theme asset must belong to a mutable non-transient /Game/ package."));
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

	bool bApplied = false;
	{
		UIForgeMCPPrivate::FThemeBackup Backup;
		Backup.Capture(Theme);
		FScopedTransaction Transaction(NSLOCTEXT("UIForgeStudio", "MCPAddFXLayer", "UI Forge MCP: Add FX Layer"));
		Theme->Modify();
		if (!ApplyValidatedOpToTheme(Theme, Op, ValErr))
		{
			Backup.Restore(Theme);
			Transaction.Cancel();
		}
		else
		{
			Theme->MarkPackageDirty();
			bApplied = true;
		}
	}
	if (!bApplied)
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}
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
	FString MutableErr;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsAllowedMutableThemePath(Body, ThemePath, MutableErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, MutableErr.IsEmpty() ? TEXT("Invalid or missing 'theme_path'.") : MutableErr);
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}
	if (!ThemePath.StartsWith(TEXT("/UIForgeStudio/")) && !FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Target theme asset must belong to a mutable non-transient /Game/ package."));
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

	bool bApplied = false;
	{
		UIForgeMCPPrivate::FThemeBackup Backup;
		Backup.Capture(Theme);
		FScopedTransaction Transaction(NSLOCTEXT("UIForgeStudio", "MCPRemoveFXLayer", "UI Forge MCP: Remove FX Layer"));
		Theme->Modify();
		if (!ApplyValidatedOpToTheme(Theme, Op, ValErr))
		{
			Backup.Restore(Theme);
			Transaction.Cancel();
		}
		else
		{
			Theme->MarkPackageDirty();
			bApplied = true;
		}
	}
	if (!bApplied)
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}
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
	FString MutableErr;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsAllowedMutableThemePath(Body, ThemePath, MutableErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, MutableErr.IsEmpty() ? TEXT("Invalid or missing 'theme_path'.") : MutableErr);
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}
	if (!ThemePath.StartsWith(TEXT("/UIForgeStudio/")) && !FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Target theme asset must belong to a mutable non-transient /Game/ package."));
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

	bool bApplied = false;
	{
		UIForgeMCPPrivate::FThemeBackup Backup;
		Backup.Capture(Theme);
		FScopedTransaction Transaction(NSLOCTEXT("UIForgeStudio", "MCPApplyQuickPreset", "UI Forge MCP: Apply Quick Preset"));
		Theme->Modify();
		if (!ApplyValidatedOpToTheme(Theme, Op, ValErr))
		{
			Backup.Restore(Theme);
			Transaction.Cancel();
		}
		else
		{
			Theme->MarkPackageDirty();
			bApplied = true;
		}
	}
	if (!bApplied)
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}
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

	LastAgentPollTimeSeconds = FPlatformTime::Seconds();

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
	const bool bMotionPresetsLoaded = FUIForgePresetCatalog::LoadCustomMotionPresets(CustomRecipes);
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
		if (!Req.ElementName.IsEmpty())
		{
			RObj->SetStringField(TEXT("element_name"), Req.ElementName);
		}
		if (!Req.ThemePath.IsEmpty())
		{
			RObj->SetStringField(TEXT("theme_path"), Req.ThemePath);
		}
		PendingArr.Add(MakeShared<FJsonValueObject>(RObj));
	}

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetArrayField(TEXT("built_in"), BuiltInArr);
	Resp->SetArrayField(TEXT("custom"), CustomArr);
	Resp->SetArrayField(TEXT("pending_requests"), PendingArr);
	if (!bMotionPresetsLoaded)
	{
		Resp->SetStringField(TEXT("load_error"), FString::Printf(TEXT("Failed to load custom motion presets from %s (file may be unreadable or corrupt JSON)."), *FUIForgePresetCatalog::GetCustomMotionPresetsFilePath()));
	}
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

	FString ElementName;
	Body->TryGetStringField(TEXT("element_name"), ElementName);
	ElementName = ElementName.TrimStartAndEnd();
	if (!ElementName.IsEmpty() && !UIForgeMCPPrivate::IsValidIdentifierName(ElementName))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid 'element_name'."));
		return true;
	}

	FString ThemePath;
	if (Body->TryGetStringField(TEXT("theme_path"), ThemePath))
	{
		ThemePath = ThemePath.TrimStartAndEnd();
		if (!ThemePath.IsEmpty() && !IsSafeContentAssetPath(ThemePath))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid 'theme_path'."));
			return true;
		}
	}

	FString RequestId;
	FString FullPrompt;
	EnqueueMotionRequest(Prompt, Count, RequestId, FullPrompt, ElementName, ThemePath);

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("request_id"), RequestId);
	Resp->SetNumberField(TEXT("count"), Count);
	if (!ElementName.IsEmpty())
	{
		Resp->SetStringField(TEXT("element_name"), ElementName);
	}
	if (!ThemePath.IsEmpty())
	{
		Resp->SetStringField(TEXT("theme_path"), ThemePath);
	}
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

	LastAgentPollTimeSeconds = FPlatformTime::Seconds();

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

	int32 ClearedRequests = 0;
	FString TargetReqId;
	if (RawBody.TrimStartAndEnd().StartsWith(TEXT("{")))
	{
		TSharedPtr<FJsonObject> RootObj;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(RawBody);
		if (FJsonSerializer::Deserialize(Reader, RootObj) && RootObj.IsValid())
		{
			RootObj->TryGetStringField(TEXT("request_id"), TargetReqId);
		}
	}
	if (TargetReqId.IsEmpty())
	{
		if (const FString* QReq = Request.QueryParams.Find(TEXT("request_id")))
		{
			TargetReqId = *QReq;
		}
	}
	if (!TargetReqId.IsEmpty() && !TargetReqId.Equals(TEXT("all"), ESearchCase::IgnoreCase))
	{
		ClearedRequests = PendingMotionRequests.RemoveAll([&TargetReqId](const FUIForgeMotionRequest& Req)
		{
			return Req.RequestId == TargetReqId;
		});
	}
	else
	{
		ClearedRequests = PendingMotionRequests.Num();
		PendingMotionRequests.Reset();
	}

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

	LastAgentPollTimeSeconds = FPlatformTime::Seconds();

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
	const bool bOverlayPresetsLoaded = FUIForgePresetCatalog::LoadCustomOverlayPresets(CustomPresets);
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
		if (!Req.ElementName.IsEmpty())
		{
			RObj->SetStringField(TEXT("element_name"), Req.ElementName);
		}
		if (!Req.ThemePath.IsEmpty())
		{
			RObj->SetStringField(TEXT("theme_path"), Req.ThemePath);
		}
		PendingArr.Add(MakeShared<FJsonValueObject>(RObj));
	}

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetArrayField(TEXT("built_in"), BuiltInArr);
	Resp->SetArrayField(TEXT("custom"), CustomArr);
	Resp->SetArrayField(TEXT("pending_requests"), PendingArr);
	if (!bOverlayPresetsLoaded)
	{
		Resp->SetStringField(TEXT("load_error"), FString::Printf(TEXT("Failed to load custom overlay presets from %s (file may be unreadable or corrupt JSON)."), *FUIForgePresetCatalog::GetCustomOverlayPresetsFilePath()));
	}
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

	FString ElementName;
	Body->TryGetStringField(TEXT("element_name"), ElementName);
	ElementName = ElementName.TrimStartAndEnd();
	if (!ElementName.IsEmpty() && !UIForgeMCPPrivate::IsValidIdentifierName(ElementName))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid 'element_name'."));
		return true;
	}

	FString ThemePath;
	if (Body->TryGetStringField(TEXT("theme_path"), ThemePath))
	{
		ThemePath = ThemePath.TrimStartAndEnd();
		if (!ThemePath.IsEmpty() && !IsSafeContentAssetPath(ThemePath))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid 'theme_path'."));
			return true;
		}
	}

	FString RequestId;
	FString FullPrompt;
	EnqueueOverlayRequest(Prompt, Count, RequestId, FullPrompt, ElementName, ThemePath);

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("request_id"), RequestId);
	Resp->SetNumberField(TEXT("count"), Count);
	if (!ElementName.IsEmpty())
	{
		Resp->SetStringField(TEXT("element_name"), ElementName);
	}
	if (!ThemePath.IsEmpty())
	{
		Resp->SetStringField(TEXT("theme_path"), ThemePath);
	}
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

	LastAgentPollTimeSeconds = FPlatformTime::Seconds();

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

	int32 ClearedRequests = 0;
	FString TargetReqId;
	if (RawBody.TrimStartAndEnd().StartsWith(TEXT("{")))
	{
		TSharedPtr<FJsonObject> RootObj;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(RawBody);
		if (FJsonSerializer::Deserialize(Reader, RootObj) && RootObj.IsValid())
		{
			RootObj->TryGetStringField(TEXT("request_id"), TargetReqId);
		}
	}
	if (TargetReqId.IsEmpty())
	{
		if (const FString* QReq = Request.QueryParams.Find(TEXT("request_id")))
		{
			TargetReqId = *QReq;
		}
	}
	if (!TargetReqId.IsEmpty() && !TargetReqId.Equals(TEXT("all"), ESearchCase::IgnoreCase))
	{
		ClearedRequests = PendingOverlayRequests.RemoveAll([&TargetReqId](const FUIForgeMotionRequest& Req)
		{
			return Req.RequestId == TargetReqId;
		});
	}
	else
	{
		ClearedRequests = PendingOverlayRequests.Num();
		PendingOverlayRequests.Reset();
	}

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

namespace UIForgeMCPCRUDPrivate
{
	EHttpServerResponseCodes HttpStatusFromHint(int32 Hint)
	{
		if (Hint == 404) { return EHttpServerResponseCodes::NotFound; }
		if (Hint >= 500) { return EHttpServerResponseCodes::ServerError; }
		if (Hint >= 400) { return EHttpServerResponseCodes::BadRequest; }
		return EHttpServerResponseCodes::Ok;
	}

	bool ParseScopeParam(const FHttpServerRequest& Request, EUIForgeAssetScope& OutScope, FString& OutError)
	{
		OutScope = EUIForgeAssetScope::Plugin;
		if (const FString* ScopeStr = Request.QueryParams.Find(TEXT("scope")))
		{
			if (ScopeStr->Equals(TEXT("plugin"), ESearchCase::IgnoreCase)) { OutScope = EUIForgeAssetScope::Plugin; return true; }
			if (ScopeStr->Equals(TEXT("project"), ESearchCase::IgnoreCase)) { OutScope = EUIForgeAssetScope::Project; return true; }
			if (ScopeStr->Equals(TEXT("all"), ESearchCase::IgnoreCase)) { OutScope = EUIForgeAssetScope::All; return true; }
			OutError = FString::Printf(TEXT("Invalid scope '%s'. Expected plugin, project, or all."), **ScopeStr);
			return false;
		}
		return true;
	}

	TSharedPtr<FJsonObject> BuildAssetListResponse(const TArray<FString>& AllPaths, const FHttpServerRequest& Request, const TCHAR* ArrayKey)
	{
		int32 Limit = 200;
		int32 Offset = 0;
		if (const FString* LimitStr = Request.QueryParams.Find(TEXT("limit")))
		{
			Limit = FMath::Clamp(FCString::Atoi(**LimitStr), 1, 2000);
		}
		if (const FString* OffsetStr = Request.QueryParams.Find(TEXT("offset")))
		{
			Offset = FMath::Max(0, FCString::Atoi(**OffsetStr));
		}

		TArray<TSharedPtr<FJsonValue>> SliceArr;
		const int32 EndIdx = FMath::Min(AllPaths.Num(), Offset + Limit);
		for (int32 i = Offset; i < EndIdx; ++i)
		{
			SliceArr.Add(MakeShared<FJsonValueString>(AllPaths[i]));
		}

		TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
		Resp->SetBoolField(TEXT("ok"), true);
		Resp->SetNumberField(TEXT("total"), AllPaths.Num());
		Resp->SetNumberField(TEXT("offset"), Offset);
		Resp->SetNumberField(TEXT("limit"), Limit);
		Resp->SetNumberField(TEXT("count"), SliceArr.Num());
		Resp->SetArrayField(ArrayKey, SliceArr);
		return Resp;
	}

	bool ParseSlotSpecFromJson(const TSharedPtr<FJsonObject>& Body, FUIForgeWidgetSlotSpec& OutSpec, FString& OutError)
	{
		if (!Body.IsValid())
		{
			return true;
		}

		FString ParentNameStr;
		if (Body->TryGetStringField(TEXT("parent_name"), ParentNameStr) && !ParentNameStr.IsEmpty())
		{
			if (!UIForgeMCPPrivate::IsValidIdentifierName(ParentNameStr))
			{
				OutError = FString::Printf(TEXT("Invalid 'parent_name': '%s'."), *ParentNameStr);
				return false;
			}
			OutSpec.ParentName = ParentNameStr;
		}

		FString AnchorStr;
		if (Body->HasField(TEXT("anchor")))
		{
			if (!Body->TryGetStringField(TEXT("anchor"), AnchorStr))
			{
				OutError = TEXT("Field 'anchor' must be a string.");
				return false;
			}
			EUIForgeAnchorPreset Preset = EUIForgeAnchorPreset::TopLeft;
			if (!FUIForgeWidgetTreeHelper::ParseAnchorPreset(AnchorStr, Preset))
			{
				OutError = FString::Printf(TEXT("Invalid 'anchor': '%s'."), *AnchorStr);
				return false;
			}
			OutSpec.AnchorPreset = Preset;
			if (Preset == EUIForgeAnchorPreset::StretchFill)
			{
				OutSpec.bStretchFill = true;
			}
		}

		bool bPresent = false;
		float FVal = 0.0f;
		if (!UIForgeMCPPrivate::TryGetFiniteNumberStrict(Body, TEXT("x"), -4000.0f, 4000.0f, bPresent, FVal, OutError)) { return false; }
		if (bPresent) { OutSpec.PosX = FVal; }
		if (!UIForgeMCPPrivate::TryGetFiniteNumberStrict(Body, TEXT("y"), -4000.0f, 4000.0f, bPresent, FVal, OutError)) { return false; }
		if (bPresent) { OutSpec.PosY = FVal; }
		if (!UIForgeMCPPrivate::TryGetFiniteNumberStrict(Body, TEXT("width"), 8.0f, 4096.0f, bPresent, FVal, OutError)) { return false; }
		if (bPresent) { OutSpec.Width = FVal; }
		if (!UIForgeMCPPrivate::TryGetFiniteNumberStrict(Body, TEXT("height"), 8.0f, 4096.0f, bPresent, FVal, OutError)) { return false; }
		if (bPresent) { OutSpec.Height = FVal; }
		if (!UIForgeMCPPrivate::TryGetFiniteNumberStrict(Body, TEXT("z_order"), -100.0f, 1000.0f, bPresent, FVal, OutError)) { return false; }
		if (bPresent) { OutSpec.ZOrder = FMath::RoundToInt(FVal); }

		if (Body->HasField(TEXT("padding")))
		{
			FMargin PadMargin(0.0f);
			if (!UIForgeMCPPrivate::JsonToMarginStrict(Body->TryGetField(TEXT("padding")), PadMargin, -256.0f, 512.0f, TEXT("padding"), OutError))
			{
				return false;
			}
			OutSpec.Padding = PadMargin;
		}

		bool bBoolVal = false;
		if (Body->TryGetBoolField(TEXT("visible"), bBoolVal)) { OutSpec.bVisible = bBoolVal; }
		if (Body->TryGetBoolField(TEXT("auto_size"), bBoolVal)) { OutSpec.bAutoSize = bBoolVal; }

		FString TextVal;
		if (Body->TryGetStringField(TEXT("text"), TextVal))
		{
			OutSpec.Text = TextVal.Left(512);
		}
		if (!UIForgeMCPPrivate::TryGetFiniteNumberStrict(Body, TEXT("font_size"), 6.0f, 140.0f, bPresent, FVal, OutError)) { return false; }
		if (bPresent) { OutSpec.FontSize = FMath::RoundToInt(FVal); }
		if (!UIForgeMCPPrivate::TryGetFiniteNumberStrict(Body, TEXT("percent"), 0.0f, 1.0f, bPresent, FVal, OutError)) { return false; }
		if (bPresent) { OutSpec.Percent = FVal; }

		if (Body->HasField(TEXT("text_color")))
		{
			FLinearColor Color = FLinearColor::White;
			if (!UIForgeMCPPrivate::JsonToColor(Body->TryGetField(TEXT("text_color")), Color))
			{
				OutError = TEXT("Invalid 'text_color'; expected {r,g,b,a} or [r,g,b(,a)].");
				return false;
			}
			OutSpec.TextColor = Color;
		}
		if (Body->HasField(TEXT("fill_color")))
		{
			FLinearColor Color = FLinearColor::White;
			if (!UIForgeMCPPrivate::JsonToColor(Body->TryGetField(TEXT("fill_color")), Color))
			{
				OutError = TEXT("Invalid 'fill_color'; expected {r,g,b,a} or [r,g,b(,a)].");
				return false;
			}
			OutSpec.FillColor = Color;
		}

		return true;
	}

	TSharedPtr<FJsonObject> BuildCRUDResponse(UWidgetBlueprint* WidgetBP, const FUIForgeWidgetCRUDResult& Res)
	{
		TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
		Resp->SetBoolField(TEXT("ok"), Res.bOk);
		if (IsValid(WidgetBP))
		{
			Resp->SetStringField(TEXT("widget_path"), WidgetBP->GetPathName());
		}
		if (!Res.ElementName.IsNone())
		{
			Resp->SetStringField(TEXT("element_name"), Res.ElementName.ToString());
		}
		if (!Res.LabelElementName.IsNone())
		{
			Resp->SetStringField(TEXT("label_element_name"), Res.LabelElementName.ToString());
		}
		if (Res.RemovedNames.Num() > 0)
		{
			TArray<TSharedPtr<FJsonValue>> Arr;
			for (const FName& N : Res.RemovedNames) { Arr.Add(MakeShared<FJsonValueString>(N.ToString())); }
			Resp->SetArrayField(TEXT("removed_names"), Arr);
			Resp->SetNumberField(TEXT("removed_count"), Res.RemovedNames.Num());
		}
		if (!Res.SavedFile.IsEmpty())
		{
			Resp->SetStringField(TEXT("saved_file"), Res.SavedFile);
		}
		if (Res.CompileErrors.Num() > 0)
		{
			TArray<TSharedPtr<FJsonValue>> ErrArr;
			for (const FString& E : Res.CompileErrors) { ErrArr.Add(MakeShared<FJsonValueString>(E)); }
			Resp->SetArrayField(TEXT("compile_errors"), ErrArr);
		}
		return Resp;
	}
}

bool UUIForgeMCPEditorSubsystem::HandleListMaterials(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	EUIForgeAssetScope Scope = EUIForgeAssetScope::Plugin;
	FString ScopeErr;
	if (!UIForgeMCPCRUDPrivate::ParseScopeParam(Request, Scope, ScopeErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ScopeErr);
		return true;
	}

	TArray<FString> Paths;
	FUIForgePresetCatalog::DiscoverMaterialsByScope(Scope, Paths, 2000);
	TSharedPtr<FJsonObject> Resp = UIForgeMCPCRUDPrivate::BuildAssetListResponse(Paths, Request, TEXT("materials"));
	AppendLog(TEXT("/uiforge/v1/materials"), TEXT("200"), FString::Printf(TEXT("%d materials"), Paths.Num()));
	OnBridgeStateChanged.Broadcast();
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleListTextures(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	EUIForgeAssetScope Scope = EUIForgeAssetScope::Plugin;
	FString ScopeErr;
	if (!UIForgeMCPCRUDPrivate::ParseScopeParam(Request, Scope, ScopeErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ScopeErr);
		return true;
	}

	TArray<FString> Paths;
	FUIForgePresetCatalog::DiscoverTexturesByScope(Scope, Paths, 2000);
	TSharedPtr<FJsonObject> Resp = UIForgeMCPCRUDPrivate::BuildAssetListResponse(Paths, Request, TEXT("textures"));
	AppendLog(TEXT("/uiforge/v1/textures"), TEXT("200"), FString::Printf(TEXT("%d textures"), Paths.Num()));
	OnBridgeStateChanged.Broadcast();
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleGetPendingBatch(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!GuardLoopbackAndLog(Request, OnComplete))
	{
		return true;
	}

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetBoolField(TEXT("has_pending_batch"), HasPendingBatch());
	Resp->SetStringField(TEXT("batch_id"), PendingBatchId);
	Resp->SetStringField(TEXT("theme_path"), PendingBatchThemePath);
	Resp->SetStringField(TEXT("transaction_name"), PendingBatchTransactionName);
	Resp->SetNumberField(TEXT("op_count"), PendingBatchOps.Num());

	TArray<TSharedPtr<FJsonValue>> OpsArr;
	for (const FUIForgePendingBatchOp& Op : PendingBatchOps)
	{
		TSharedPtr<FJsonObject> OObj = MakeShared<FJsonObject>();
		OObj->SetStringField(TEXT("op"), Op.OpType);
		OObj->SetStringField(TEXT("element_name"), Op.ElementName);
		OObj->SetStringField(TEXT("group_name"), Op.GroupName);
		OObj->SetStringField(TEXT("summary"), Op.Summary);
		OObj->SetStringField(TEXT("before"), Op.BeforeText);
		OObj->SetStringField(TEXT("after"), Op.AfterText);
		OpsArr.Add(MakeShared<FJsonValueObject>(OObj));
	}
	Resp->SetArrayField(TEXT("ops"), OpsArr);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleClearFXLayers(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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
	FString MutableErr;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsAllowedMutableThemePath(Body, ThemePath, MutableErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, MutableErr.IsEmpty() ? TEXT("Invalid or missing 'theme_path'.") : MutableErr);
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}
	if (!ThemePath.StartsWith(TEXT("/UIForgeStudio/")) && !FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Target theme asset must belong to a mutable non-transient /Game/ package."));
		return true;
	}

	Body->SetStringField(TEXT("op"), TEXT("clear_fx_layers"));
	FUIForgePendingBatchOp Op;
	FString ValErr;
	if (!ValidateAndBuildOp(Theme, Body, Op, ValErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}

	if (IsDryRunRequested(Request, Body))
	{
		StageSinglePendingOp(Theme->GetPathName(), TEXT("UI Forge MCP: Clear FX Layers"), Op);
		TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
		Resp->SetBoolField(TEXT("ok"), true);
		Resp->SetBoolField(TEXT("dry_run"), true);
		Resp->SetStringField(TEXT("batch_id"), PendingBatchId);
		Resp->SetStringField(TEXT("summary"), Op.Summary);
		SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
		return true;
	}

	bool bApplied = false;
	{
		UIForgeMCPPrivate::FThemeBackup Backup;
		Backup.Capture(Theme);
		FScopedTransaction Transaction(NSLOCTEXT("UIForgeStudio", "MCPClearFXLayers", "UI Forge MCP: Clear FX Layers"));
		Theme->Modify();
		if (!ApplyValidatedOpToTheme(Theme, Op, ValErr))
		{
			Backup.Restore(Theme);
			Transaction.Cancel();
		}
		else
		{
			Theme->MarkPackageDirty();
			bApplied = true;
		}
	}
	if (!bApplied)
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}

	Theme->OnThemeChanged.Broadcast(Theme);
	AppendLog(TEXT("/uiforge/v1/clear_fx_layers"), TEXT("200"), Op.Summary);
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("theme_path"), Theme->GetPathName());
	Resp->SetStringField(TEXT("element_name"), Op.ElementName);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleApplyOverlayPreset(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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
	FString MutableErr;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsAllowedMutableThemePath(Body, ThemePath, MutableErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, MutableErr.IsEmpty() ? TEXT("Invalid or missing 'theme_path'.") : MutableErr);
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}
	if (!ThemePath.StartsWith(TEXT("/UIForgeStudio/")) && !FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Target theme asset must belong to a mutable non-transient /Game/ package."));
		return true;
	}

	Body->SetStringField(TEXT("op"), TEXT("apply_overlay_preset"));
	FUIForgePendingBatchOp Op;
	FString ValErr;
	if (!ValidateAndBuildOp(Theme, Body, Op, ValErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}

	if (IsDryRunRequested(Request, Body))
	{
		StageSinglePendingOp(Theme->GetPathName(), TEXT("UI Forge MCP: Apply Overlay Preset"), Op);
		TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
		Resp->SetBoolField(TEXT("ok"), true);
		Resp->SetBoolField(TEXT("dry_run"), true);
		Resp->SetStringField(TEXT("batch_id"), PendingBatchId);
		Resp->SetStringField(TEXT("summary"), Op.Summary);
		SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
		return true;
	}

	bool bApplied = false;
	{
		UIForgeMCPPrivate::FThemeBackup Backup;
		Backup.Capture(Theme);
		FScopedTransaction Transaction(NSLOCTEXT("UIForgeStudio", "MCPApplyOverlayPreset", "UI Forge MCP: Apply Overlay Preset"));
		Theme->Modify();
		if (!ApplyValidatedOpToTheme(Theme, Op, ValErr))
		{
			Backup.Restore(Theme);
			Transaction.Cancel();
		}
		else
		{
			Theme->MarkPackageDirty();
			bApplied = true;
		}
	}
	if (!bApplied)
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}

	Theme->OnThemeChanged.Broadcast(Theme);
	AppendLog(TEXT("/uiforge/v1/apply_overlay_preset"), TEXT("200"), Op.Summary);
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

bool UUIForgeMCPEditorSubsystem::HandleApplyCustomMotionPreset(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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
	FString MutableErr;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsAllowedMutableThemePath(Body, ThemePath, MutableErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, MutableErr.IsEmpty() ? TEXT("Invalid or missing 'theme_path'.") : MutableErr);
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}
	if (!ThemePath.StartsWith(TEXT("/UIForgeStudio/")) && !FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Target theme asset must belong to a mutable non-transient /Game/ package."));
		return true;
	}

	Body->SetStringField(TEXT("op"), TEXT("apply_custom_motion_preset"));
	FUIForgePendingBatchOp Op;
	FString ValErr;
	if (!ValidateAndBuildOp(Theme, Body, Op, ValErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}

	if (IsDryRunRequested(Request, Body))
	{
		StageSinglePendingOp(Theme->GetPathName(), TEXT("UI Forge MCP: Apply Custom Motion Preset"), Op);
		TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
		Resp->SetBoolField(TEXT("ok"), true);
		Resp->SetBoolField(TEXT("dry_run"), true);
		Resp->SetStringField(TEXT("batch_id"), PendingBatchId);
		Resp->SetStringField(TEXT("summary"), Op.Summary);
		SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
		return true;
	}

	bool bApplied = false;
	{
		UIForgeMCPPrivate::FThemeBackup Backup;
		Backup.Capture(Theme);
		FScopedTransaction Transaction(NSLOCTEXT("UIForgeStudio", "MCPApplyCustomMotionPreset", "UI Forge MCP: Apply Custom Motion Preset"));
		Theme->Modify();
		if (!ApplyValidatedOpToTheme(Theme, Op, ValErr))
		{
			Backup.Restore(Theme);
			Transaction.Cancel();
		}
		else
		{
			Theme->MarkPackageDirty();
			bApplied = true;
		}
	}
	if (!bApplied)
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}

	Theme->OnThemeChanged.Broadcast(Theme);
	AppendLog(TEXT("/uiforge/v1/apply_custom_motion_preset"), TEXT("200"), Op.Summary);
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

bool UUIForgeMCPEditorSubsystem::HandleRemoveElementStyle(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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
	FString MutableErr;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsAllowedMutableThemePath(Body, ThemePath, MutableErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, MutableErr.IsEmpty() ? TEXT("Invalid or missing 'theme_path'.") : MutableErr);
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}
	if (!ThemePath.StartsWith(TEXT("/UIForgeStudio/")) && !FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Target theme asset must belong to a mutable non-transient /Game/ package."));
		return true;
	}

	Body->SetStringField(TEXT("op"), TEXT("remove_element_style"));
	FUIForgePendingBatchOp Op;
	FString ValErr;
	if (!ValidateAndBuildOp(Theme, Body, Op, ValErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}

	if (IsDryRunRequested(Request, Body))
	{
		StageSinglePendingOp(Theme->GetPathName(), TEXT("UI Forge MCP: Remove Element Style"), Op);
		TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
		Resp->SetBoolField(TEXT("ok"), true);
		Resp->SetBoolField(TEXT("dry_run"), true);
		Resp->SetStringField(TEXT("batch_id"), PendingBatchId);
		Resp->SetStringField(TEXT("summary"), Op.Summary);
		SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
		return true;
	}

	bool bApplied = false;
	{
		UIForgeMCPPrivate::FThemeBackup Backup;
		Backup.Capture(Theme);
		FScopedTransaction Transaction(NSLOCTEXT("UIForgeStudio", "MCPRemoveElementStyle", "UI Forge MCP: Remove Element Style"));
		Theme->Modify();
		if (!ApplyValidatedOpToTheme(Theme, Op, ValErr))
		{
			Backup.Restore(Theme);
			Transaction.Cancel();
		}
		else
		{
			Theme->MarkPackageDirty();
			bApplied = true;
		}
	}
	if (!bApplied)
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, ValErr);
		return true;
	}

	Theme->OnThemeChanged.Broadcast(Theme);
	AppendLog(TEXT("/uiforge/v1/remove_element_style"), TEXT("200"), Op.Summary);
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("theme_path"), Theme->GetPathName());
	Resp->SetStringField(TEXT("element_name"), Op.ElementName);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleDeleteMotionPreset(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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

	FString PresetId;
	if (!Body->TryGetStringField(TEXT("preset_id"), PresetId) || !UIForgeMCPPrivate::IsValidIdentifierName(PresetId))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'preset_id'."));
		return true;
	}

	FString DelErr;
	if (!FUIForgePresetCatalog::DeleteCustomMotionPreset(FName(*PresetId), DelErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, DelErr.IsEmpty() ? TEXT("Motion preset not found.") : DelErr);
		return true;
	}

	AppendLog(TEXT("/uiforge/v1/presets/motion/delete"), TEXT("200"), PresetId);
	OnBridgeStateChanged.Broadcast();
	OnCustomMotionPresetsChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("deleted_preset_id"), PresetId);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleDeleteOverlayPreset(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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

	FString PresetId;
	if (!Body->TryGetStringField(TEXT("preset_id"), PresetId) || !UIForgeMCPPrivate::IsValidIdentifierName(PresetId))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'preset_id'."));
		return true;
	}

	FString DelErr;
	if (!FUIForgePresetCatalog::DeleteCustomOverlayPreset(FName(*PresetId), DelErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, DelErr.IsEmpty() ? TEXT("Overlay preset not found.") : DelErr);
		return true;
	}

	AppendLog(TEXT("/uiforge/v1/presets/overlay/delete"), TEXT("200"), PresetId);
	OnBridgeStateChanged.Broadcast();
	OnCustomOverlayPresetsChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("deleted_preset_id"), PresetId);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleCreateProject(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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

	FString ProjectName;
	if (!Body->TryGetStringField(TEXT("project_name"), ProjectName) || ProjectName.TrimStartAndEnd().IsEmpty())
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'project_name'."));
		return true;
	}

	FString RootPath;
	FString Err;
	if (!FUIForgePresetCatalog::CreateUIProject(ProjectName, RootPath, Err))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, Err.IsEmpty() ? TEXT("Failed to create UI project.") : Err);
		return true;
	}

	AppendLog(TEXT("/uiforge/v1/projects/create"), TEXT("200"), RootPath);
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("project_name"), ProjectName);
	Resp->SetStringField(TEXT("root_path"), RootPath);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleDuplicateProjectVariant(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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

	FString SourcePath;
	FString VariantName;
	if (!Body->TryGetStringField(TEXT("source_project_path"), SourcePath) || !SourcePath.StartsWith(TEXT("/Game/")))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'source_project_path'. Must start with /Game/."));
		return true;
	}
	if (!Body->TryGetStringField(TEXT("variant_name"), VariantName) || VariantName.TrimStartAndEnd().IsEmpty())
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'variant_name'."));
		return true;
	}

	int32 CopiedCount = 0;
	FString VariantFolder;
	FString Err;
	if (!FUIForgePresetCatalog::DuplicateProjectAsVariant(SourcePath, VariantName, CopiedCount, VariantFolder, Err))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, Err.IsEmpty() ? TEXT("Failed to duplicate project variant.") : Err);
		return true;
	}

	AppendLog(TEXT("/uiforge/v1/projects/duplicate_variant"), TEXT("200"),
		FString::Printf(TEXT("%s (%d asset(s))"), *VariantFolder, CopiedCount));
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("source_project_path"), SourcePath);
	Resp->SetStringField(TEXT("variant_name"), VariantName);
	Resp->SetStringField(TEXT("variant_folder"), VariantFolder);
	Resp->SetNumberField(TEXT("copied_count"), CopiedCount);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleAuditChecklist(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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

	UWidgetBlueprint* WidgetBP = LoadObject<UWidgetBlueprint>(nullptr, *NormalizeObjectPath(WidgetPath));
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("WidgetBlueprint or WidgetTree not found: %s"), *WidgetPath));
		return true;
	}

	UUIForgeThemeDataAsset* Theme = nullptr;
	FString ThemePath;
	if (Body->TryGetStringField(TEXT("theme_path"), ThemePath) && !ThemePath.IsEmpty())
	{
		if (!IsSafeContentAssetPath(ThemePath))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid 'theme_path'."));
			return true;
		}
		Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
		if (!IsValid(Theme))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
			return true;
		}
	}

	const FUIForgeProChecklistReport Report = FUIForgeProChecklistAnalyzer::Analyze(WidgetBP, WidgetBP->WidgetTree, Theme);

	TArray<TSharedPtr<FJsonValue>> ItemsArr;
	for (const FUIForgeChecklistItem& Item : Report.Items)
	{
		TSharedPtr<FJsonObject> IObj = MakeShared<FJsonObject>();
		IObj->SetBoolField(TEXT("passed"), Item.bPassed);
		IObj->SetStringField(TEXT("title"), Item.Title);
		IObj->SetStringField(TEXT("detail"), Item.Detail);
		TArray<TSharedPtr<FJsonValue>> OffArr;
		for (const FName& N : Item.OffendingElements) { OffArr.Add(MakeShared<FJsonValueString>(N.ToString())); }
		IObj->SetArrayField(TEXT("offending_elements"), OffArr);
		ItemsArr.Add(MakeShared<FJsonValueObject>(IObj));
	}

	AppendLog(TEXT("/uiforge/v1/audit/checklist"), TEXT("200"),
		FString::Printf(TEXT("%s (%d/%d passed)"), *WidgetBP->GetName(), Report.PassCount, Report.TotalChecks));
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("widget_path"), WidgetBP->GetPathName());
	if (IsValid(Theme)) { Resp->SetStringField(TEXT("theme_path"), Theme->GetPathName()); }
	Resp->SetNumberField(TEXT("pass_count"), Report.PassCount);
	Resp->SetNumberField(TEXT("total_checks"), Report.TotalChecks);
	Resp->SetArrayField(TEXT("items"), ItemsArr);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleAuditContrast(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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

	UWidgetTree* LiveTree = nullptr;
	FString WidgetPath;
	if (Body->TryGetStringField(TEXT("widget_path"), WidgetPath) && !WidgetPath.IsEmpty())
	{
		if (!IsSafeContentAssetPath(WidgetPath))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid 'widget_path'."));
			return true;
		}
		if (UWidgetBlueprint* WidgetBP = LoadObject<UWidgetBlueprint>(nullptr, *NormalizeObjectPath(WidgetPath)))
		{
			LiveTree = WidgetBP->WidgetTree;
		}
	}

	TArray<FUIForgeContrastResult> Results;
	int32 LowCount = 0;
	FUIForgeContrastAnalyzer::AnalyzeAllTextElements(Theme, LiveTree, Results, LowCount);

	TArray<TSharedPtr<FJsonValue>> ResArr;
	for (const FUIForgeContrastResult& R : Results)
	{
		TSharedPtr<FJsonObject> RObj = MakeShared<FJsonObject>();
		RObj->SetStringField(TEXT("element_name"), R.ElementName.ToString());
		RObj->SetObjectField(TEXT("text_color"), UIForgeMCPPrivate::ColorToJson(R.TextColor));
		RObj->SetObjectField(TEXT("estimated_bg_color"), UIForgeMCPPrivate::ColorToJson(R.EstimatedBgColor));
		RObj->SetNumberField(TEXT("font_size"), R.FontSize);
		RObj->SetNumberField(TEXT("contrast_ratio"), R.ContrastRatio);
		RObj->SetNumberField(TEXT("required_ratio"), R.RequiredRatio);
		RObj->SetBoolField(TEXT("has_outline"), R.bHasOutline);
		RObj->SetBoolField(TEXT("has_fx_glow_bump"), R.bHasFXGlowBump);
		RObj->SetBoolField(TEXT("is_low_contrast"), R.bIsLowContrast);
		RObj->SetStringField(TEXT("summary"), R.Summary);
		ResArr.Add(MakeShared<FJsonValueObject>(RObj));
	}

	AppendLog(TEXT("/uiforge/v1/audit/contrast"), TEXT("200"),
		FString::Printf(TEXT("%s (%d elements, %d low)"), *Theme->GetName(), Results.Num(), LowCount));
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("theme_path"), Theme->GetPathName());
	Resp->SetNumberField(TEXT("count"), Results.Num());
	Resp->SetNumberField(TEXT("low_contrast_count"), LowCount);
	Resp->SetArrayField(TEXT("results"), ResArr);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleAuditAutoFixContrast(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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
	FString MutableErr;
	if (!Body->TryGetStringField(TEXT("theme_path"), ThemePath) || !IsAllowedMutableThemePath(Body, ThemePath, MutableErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, MutableErr.IsEmpty() ? TEXT("Invalid or missing 'theme_path'.") : MutableErr);
		return true;
	}

	UUIForgeThemeDataAsset* Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
	if (!IsValid(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
		return true;
	}
	if (!ThemePath.StartsWith(TEXT("/UIForgeStudio/")) && !FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Target theme asset must belong to a mutable non-transient /Game/ package."));
		return true;
	}

	UWidgetTree* LiveTree = nullptr;
	FString WidgetPath;
	if (Body->TryGetStringField(TEXT("widget_path"), WidgetPath) && !WidgetPath.IsEmpty())
	{
		if (!IsSafeContentAssetPath(WidgetPath))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid 'widget_path'."));
			return true;
		}
		if (UWidgetBlueprint* WidgetBP = LoadObject<UWidgetBlueprint>(nullptr, *NormalizeObjectPath(WidgetPath)))
		{
			LiveTree = WidgetBP->WidgetTree;
		}
	}

	FString TargetElemStr;
	const bool bHasTarget = Body->TryGetStringField(TEXT("element_name"), TargetElemStr) && !TargetElemStr.IsEmpty();
	if (bHasTarget && !UIForgeMCPPrivate::IsValidIdentifierName(TargetElemStr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid 'element_name'."));
		return true;
	}

	TArray<FUIForgeContrastResult> Results;
	int32 LowCount = 0;
	FUIForgeContrastAnalyzer::AnalyzeAllTextElements(Theme, LiveTree, Results, LowCount);

	TArray<FName> FixedNames;
	{
		FScopedTransaction Tx(NSLOCTEXT("UIForgeStudio", "MCPAutoFixContrast", "UI Forge MCP: Auto-Fix Text Contrast"));
		Theme->Modify();
		for (const FUIForgeContrastResult& R : Results)
		{
			if (bHasTarget && !R.ElementName.ToString().Equals(TargetElemStr, ESearchCase::CaseSensitive))
			{
				continue;
			}
			if (!R.bIsLowContrast && !bHasTarget)
			{
				continue;
			}
			if (FUIForgeContrastAnalyzer::ApplyAutoOutlineFix(Theme, R.ElementName, R, /*bBroadcast=*/false))
			{
				FixedNames.Add(R.ElementName);
			}
		}

		if (FixedNames.Num() > 0)
		{
			Theme->MarkPackageDirty();
		}
		else
		{
			Tx.Cancel();
		}
	}

	if (FixedNames.Num() > 0)
	{
		Theme->OnThemeChanged.Broadcast(Theme);
	}

	AppendLog(TEXT("/uiforge/v1/audit/auto_fix_contrast"), TEXT("200"),
		FString::Printf(TEXT("%s (fixed %d element(s))"), *Theme->GetName(), FixedNames.Num()));
	OnBridgeStateChanged.Broadcast();

	TArray<TSharedPtr<FJsonValue>> FixedArr;
	for (const FName& N : FixedNames) { FixedArr.Add(MakeShared<FJsonValueString>(N.ToString())); }

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("theme_path"), Theme->GetPathName());
	Resp->SetNumberField(TEXT("fixed_count"), FixedNames.Num());
	Resp->SetArrayField(TEXT("fixed_elements"), FixedArr);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleAuditBinding(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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

	UWidgetBlueprint* WidgetBP = LoadObject<UWidgetBlueprint>(nullptr, *NormalizeObjectPath(WidgetPath));
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("WidgetBlueprint or WidgetTree not found: %s"), *WidgetPath));
		return true;
	}

	UUIForgeThemeDataAsset* Theme = nullptr;
	FString ThemePath;
	if (Body->TryGetStringField(TEXT("theme_path"), ThemePath) && !ThemePath.IsEmpty())
	{
		if (!IsSafeContentAssetPath(ThemePath))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid 'theme_path'."));
			return true;
		}
		Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
		if (!IsValid(Theme))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
			return true;
		}
	}

	const FUIForgeBindingReport Report = FUIForgeBindingAnalyzer::Analyze(WidgetBP, WidgetBP->WidgetTree, Theme);
	const TCHAR* StatusStr = TEXT("Unbound");
	if (Report.Status == EUIForgeBindingStatus::Bound) { StatusStr = TEXT("Bound"); }
	else if (Report.Status == EUIForgeBindingStatus::Partial) { StatusStr = TEXT("Partial"); }

	TArray<TSharedPtr<FJsonValue>> UnmappedArr;
	for (const FName& N : Report.UnmappedWidgetNames) { UnmappedArr.Add(MakeShared<FJsonValueString>(N.ToString())); }

	AppendLog(TEXT("/uiforge/v1/audit/binding"), TEXT("200"),
		FString::Printf(TEXT("%s (%s %d/%d)"), *WidgetBP->GetName(), StatusStr, Report.MappedCount, Report.TotalLeafCount));
	OnBridgeStateChanged.Broadcast();

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("widget_path"), WidgetBP->GetPathName());
	if (IsValid(Theme)) { Resp->SetStringField(TEXT("theme_path"), Theme->GetPathName()); }
	Resp->SetStringField(TEXT("status"), StatusStr);
	Resp->SetBoolField(TEXT("has_controller_reference"), Report.bHasControllerReference);
	Resp->SetNumberField(TEXT("mapped_count"), Report.MappedCount);
	Resp->SetNumberField(TEXT("total_leaf_count"), Report.TotalLeafCount);
	Resp->SetArrayField(TEXT("unmapped_widget_names"), UnmappedArr);
	Resp->SetStringField(TEXT("summary"), Report.SummaryText);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleWrapSafeZone(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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
	if (!Body->TryGetStringField(TEXT("widget_path"), WidgetPath)
		|| !IsSafeContentAssetPath(WidgetPath)
		|| !WidgetPath.StartsWith(TEXT("/Game/")))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
			TEXT("Invalid or read-only 'widget_path'. Only mutable /Game/... Widget Blueprints can be modified."));
		return true;
	}

	UWidgetBlueprint* WidgetBP = LoadObject<UWidgetBlueprint>(nullptr, *NormalizeObjectPath(WidgetPath));
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("WidgetBlueprint or WidgetTree not found: %s"), *WidgetPath));
		return true;
	}
	if (!FUIForgeWidgetTreeHelper::IsMutableGamePackage(WidgetBP))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
			TEXT("Target WidgetBlueprint must belong to a mutable non-transient /Game/ package."));
		return true;
	}

	FString Msg;
	if (!FUIForgeProChecklistAnalyzer::WrapWidgetBlueprintRootInSafeZone(WidgetBP, Msg))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, Msg);
		return true;
	}

	AppendLog(TEXT("/uiforge/v1/wrap_safe_zone"), TEXT("200"), Msg);
	OnBridgeStateChanged.Broadcast();
	OnWidgetTreeMutated.Broadcast(WidgetBP);

	TSharedPtr<FJsonObject> Resp = MakeShared<FJsonObject>();
	Resp->SetBoolField(TEXT("ok"), true);
	Resp->SetStringField(TEXT("widget_path"), WidgetBP->GetPathName());
	Resp->SetStringField(TEXT("message"), Msg);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleInspectWidgetTree(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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

	UWidgetBlueprint* WidgetBP = LoadObject<UWidgetBlueprint>(nullptr, *NormalizeObjectPath(WidgetPath));
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("WidgetBlueprint or WidgetTree not found: %s"), *WidgetPath));
		return true;
	}

	TSharedPtr<FJsonObject> TreeJson;
	FString Err;
	if (!FUIForgeWidgetTreeHelper::InspectWidgetTree(WidgetBP, TreeJson, Err) || !TreeJson.IsValid())
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::ServerError, Err.IsEmpty() ? TEXT("Failed to inspect WidgetTree.") : Err);
		return true;
	}

	AppendLog(TEXT("/uiforge/v1/inspect_widget_tree"), TEXT("200"), WidgetBP->GetName());
	OnBridgeStateChanged.Broadcast();

	TreeJson->SetBoolField(TEXT("ok"), true);
	TreeJson->SetStringField(TEXT("widget_path"), WidgetBP->GetPathName());
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, TreeJson);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleAddWidget(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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
	if (!Body->TryGetStringField(TEXT("widget_path"), WidgetPath)
		|| !IsSafeContentAssetPath(WidgetPath)
		|| !WidgetPath.StartsWith(TEXT("/Game/")))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
			TEXT("Invalid or read-only 'widget_path'. Only mutable /Game/... Widget Blueprints can be modified."));
		return true;
	}

	UWidgetBlueprint* WidgetBP = LoadObject<UWidgetBlueprint>(nullptr, *NormalizeObjectPath(WidgetPath));
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound,
			FString::Printf(TEXT("WidgetBlueprint or WidgetTree not found: %s"), *WidgetPath));
		return true;
	}
	if (!FUIForgeWidgetTreeHelper::IsMutableGamePackage(WidgetBP))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
			TEXT("Target WidgetBlueprint must belong to a mutable non-transient /Game/ package."));
		return true;
	}

	FString WidgetTypeStr;
	EUIForgeWidgetKind Kind = EUIForgeWidgetKind::Panel;
	if (!Body->TryGetStringField(TEXT("widget_type"), WidgetTypeStr)
		|| !FUIForgeWidgetTreeHelper::ParseWidgetKind(WidgetTypeStr, Kind))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
			TEXT("Invalid or missing 'widget_type'. Supported: Panel, Button, Text, Image, Bar, Overlay, HorizontalBox, VerticalBox, SizeBox, ScrollBox, Slider, CheckBox, TextInput."));
		return true;
	}

	FUIForgeWidgetSlotSpec Spec;
	FString SpecErr;
	if (!UIForgeMCPCRUDPrivate::ParseSlotSpecFromJson(Body, Spec, SpecErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, SpecErr);
		return true;
	}

	UUIForgeThemeDataAsset* Theme = nullptr;
	FString ThemePath;
	if (Body->TryGetStringField(TEXT("theme_path"), ThemePath) && !ThemePath.IsEmpty())
	{
		if (!IsSafeContentAssetPath(ThemePath) || !ThemePath.StartsWith(TEXT("/Game/")))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
				TEXT("Invalid or read-only 'theme_path'. Only mutable /Game/... theme assets can be modified."));
			return true;
		}
		Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
		if (!IsValid(Theme))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
			return true;
		}
		if (!FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
				TEXT("Target theme asset must belong to a mutable non-transient /Game/ package."));
			return true;
		}
	}

	FName GroupName = FUIForgeWidgetTreeHelper::GetDefaultSemanticGroup(Kind);
	FString CustomGroupStr;
	if (Body->TryGetStringField(TEXT("group_name"), CustomGroupStr) && !CustomGroupStr.IsEmpty())
	{
		if (!UIForgeMCPPrivate::IsValidGroupName(CustomGroupStr))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid 'group_name'."));
			return true;
		}
		GroupName = FName(*CustomGroupStr);
	}

	FString RequestedName;
	Body->TryGetStringField(TEXT("name"), RequestedName);

	// Pre-validate optional 'style' block before mutating the WidgetBlueprint.
	bool bHasStyleToApply = false;
	TSharedPtr<FJsonObject> StyleObj;
	if (Body->HasField(TEXT("style")))
	{
		const TSharedPtr<FJsonValue> StyleField = Body->TryGetField(TEXT("style"));
		if (StyleField.IsValid() && StyleField->Type != EJson::Null)
		{
			if (StyleField->Type != EJson::Object)
			{
				SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Field 'style' must be a JSON object."));
				return true;
			}
			if (!IsValid(Theme))
			{
				SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("'style' requires 'theme_path'."));
				return true;
			}
			StyleObj = StyleField->AsObject();
			TSharedPtr<FJsonObject> SynthOp = MakeShared<FJsonObject>();
			SynthOp->SetStringField(TEXT("op"), TEXT("set_element_style"));
			SynthOp->SetStringField(TEXT("group_name"), GroupName.ToString());
			SynthOp->SetStringField(TEXT("element_name"), RequestedName.IsEmpty() ? TEXT("__StyleValidationTmp") : RequestedName);
			SynthOp->SetObjectField(TEXT("style"), StyleObj);
			FUIForgePendingBatchOp DummyOp;
			FString StyleValErr;
			if (!ValidateAndBuildOp(Theme, SynthOp, DummyOp, StyleValErr))
			{
				SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, StyleValErr);
				return true;
			}
			bHasStyleToApply = true;
		}
	}

	const FUIForgeWidgetCRUDResult Res = FUIForgeWidgetTreeHelper::AddWidget(WidgetBP, Theme, GroupName, Kind, RequestedName, Spec);
	if (!Res.bOk)
	{
		SendJsonError(OnComplete, UIForgeMCPCRUDPrivate::HttpStatusFromHint(Res.HttpStatusHint), Res.Error);
		return true;
	}

	FString StyleApplyErr;
	bool bStyleOk = true;
	if (bHasStyleToApply && IsValid(Theme) && StyleObj.IsValid())
	{
		TSharedPtr<FJsonObject> StyleOpJson = MakeShared<FJsonObject>();
		StyleOpJson->SetStringField(TEXT("op"), TEXT("set_element_style"));
		StyleOpJson->SetStringField(TEXT("group_name"), GroupName.ToString());
		StyleOpJson->SetStringField(TEXT("element_name"), Res.ElementName.ToString());
		StyleOpJson->SetObjectField(TEXT("style"), StyleObj);
		FUIForgePendingBatchOp StyleOp;
		if (!ValidateAndBuildOp(Theme, StyleOpJson, StyleOp, StyleApplyErr))
		{
			bStyleOk = false;
		}
		else
		{
			UIForgeMCPPrivate::FThemeBackup Backup;
			Backup.Capture(Theme);
			{
				FScopedTransaction StyleTx(NSLOCTEXT("UIForgeStudio", "MCPAddWidgetStyle", "UI Forge MCP: Apply Added Widget Style"));
				Theme->Modify();
				if (!ApplyValidatedOpToTheme(Theme, StyleOp, StyleApplyErr))
				{
					Backup.Restore(Theme);
					StyleTx.Cancel();
					bStyleOk = false;
				}
				else
				{
					Theme->MarkPackageDirty();
				}
			}
		}

		if (!bStyleOk)
		{
			FUIForgeWidgetTreeHelper::RemoveWidget(WidgetBP, IsValid(Theme) ? Theme : nullptr, Res.ElementName);
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, StyleApplyErr);
			return true;
		}
	}

	if (IsValid(Theme))
	{
		Theme->OnThemeChanged.Broadcast(Theme);
	}

	LastAgentPollTimeSeconds = FPlatformTime::Seconds();
	AppendLog(TEXT("/uiforge/v1/add_widget"), TEXT("200"),
		FString::Printf(TEXT("Added %s (%s) to %s"), *Res.ElementName.ToString(), FUIForgeWidgetTreeHelper::WidgetKindToString(Kind), *WidgetBP->GetName()));
	OnBridgeStateChanged.Broadcast();
	OnWidgetTreeMutated.Broadcast(WidgetBP);

	TSharedPtr<FJsonObject> Resp = UIForgeMCPCRUDPrivate::BuildCRUDResponse(WidgetBP, Res);
	Resp->SetStringField(TEXT("widget_type"), FUIForgeWidgetTreeHelper::WidgetKindToString(Kind));
	Resp->SetBoolField(TEXT("theme_seeded"), IsValid(Theme));
	if (IsValid(Theme))
	{
		Resp->SetStringField(TEXT("theme_path"), Theme->GetPathName());
		Resp->SetStringField(TEXT("group_name"), GroupName.ToString());
	}
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleRemoveWidget(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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
	if (!Body->TryGetStringField(TEXT("widget_path"), WidgetPath)
		|| !IsSafeContentAssetPath(WidgetPath)
		|| !WidgetPath.StartsWith(TEXT("/Game/")))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
			TEXT("Invalid or read-only 'widget_path'. Only mutable /Game/... Widget Blueprints can be modified."));
		return true;
	}

	FString ElemStr;
	if (!Body->TryGetStringField(TEXT("element_name"), ElemStr) || !UIForgeMCPPrivate::IsValidIdentifierName(ElemStr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'element_name'."));
		return true;
	}

	UWidgetBlueprint* WidgetBP = LoadObject<UWidgetBlueprint>(nullptr, *NormalizeObjectPath(WidgetPath));
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound,
			FString::Printf(TEXT("WidgetBlueprint or WidgetTree not found: %s"), *WidgetPath));
		return true;
	}
	if (!FUIForgeWidgetTreeHelper::IsMutableGamePackage(WidgetBP))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
			TEXT("Target WidgetBlueprint must belong to a mutable non-transient /Game/ package."));
		return true;
	}

	UUIForgeThemeDataAsset* Theme = nullptr;
	FString ThemePath;
	if (Body->TryGetStringField(TEXT("theme_path"), ThemePath) && !ThemePath.IsEmpty())
	{
		if (!IsSafeContentAssetPath(ThemePath) || !ThemePath.StartsWith(TEXT("/Game/")))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
				TEXT("Invalid or read-only 'theme_path'. Only mutable /Game/... theme assets can be modified."));
			return true;
		}
		Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
		if (!IsValid(Theme))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
			return true;
		}
		if (!FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
				TEXT("Target theme asset must belong to a mutable non-transient /Game/ package."));
			return true;
		}
	}

	const FUIForgeWidgetCRUDResult Res = FUIForgeWidgetTreeHelper::RemoveWidget(WidgetBP, Theme, FName(*ElemStr));
	if (!Res.bOk)
	{
		SendJsonError(OnComplete, UIForgeMCPCRUDPrivate::HttpStatusFromHint(Res.HttpStatusHint), Res.Error);
		return true;
	}

	if (IsValid(Theme))
	{
		Theme->OnThemeChanged.Broadcast(Theme);
	}

	LastAgentPollTimeSeconds = FPlatformTime::Seconds();
	AppendLog(TEXT("/uiforge/v1/remove_widget"), TEXT("200"),
		FString::Printf(TEXT("Removed %s (%d widget(s)) from %s"), *ElemStr, Res.RemovedNames.Num(), *WidgetBP->GetName()));
	OnBridgeStateChanged.Broadcast();
	OnWidgetTreeMutated.Broadcast(WidgetBP);

	TSharedPtr<FJsonObject> Resp = UIForgeMCPCRUDPrivate::BuildCRUDResponse(WidgetBP, Res);
	Resp->SetBoolField(TEXT("theme_cleaned"), IsValid(Theme));
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleDuplicateWidget(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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
	if (!Body->TryGetStringField(TEXT("widget_path"), WidgetPath)
		|| !IsSafeContentAssetPath(WidgetPath)
		|| !WidgetPath.StartsWith(TEXT("/Game/")))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
			TEXT("Invalid or read-only 'widget_path'. Only mutable /Game/... Widget Blueprints can be modified."));
		return true;
	}

	FString ElemStr;
	if (!Body->TryGetStringField(TEXT("element_name"), ElemStr) || !UIForgeMCPPrivate::IsValidIdentifierName(ElemStr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'element_name'."));
		return true;
	}

	UWidgetBlueprint* WidgetBP = LoadObject<UWidgetBlueprint>(nullptr, *NormalizeObjectPath(WidgetPath));
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("WidgetBlueprint or WidgetTree not found: %s"), *WidgetPath));
		return true;
	}
	if (!FUIForgeWidgetTreeHelper::IsMutableGamePackage(WidgetBP))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
			TEXT("Target WidgetBlueprint must belong to a mutable non-transient /Game/ package."));
		return true;
	}

	UUIForgeThemeDataAsset* Theme = nullptr;
	FString ThemePath;
	if (Body->TryGetStringField(TEXT("theme_path"), ThemePath) && !ThemePath.IsEmpty())
	{
		if (!IsSafeContentAssetPath(ThemePath) || !ThemePath.StartsWith(TEXT("/Game/")))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
				TEXT("Invalid or read-only 'theme_path'. Only mutable /Game/... theme assets can be modified."));
			return true;
		}
		Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
		if (!IsValid(Theme))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
			return true;
		}
		if (!FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
				TEXT("Target theme asset must belong to a mutable non-transient /Game/ package."));
			return true;
		}
	}

	FString NewName;
	Body->TryGetStringField(TEXT("new_name"), NewName);

	float OffsetX = 24.0f;
	float OffsetY = 24.0f;
	bool bPresent = false;
	float Tmp = 0.0f;
	FString RangeErr;
	if (!UIForgeMCPPrivate::TryGetFiniteNumberStrict(Body, TEXT("offset_x"), -4000.0f, 4000.0f, bPresent, Tmp, RangeErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, RangeErr);
		return true;
	}
	if (bPresent) { OffsetX = Tmp; }
	if (!UIForgeMCPPrivate::TryGetFiniteNumberStrict(Body, TEXT("offset_y"), -4000.0f, 4000.0f, bPresent, Tmp, RangeErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, RangeErr);
		return true;
	}
	if (bPresent) { OffsetY = Tmp; }

	bool bCopyThemeStyle = true;
	Body->TryGetBoolField(TEXT("copy_theme_style"), bCopyThemeStyle);

	const FUIForgeWidgetCRUDResult Res = FUIForgeWidgetTreeHelper::DuplicateWidget(
		WidgetBP, Theme, FName(*ElemStr), NewName, OffsetX, OffsetY, bCopyThemeStyle);
	if (!Res.bOk)
	{
		SendJsonError(OnComplete, UIForgeMCPCRUDPrivate::HttpStatusFromHint(Res.HttpStatusHint), Res.Error);
		return true;
	}

	if (IsValid(Theme) && bCopyThemeStyle)
	{
		Theme->OnThemeChanged.Broadcast(Theme);
	}

	LastAgentPollTimeSeconds = FPlatformTime::Seconds();
	AppendLog(TEXT("/uiforge/v1/duplicate_widget"), TEXT("200"),
		FString::Printf(TEXT("Duplicated %s -> %s in %s"), *ElemStr, *Res.ElementName.ToString(), *WidgetBP->GetName()));
	OnBridgeStateChanged.Broadcast();
	OnWidgetTreeMutated.Broadcast(WidgetBP);

	TSharedPtr<FJsonObject> Resp = UIForgeMCPCRUDPrivate::BuildCRUDResponse(WidgetBP, Res);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleRenameWidget(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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
	if (!Body->TryGetStringField(TEXT("widget_path"), WidgetPath)
		|| !IsSafeContentAssetPath(WidgetPath)
		|| !WidgetPath.StartsWith(TEXT("/Game/")))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
			TEXT("Invalid or read-only 'widget_path'. Only mutable /Game/... Widget Blueprints can be modified."));
		return true;
	}

	FString ElemStr;
	FString NewName;
	if (!Body->TryGetStringField(TEXT("element_name"), ElemStr) || !UIForgeMCPPrivate::IsValidIdentifierName(ElemStr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'element_name'."));
		return true;
	}
	if (!Body->TryGetStringField(TEXT("new_name"), NewName) || NewName.IsEmpty())
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'new_name'."));
		return true;
	}

	UWidgetBlueprint* WidgetBP = LoadObject<UWidgetBlueprint>(nullptr, *NormalizeObjectPath(WidgetPath));
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("WidgetBlueprint or WidgetTree not found: %s"), *WidgetPath));
		return true;
	}
	if (!FUIForgeWidgetTreeHelper::IsMutableGamePackage(WidgetBP))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
			TEXT("Target WidgetBlueprint must belong to a mutable non-transient /Game/ package."));
		return true;
	}

	UUIForgeThemeDataAsset* Theme = nullptr;
	FString ThemePath;
	if (Body->TryGetStringField(TEXT("theme_path"), ThemePath) && !ThemePath.IsEmpty())
	{
		if (!IsSafeContentAssetPath(ThemePath) || !ThemePath.StartsWith(TEXT("/Game/")))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
				TEXT("Invalid or read-only 'theme_path'. Only mutable /Game/... theme assets can be modified."));
			return true;
		}
		Theme = LoadObject<UUIForgeThemeDataAsset>(nullptr, *NormalizeObjectPath(ThemePath));
		if (!IsValid(Theme))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("Theme asset not found: %s"), *ThemePath));
			return true;
		}
		if (!FUIForgeWidgetTreeHelper::IsMutableGamePackage(Theme))
		{
			SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
				TEXT("Target theme asset must belong to a mutable non-transient /Game/ package."));
			return true;
		}
	}

	const FUIForgeWidgetCRUDResult Res = FUIForgeWidgetTreeHelper::RenameWidget(WidgetBP, Theme, FName(*ElemStr), NewName);
	if (!Res.bOk)
	{
		SendJsonError(OnComplete, UIForgeMCPCRUDPrivate::HttpStatusFromHint(Res.HttpStatusHint), Res.Error);
		return true;
	}

	if (IsValid(Theme))
	{
		Theme->OnThemeChanged.Broadcast(Theme);
	}

	LastAgentPollTimeSeconds = FPlatformTime::Seconds();
	AppendLog(TEXT("/uiforge/v1/rename_widget"), TEXT("200"),
		FString::Printf(TEXT("Renamed %s -> %s in %s"), *ElemStr, *Res.ElementName.ToString(), *WidgetBP->GetName()));
	OnBridgeStateChanged.Broadcast();
	OnWidgetTreeMutated.Broadcast(WidgetBP);

	TSharedPtr<FJsonObject> Resp = UIForgeMCPCRUDPrivate::BuildCRUDResponse(WidgetBP, Res);
	Resp->SetStringField(TEXT("old_name"), ElemStr);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleReparentWidget(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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
	if (!Body->TryGetStringField(TEXT("widget_path"), WidgetPath)
		|| !IsSafeContentAssetPath(WidgetPath)
		|| !WidgetPath.StartsWith(TEXT("/Game/")))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
			TEXT("Invalid or read-only 'widget_path'. Only mutable /Game/... Widget Blueprints can be modified."));
		return true;
	}

	FString ElemStr;
	FString NewParentStr;
	if (!Body->TryGetStringField(TEXT("element_name"), ElemStr) || !UIForgeMCPPrivate::IsValidIdentifierName(ElemStr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'element_name'."));
		return true;
	}
	if (!Body->TryGetStringField(TEXT("new_parent_name"), NewParentStr) || !UIForgeMCPPrivate::IsValidIdentifierName(NewParentStr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, TEXT("Invalid or missing 'new_parent_name'."));
		return true;
	}

	UWidgetBlueprint* WidgetBP = LoadObject<UWidgetBlueprint>(nullptr, *NormalizeObjectPath(WidgetPath));
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("WidgetBlueprint or WidgetTree not found: %s"), *WidgetPath));
		return true;
	}
	if (!FUIForgeWidgetTreeHelper::IsMutableGamePackage(WidgetBP))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
			TEXT("Target WidgetBlueprint must belong to a mutable non-transient /Game/ package."));
		return true;
	}

	FUIForgeWidgetSlotSpec Spec;
	FString SpecErr;
	if (!UIForgeMCPCRUDPrivate::ParseSlotSpecFromJson(Body, Spec, SpecErr))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest, SpecErr);
		return true;
	}

	const bool bHasSlotOverrides = Spec.AnchorPreset.IsSet() || Spec.bStretchFill
		|| Spec.PosX.IsSet() || Spec.PosY.IsSet() || Spec.Width.IsSet() || Spec.Height.IsSet()
		|| Spec.ZOrder.IsSet() || Spec.Padding.IsSet() || Spec.bVisible.IsSet() || Spec.bAutoSize.IsSet();

	const FUIForgeWidgetCRUDResult Res = FUIForgeWidgetTreeHelper::ReparentWidget(
		WidgetBP, FName(*ElemStr), FName(*NewParentStr), bHasSlotOverrides ? &Spec : nullptr);
	if (!Res.bOk)
	{
		SendJsonError(OnComplete, UIForgeMCPCRUDPrivate::HttpStatusFromHint(Res.HttpStatusHint), Res.Error);
		return true;
	}

	LastAgentPollTimeSeconds = FPlatformTime::Seconds();
	AppendLog(TEXT("/uiforge/v1/reparent_widget"), TEXT("200"),
		FString::Printf(TEXT("Reparented %s -> %s in %s"), *ElemStr, *NewParentStr, *WidgetBP->GetName()));
	OnBridgeStateChanged.Broadcast();
	OnWidgetTreeMutated.Broadcast(WidgetBP);

	TSharedPtr<FJsonObject> Resp = UIForgeMCPCRUDPrivate::BuildCRUDResponse(WidgetBP, Res);
	Resp->SetStringField(TEXT("new_parent_name"), NewParentStr);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}

bool UUIForgeMCPEditorSubsystem::HandleSaveWidget(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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
	if (!Body->TryGetStringField(TEXT("widget_path"), WidgetPath)
		|| !IsSafeContentAssetPath(WidgetPath)
		|| !WidgetPath.StartsWith(TEXT("/Game/")))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
			TEXT("Invalid or read-only 'widget_path'. Only mutable /Game/... Widget Blueprints can be saved."));
		return true;
	}

	UWidgetBlueprint* WidgetBP = LoadObject<UWidgetBlueprint>(nullptr, *NormalizeObjectPath(WidgetPath));
	if (!IsValid(WidgetBP) || !IsValid(WidgetBP->WidgetTree))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::NotFound, FString::Printf(TEXT("WidgetBlueprint or WidgetTree not found: %s"), *WidgetPath));
		return true;
	}
	if (!FUIForgeWidgetTreeHelper::IsMutableGamePackage(WidgetBP))
	{
		SendJsonError(OnComplete, EHttpServerResponseCodes::BadRequest,
			TEXT("Target WidgetBlueprint must belong to a mutable non-transient /Game/ package."));
		return true;
	}

	const FUIForgeWidgetCRUDResult Res = FUIForgeWidgetTreeHelper::SaveWidgetBlueprint(WidgetBP);
	if (!Res.bOk)
	{
		SendJsonError(OnComplete, UIForgeMCPCRUDPrivate::HttpStatusFromHint(Res.HttpStatusHint), Res.Error);
		return true;
	}

	AppendLog(TEXT("/uiforge/v1/save_widget"), TEXT("200"), WidgetBP->GetName());
	OnBridgeStateChanged.Broadcast();
	OnWidgetTreeMutated.Broadcast(WidgetBP);

	TSharedPtr<FJsonObject> Resp = UIForgeMCPCRUDPrivate::BuildCRUDResponse(WidgetBP, Res);
	SendJsonResponse(OnComplete, EHttpServerResponseCodes::Ok, Resp);
	return true;
}
