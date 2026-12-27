using UnrealBuildTool;

public class HypertubeRegulator : ModuleRules
{
	public HypertubeRegulator(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		CppStandard = CppStandardVersion.Cpp20;

		// From the Alpakit C++ template. The FactoryGame headers need most of these.
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject",
			"Engine",
			"DeveloperSettings",
			"PhysicsCore",
			"InputCore",
			"GeometryCollectionEngine",
			"AnimGraphRuntime",
			"AssetRegistry",
			"NavigationSystem",
			"AIModule",
			"GameplayTasks",
			"SlateCore", "Slate", "UMG",
			"RenderCore",
			"CinematicCamera",
			"Foliage",
			"EnhancedInput",
			"NetCore",
			"GameplayTags",
			"Json", "JsonUtilities",
			"DummyHeaders",
			"AkAudio",
			"FactoryGame", "SML"
		});

		if (Target.Type == TargetRules.TargetType.Editor) {
			PublicDependencyModuleNames.Add("AnimGraph");
		}
	}
}
