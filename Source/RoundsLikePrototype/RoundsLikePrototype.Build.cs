// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class RoundsLikePrototype : ModuleRules
{
	public RoundsLikePrototype(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"SlateCore",
			"CommonLoadingScreen",
			"OnlineSubsystem",
    		"OnlineSubsystemUtils",
			"SocketSubsystemSteamIP",
			"SteamSockets",
            "AdvancedWidgets",
            "GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
            "EngineCameras",
            "Niagara"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });
		DynamicallyLoadedModuleNames.Add("OnlineSubsystemSteam");

		PublicIncludePaths.AddRange(new string[] {
			"RoundsLikePrototype",
			"RoundsLikePrototype/Variant_Horror",
			"RoundsLikePrototype/Variant_Horror/UI",
			"RoundsLikePrototype/Variant_Shooter",
			"RoundsLikePrototype/Variant_Shooter/Weapons"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
