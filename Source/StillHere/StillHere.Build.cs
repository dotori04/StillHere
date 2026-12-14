// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class StillHere : ModuleRules
{
	public StillHere(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "Niagara" });

		PrivateDependencyModuleNames.AddRange(new string[] { "GeometryCore", "MoviePlayer", "RenderCore", "Slate", "SlateCore", "UMG" });
		RuntimeDependencies.Add("$(ProjectDir)/Content/StillHere/UI/Phone/Fonts/NanumGothic.ttf", StagedFileType.UFS);
		RuntimeDependencies.Add("$(ProjectDir)/Content/StillHere/Localization/Translations.tsv", StagedFileType.UFS);
		RuntimeDependencies.Add("$(EngineDir)/Content/Slate/Fonts/DroidSansFallback.ttf", StagedFileType.UFS);
		RuntimeDependencies.Add("$(ProjectDir)/Content/StillHere/UI/Phone/Furniture/*.png", StagedFileType.UFS);
		RuntimeDependencies.Add("$(ProjectDir)/Content/StillHere/UI/Phone/Skies/*.png", StagedFileType.UFS);
		RuntimeDependencies.Add("$(ProjectDir)/Content/StillHere/UI/Phone/Fonts/NanumGothic_License.txt", StagedFileType.NonUFS);
		RuntimeDependencies.Add("$(ProjectDir)/Content/StillHere/Legal/ThirdPartyNotices.txt", StagedFileType.NonUFS);
		RuntimeDependencies.Add("$(ProjectDir)/Content/StillHere/Legal/EULA.txt", StagedFileType.NonUFS);
		RuntimeDependencies.Add("$(ProjectDir)/Content/StillHere/Legal/DroidSansFallback_License.txt", StagedFileType.NonUFS);
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
