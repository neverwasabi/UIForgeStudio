// Open-source under the MIT License. See LICENSE.

using UnrealBuildTool;

public class UIForgeStudioEditor : ModuleRules
{
	public UIForgeStudioEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"DeveloperSettings",
				"EditorSubsystem",
				"HTTPServer",
				"UIForgeStudio"
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"Slate",
				"SlateCore",
				"UMG",
				"UMGEditor",
				"UnrealEd",
				"AssetRegistry",
				"AssetTools",
				"Sockets",
				"Json",
				"JsonUtilities",
				"Projects",
				"ImageWrapper",
				"RenderCore",
				"PropertyEditor",
				"WorkspaceMenuStructure",
				"InputCore",
				"ToolMenus",
				"Kismet",
				"BlueprintGraph",
				"DesktopPlatform",
				"ApplicationCore"
			}
		);
	}
}
