// Open-source under the MIT License. See LICENSE.

using UnrealBuildTool;

public class UIForgeStudio : ModuleRules
{
	public UIForgeStudio(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"UMG",
				"Slate",
				"SlateCore",
				"InputCore"
			}
		);
	}
}
