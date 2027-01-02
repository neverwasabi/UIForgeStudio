// Open-source under the MIT License. See LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Misc/PackageName.h"
#include "UIForgeEditorSettings.generated.h"

/**
 * Links a child screen (popup, tooltip, modal, sub-screen) under a parent screen in the PROJECTS tab.
 */
USTRUCT()
struct UIFORGESTUDIOEDITOR_API FUIForgeScreenHierarchyEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "UIForge")
	FString ProjectRootPath;

	UPROPERTY(EditAnywhere, Category = "UIForge")
	FString ChildWBPPath;

	UPROPERTY(EditAnywhere, Category = "UIForge")
	FString ParentWBPPath;

	UPROPERTY(EditAnywhere, Category = "UIForge")
	FString LinkLabel;
};

/**
 * Project/Editor settings controlling the local loopback MCP HTTP bridge for UI Forge Studio.
 */
UCLASS(config = EditorPerProjectUserSettings, meta = (DisplayName = "UI Forge Studio"))
class UIFORGESTUDIOEDITOR_API UUIForgeEditorSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UUIForgeEditorSettings();

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "MCP Bridge")
	bool bEnableMCPBridge = false;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "MCP Bridge", meta = (ClampMin = "1024", ClampMax = "65535"))
	int32 MCPBridgePort = 19880;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "MCP Bridge")
	bool bLogMCPRequests = false;

	UPROPERTY(Config, EditAnywhere, Category = "Session")
	FString LastCustomWBPPath;

	UPROPERTY(Config, EditAnywhere, Category = "Session")
	FString LastThemePath;

	UPROPERTY(Config, EditAnywhere, Category = "UIForge", meta = (ClampMin = "1.0", ClampMax = "128.0"))
	float ActivePixelStep = 8.0f;

	UPROPERTY(Config, EditAnywhere, Category = "UIForge")
	FString ActiveUIProjectPath;

	UPROPERTY(Config, EditAnywhere, Category = "UIForge")
	TArray<float> VerticalGuideXs;

	UPROPERTY(Config, EditAnywhere, Category = "UIForge")
	TArray<float> HorizontalGuideYs;

	UPROPERTY(Config, EditAnywhere, Category = "UIForge")
	bool bLightTheme = false;

	UPROPERTY(Config, EditAnywhere, Category = "UIForge", meta = (ClampMin = "0.1", ClampMax = "4.0"))
	float CanvasZoom = 1.0f;

	/** When true, hides the 1 -> 2 -> 3 Start Guide card at the top of the PROJECTS drawer until re-opened via the Guide button. */
	UPROPERTY(config, EditAnywhere, Category = "UIForge")
	bool bStartGuideDismissed = false;

	/** Optional parent -> child screen nesting (Tooltips, Popups, Modals) displayed as a tree in the PROJECTS tab. */
	UPROPERTY(Config, EditAnywhere, Category = "UIForge")
	TArray<FUIForgeScreenHierarchyEntry> ScreenHierarchy;

	static constexpr const TCHAR* BuiltInSampleProjectRoot = TEXT("/UIForgeStudio/Demo/DarkFantasyShowcase");

	static bool IsBuiltInSampleProjectPath(const FString& Path)
	{
		if (Path.IsEmpty())
		{
			return false;
		}
		if (Path.Contains(TEXT("..")) || Path.Contains(TEXT("\\")) || Path.Contains(TEXT("/Engine/Transient"), ESearchCase::IgnoreCase))
		{
			return false;
		}
		FString Normalized = Path;
		while (Normalized.EndsWith(TEXT("/")))
		{
			Normalized.LeftChopInline(1);
		}
		const FString SampleRoot(BuiltInSampleProjectRoot);
		return Normalized.Equals(SampleRoot, ESearchCase::IgnoreCase)
			|| Normalized.StartsWith(SampleRoot + TEXT("/"), ESearchCase::IgnoreCase);
	}

	static bool IsValidPreviewProjectRoot(const FString& FolderPath)
	{
		return IsValidProjectFolderPath(FolderPath) || IsBuiltInSampleProjectPath(FolderPath);
	}

	static bool IsValidPreviewObjectPath(const FString& Path)
	{
		if (IsValidSessionGameObjectPath(Path))
		{
			return true;
		}
		if (!IsBuiltInSampleProjectPath(Path))
		{
			return false;
		}
		if (!FPackageName::IsValidObjectPath(Path))
		{
			return false;
		}
		const FString PkgName = FPackageName::ObjectPathToPackageName(Path);
		return FPackageName::IsValidLongPackageName(PkgName);
	}

	static bool IsValidProjectFolderPath(const FString& FolderPath)
	{
		if (FolderPath.IsEmpty() || !FolderPath.StartsWith(TEXT("/Game/"), ESearchCase::CaseSensitive))
		{
			return false;
		}
		if (FolderPath.Contains(TEXT("..")) || FolderPath.Contains(TEXT("\\")) || FolderPath.Contains(TEXT("/Engine/Transient"), ESearchCase::IgnoreCase))
		{
			return false;
		}
		FString Normalized = FolderPath;
		while (Normalized.EndsWith(TEXT("/")))
		{
			Normalized.LeftChopInline(1);
		}
		if (Normalized.IsEmpty() || !Normalized.StartsWith(TEXT("/Game/"), ESearchCase::CaseSensitive))
		{
			return false;
		}
		if (!FPackageName::IsValidLongPackageName(Normalized + TEXT("/FolderCheck")))
		{
			return false;
		}
		TArray<FString> Segments;
		Normalized.ParseIntoArray(Segments, TEXT("/"), true);
		for (const FString& Seg : Segments)
		{
			const FString Upper = Seg.ToUpper();
			if (Upper == TEXT("CON") || Upper == TEXT("PRN") || Upper == TEXT("AUX") || Upper == TEXT("NUL") || Upper == TEXT("CLOCK$")
				|| (Upper.Len() == 4 && (Upper.StartsWith(TEXT("COM")) || Upper.StartsWith(TEXT("LPT"))) && FChar::IsDigit(Upper[3])))
			{
				return false;
			}
		}
		return true;
	}

	static bool IsValidSessionGameObjectPath(const FString& Path)
	{
		if (Path.IsEmpty() || !Path.StartsWith(TEXT("/Game/"), ESearchCase::CaseSensitive))
		{
			return false;
		}
		if (Path.Contains(TEXT("..")) || Path.Contains(TEXT("\\")) || Path.Contains(TEXT("/Engine/Transient"), ESearchCase::IgnoreCase))
		{
			return false;
		}
		if (!FPackageName::IsValidObjectPath(Path))
		{
			return false;
		}
		const FString PkgName = FPackageName::ObjectPathToPackageName(Path);
		if (!FPackageName::IsValidLongPackageName(PkgName))
		{
			return false;
		}
		TArray<FString> Segments;
		PkgName.ParseIntoArray(Segments, TEXT("/"), true);
		for (const FString& Seg : Segments)
		{
			const FString Upper = Seg.ToUpper();
			if (Upper == TEXT("CON") || Upper == TEXT("PRN") || Upper == TEXT("AUX") || Upper == TEXT("NUL") || Upper == TEXT("CLOCK$")
				|| (Upper.Len() == 4 && (Upper.StartsWith(TEXT("COM")) || Upper.StartsWith(TEXT("LPT"))) && FChar::IsDigit(Upper[3])))
			{
				return false;
			}
		}
		return true;
	}

	void SaveLastSessionPaths(const FString& InCustomWBPPath, const FString& InThemePath)
	{
		LastCustomWBPPath = IsValidSessionGameObjectPath(InCustomWBPPath) ? InCustomWBPPath : FString();
		LastThemePath = IsValidSessionGameObjectPath(InThemePath) ? InThemePath : FString();
		SaveConfig();
	}
};
