// Copyright (c) 2026 Kurorekishi (EmbarrassingMoment).

using UnrealBuildTool;

public class TransitionFX : ModuleRules
{
    public TransitionFX(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(
            new string[]
            {
                "Core",
                "CoreUObject",
                "Engine",
                "Slate",         // SImage in UWidgetTransitionEffect
                "SlateCore",     // FSlateBrush in WidgetTransitionEffect.h
                "DeveloperSettings"
            }
        );
    }
}
