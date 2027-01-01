// Open-source under the MIT License. See LICENSE.

#include "UIForgeStudioEditorModule.h"
#include "Editor.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "SUIForgeThemePreviewTab.h"
#include "Styling/AppStyle.h"
#include "Textures/SlateIcon.h"
#include "ToolMenus.h"
#include "UIForgeController.h"
#include "UIForgeThemeDataAsset.h"
#include "UIForgeThemeDetailsCustomization.h"
#include "UObject/WeakObjectPtrTemplates.h"
#include "Widgets/Docking/SDockTab.h"
#include "WorkspaceMenuStructure.h"
#include "WorkspaceMenuStructureModule.h"

DEFINE_LOG_CATEGORY(LogUIForgeStudioEditor);

#define LOCTEXT_NAMESPACE "FUIForgeStudioEditorModule"

const FName FUIForgeStudioEditorModule::LivePreviewTabName(TEXT("UIForgeLivePreviewTab"));

namespace UIForgeEditorModulePrivate
{
	static TWeakPtr<SUIForgeThemePreviewTab> ActivePreviewTab;
	static TWeakObjectPtr<UUIForgeThemeDataAsset> PendingPreviewTheme;
}

void FUIForgeStudioEditorModule::StartupModule()
{
	if (!IsRunningCommandlet() && FSlateApplication::IsInitialized())
	{
		FGlobalTabmanager::Get()->RegisterNomadTabSpawner(
			LivePreviewTabName,
			FOnSpawnTab::CreateRaw(this, &FUIForgeStudioEditorModule::SpawnLivePreviewTab))
			.SetDisplayName(LOCTEXT("LivePreviewTabTitle", "UI Forge Live Studio"))
			.SetTooltipText(LOCTEXT("LivePreviewTabTooltip", "Open the unified split-pane UI Forge Live Studio tab (no PIE required)."))
			.SetGroup(WorkspaceMenu::GetMenuStructure().GetToolsCategory())
			.SetIcon(FSlateIcon(FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Viewports"));

		UToolMenus::RegisterStartupCallback(
			FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FUIForgeStudioEditorModule::RegisterMenus));
	}

	if (!IsRunningCommandlet())
	{
		FPropertyEditorModule& PropertyModule = FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor");
		PropertyModule.RegisterCustomClassLayout(
			TEXT("UIForgeThemeDataAsset"),
			FOnGetDetailCustomizationInstance::CreateStatic(&FUIForgeThemeDetailsCustomization::MakeInstance));
		PropertyModule.NotifyCustomizationModuleChanged();

		UUIForgeController::SetEditorPreviewSoundHandler(
			FUIForgeEditorPreviewSoundDelegate::CreateLambda([](USoundBase* Sound, float /*Volume*/, float /*Pitch*/)
			{
				if (GEditor && IsValid(Sound) && !IsEngineExitRequested() && !IsGarbageCollecting() && GEditor->CanPlayEditorSound())
				{
					GEditor->PlayEditorSound(Sound);
				}
			}));
	}
}

void FUIForgeStudioEditorModule::ShutdownModule()
{
	UUIForgeController::ClearEditorPreviewSoundHandler();
	UToolMenus::UnRegisterStartupCallback(this);
	UToolMenus::UnregisterOwner(this);

	if (FModuleManager::Get().IsModuleLoaded("PropertyEditor"))
	{
		FPropertyEditorModule& PropertyModule = FModuleManager::GetModuleChecked<FPropertyEditorModule>("PropertyEditor");
		PropertyModule.UnregisterCustomClassLayout(TEXT("UIForgeThemeDataAsset"));
		PropertyModule.NotifyCustomizationModuleChanged();
	}

	if (FSlateApplication::IsInitialized())
	{
		FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(LivePreviewTabName);
	}

	UIForgeEditorModulePrivate::ActivePreviewTab.Reset();
	UIForgeEditorModulePrivate::PendingPreviewTheme.Reset();
}

void FUIForgeStudioEditorModule::OpenLivePreviewForTheme(UUIForgeThemeDataAsset* Theme)
{
	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized() || IsRunningCommandlet() || !GEditor || !FSlateApplication::IsInitialized())
	{
		return;
	}

	const bool bHasExistingTab = FGlobalTabmanager::Get()->FindExistingLiveTab(LivePreviewTabName).IsValid();
	if (!bHasExistingTab && IsValid(Theme))
	{
		UIForgeEditorModulePrivate::PendingPreviewTheme = Theme;
	}

	FGlobalTabmanager::Get()->TryInvokeTab(LivePreviewTabName);
	UIForgeEditorModulePrivate::PendingPreviewTheme.Reset();

	if (TSharedPtr<SUIForgeThemePreviewTab> PinnedTab = UIForgeEditorModulePrivate::ActivePreviewTab.Pin())
	{
		if (IsValid(Theme))
		{
			PinnedTab->SetTheme(Theme);
		}
	}
}

void FUIForgeStudioEditorModule::SyncOpenPreviewTheme(UUIForgeThemeDataAsset* Theme)
{
	if (IsEngineExitRequested() || IsGarbageCollecting() || !UObjectInitialized() || IsRunningCommandlet() || !GEditor || !FSlateApplication::IsInitialized())
	{
		return;
	}

	if (!IsValid(Theme))
	{
		return;
	}

	if (FGlobalTabmanager::Get()->FindExistingLiveTab(LivePreviewTabName).IsValid())
	{
		if (TSharedPtr<SUIForgeThemePreviewTab> PinnedTab = UIForgeEditorModulePrivate::ActivePreviewTab.Pin())
		{
			PinnedTab->SetTheme(Theme);
		}
	}
}

void FUIForgeStudioEditorModule::RegisterMenus()
{
	FToolMenuOwnerScoped OwnerScoped(this);

	if (UToolMenu* ToolbarMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.PlayToolBar"))
	{
		FToolMenuSection& Section = ToolbarMenu->FindOrAddSection("PluginTools");
		FToolMenuEntry Entry = FToolMenuEntry::InitToolBarButton(
			"OpenUIForgeLiveStudio",
			FUIAction(FExecuteAction::CreateLambda([]()
			{
				FGlobalTabmanager::Get()->TryInvokeTab(FUIForgeStudioEditorModule::LivePreviewTabName);
			})),
			LOCTEXT("UIForgeToolbarLabel", "UI Forge"),
			LOCTEXT("UIForgeToolbarTooltip", "Open the UI Forge Live Studio split-pane editor (no PIE required)."),
			FSlateIcon(FAppStyle::GetAppStyleSetName(), "LevelEditor.Tabs.Viewports"));
		Section.AddEntry(Entry);
	}
}

TSharedRef<SDockTab> FUIForgeStudioEditorModule::SpawnLivePreviewTab(const FSpawnTabArgs& SpawnTabArgs)
{
	TSharedRef<SUIForgeThemePreviewTab> PreviewWidget =
		SNew(SUIForgeThemePreviewTab)
		.InitialTheme(UIForgeEditorModulePrivate::PendingPreviewTheme.Get());

	UIForgeEditorModulePrivate::ActivePreviewTab = PreviewWidget;
	UIForgeEditorModulePrivate::PendingPreviewTheme.Reset();

	return SNew(SDockTab)
		.TabRole(ETabRole::NomadTab)
		.Label(LOCTEXT("LivePreviewTabLabel", "UI Forge Live Studio"))
		[
			PreviewWidget
		];
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FUIForgeStudioEditorModule, UIForgeStudioEditor)
