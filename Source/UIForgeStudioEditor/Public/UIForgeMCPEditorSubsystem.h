// Open-source under the MIT License. See LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "Delegates/Delegate.h"
#include "Delegates/IDelegateInstance.h"
#include "EditorSubsystem.h"
#include "HttpResultCallback.h"
#include "HttpRouteHandle.h"
#include "HttpServerConstants.h"
#include "Templates/SharedPointer.h"
#include "UIForgeMCPEditorSubsystem.generated.h"

class FJsonObject;
class IHttpRouter;
class UObject;
class UUIForgeThemeDataAsset;
struct FHttpServerRequest;

/**
 * Single staged operation inside a pending dry-run batch.
 */
struct FUIForgePendingBatchOp
{
	FString OpType;
	FString ElementName;
	FString GroupName;
	FString Summary;
	FString BeforeText;
	FString AfterText;
	TSharedPtr<FJsonObject> Payload;
};

/**
 * Bounded request log entry rendered in the AI Bridge tab.
 */
struct FUIForgeBridgeLogEntry
{
	FString Timestamp;
	FString Path;
	FString Status;
	FString Detail;
	bool bIsError = false;
	bool bIsDryRun = false;
};

/**
 * Queued agent motion preset generation request created via Studio UI or HTTP bridge.
 */
struct FUIForgeMotionRequest
{
	FString RequestId;
	FString Prompt;
	int32 Count = 3;
	FString Timestamp;
};

DECLARE_MULTICAST_DELEGATE(FOnUIForgeBridgeStateChanged);
DECLARE_MULTICAST_DELEGATE(FOnCustomMotionPresetsChanged);
DECLARE_MULTICAST_DELEGATE(FOnCustomOverlayPresetsChanged);

/**
 * Editor subsystem hosting a loopback-only HTTP bridge under /uiforge/v1/
 * so local AI agents (via MCP stdio server) can inspect and edit UI Forge themes live,
 * with dry-run batch staging, single-FScopedTransaction commits, and FX layer endpoints.
 */
UCLASS()
class UIFORGESTUDIOEDITOR_API UUIForgeMCPEditorSubsystem : public UEditorSubsystem
{
	GENERATED_BODY()

public:
	FOnUIForgeBridgeStateChanged OnBridgeStateChanged;
	FOnCustomMotionPresetsChanged OnCustomMotionPresetsChanged;
	FOnCustomOverlayPresetsChanged OnCustomOverlayPresetsChanged;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|MCP")
	void StartBridge();

	UFUNCTION(BlueprintCallable, Category = "UI Forge Studio|MCP")
	void StopBridge();

	UFUNCTION(BlueprintPure, Category = "UI Forge Studio|MCP")
	bool IsBridgeRunning() const { return bBridgeRunning; }

	UFUNCTION(BlueprintPure, Category = "UI Forge Studio|MCP")
	int32 GetBoundPort() const { return BoundPort; }

	// AI Bridge UI inspection & pending batch controls
	const TArray<FUIForgeBridgeLogEntry>& GetRecentLogs() const { return RecentLogs; }
	void ClearRequestLogs();

	bool HasPendingBatch() const { return !PendingBatchId.IsEmpty() && PendingBatchOps.Num() > 0; }
	const FString& GetPendingBatchId() const { return PendingBatchId; }
	const FString& GetPendingBatchThemePath() const { return PendingBatchThemePath; }
	const FString& GetPendingBatchTransactionName() const { return PendingBatchTransactionName; }
	const TArray<FUIForgePendingBatchOp>& GetPendingBatchOps() const { return PendingBatchOps; }

	bool CommitPendingBatch(FString& OutError, int32& OutAppliedCount);
	void RollbackPendingBatch();

	// Custom Agent Motion Request Queue
	const TArray<FUIForgeMotionRequest>& GetPendingMotionRequests() const { return PendingMotionRequests; }
	void ClearPendingMotionRequests();
	void EnqueueMotionRequest(const FString& Prompt, int32 Count, FString& OutRequestId, FString& OutFullPrompt);

	// Custom Agent Overlay & Aura Request Queue
	const TArray<FUIForgeMotionRequest>& GetPendingOverlayRequests() const { return PendingOverlayRequests; }
	void ClearPendingOverlayRequests();
	void EnqueueOverlayRequest(const FString& Prompt, int32 Count, FString& OutRequestId, FString& OutFullPrompt);

private:
	void OnSettingsChanged(UObject* SettingsObject, struct FPropertyChangedEvent& PropertyChangedEvent);

	static bool IsLoopbackRequest(const FHttpServerRequest& Request);
	static bool IsSafeContentAssetPath(const FString& Path);
	static FString NormalizeObjectPath(const FString& AssetOrObjectPath);
	static bool ParseJsonBody(const FHttpServerRequest& Request, TSharedPtr<FJsonObject>& OutJson, FString& OutError);
	static bool IsDryRunRequested(const FHttpServerRequest& Request, const TSharedPtr<FJsonObject>& Body);
	static void SendJsonResponse(const FHttpResultCallback& OnComplete, EHttpServerResponseCodes Code, const TSharedPtr<FJsonObject>& JsonObj);
	static void SendJsonError(const FHttpResultCallback& OnComplete, EHttpServerResponseCodes Code, const FString& ErrorMessage);

	bool GuardLoopbackAndLog(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	void AppendLog(const FString& Path, const FString& Status, const FString& Detail, bool bIsError = false, bool bIsDryRun = false);
	void StageSinglePendingOp(const FString& ThemePath, const FString& TxName, const FUIForgePendingBatchOp& Op);

	bool ValidateAndBuildOp(UUIForgeThemeDataAsset* Theme, const TSharedPtr<FJsonObject>& RawOp, FUIForgePendingBatchOp& OutOp, FString& OutError) const;
	bool ApplyValidatedOpToTheme(UUIForgeThemeDataAsset* Theme, const FUIForgePendingBatchOp& Op, FString& OutError) const;

	bool HandlePing(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleCatalog(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleListThemes(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleListPresets(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleInspectTheme(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleScanWidget(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleSetElementStyle(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleSetGlobalSettings(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleSaveTheme(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);

	// Batch, Dry-Run, FX Layers & Quick Preset Endpoints
	bool HandleBatch(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleCommitBatch(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleRollbackBatch(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleAddFXLayer(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleRemoveFXLayer(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleApplyQuickPreset(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);

	// Custom Motion Presets, Overlay Presets & UI Projects Endpoints
	bool HandleGetMotionPresets(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleRequestMotionPresets(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleAddMotionPresets(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetOverlayPresets(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleRequestOverlayPresets(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleAddOverlayPresets(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleListProjects(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);

private:
	TSharedPtr<IHttpRouter> ActiveRouter;
	TArray<FHttpRouteHandle> RouteHandles;
	FDelegateHandle SettingsChangedHandle;
	int32 BoundPort = 0;
	bool bBridgeRunning = false;

	TArray<FUIForgeBridgeLogEntry> RecentLogs;
	FString PendingBatchId;
	FString PendingBatchThemePath;
	FString PendingBatchTransactionName;
	TArray<FUIForgePendingBatchOp> PendingBatchOps;
	uint32 NextBatchSeq = 1;

	TArray<FUIForgeMotionRequest> PendingMotionRequests;
	uint32 NextMotionRequestSeq = 1;

	TArray<FUIForgeMotionRequest> PendingOverlayRequests;
	uint32 NextOverlayRequestSeq = 1;

	TArray<FString> CachedCatalogMaterials;
	TArray<FString> CachedCatalogTextures;
	int32 CachedCatalogThemeCount = 0;
	bool bCatalogCacheValid = false;
};
