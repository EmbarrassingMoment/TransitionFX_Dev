// Copyright (c) 2026 Kurorekishi (EmbarrassingMoment).

using UnrealBuildTool;

public class TransitionFXEditor : ModuleRules
{
    public TransitionFXEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

        // Set to 1 to enable batch capture buttons (documentation asset generation tooling).
        PublicDefinitions.Add("TRANSITIONFX_DEV_TOOLS=0");

        PublicDependencyModuleNames.AddRange(
            new string[]
            {
                "Core",
                "CoreUObject",
                "Engine"
            }
        );

        PrivateDependencyModuleNames.AddRange(
            new string[]
            {
                "TransitionFX",
                "Slate",
                "SlateCore",
                "UnrealEd",
                "InputCore",     // EKeys, used by the Slate list / combo box templates the preview panel instantiates
                "RenderCore",
                "ToolMenus",
                "EditorFramework",
                "DesktopPlatform",
                "AssetTools",
                "AssetRegistry",
                "ContentBrowser",
                "GraphEditor",
                "BlueprintGraph"
            }
        );
    }
}
