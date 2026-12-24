// Copyright (c) 2026 Kurorekishi (EmbarrassingMoment).

#include "PostProcessTransitionEffect.h"
#include "TransitionPreset.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "TransitionFXConfig.h"
#include "TransitionFXMaterialUtils.h"
#include "TransitionFX.h"

/**
 * Creates or reuses a dynamic material instance and post-process volume.
 * Validates the preset's material and checks for the required "Progress" parameter.
 */
void UPostProcessTransitionEffect::Initialize(UWorld* World, UTransitionPreset* Preset)
{
	if (!World || !Preset)
	{
		return;
	}

	if (!Preset->TransitionMaterial)
	{
		UE_LOG(LogTransitionFX, Warning, TEXT("PostProcessTransitionEffect: TransitionMaterial is null in Preset %s"), *Preset->GetName());
		return;
	}

	// Create or reuse the dynamic material. The effect object that owns it is its Outer, as in
	// UWidgetTransitionEffect; the material is kept while the effect waits in the pool.
	if (!TransitionFXMaterialUtils::AcquireTransitionMID(DynamicMaterial, Preset->TransitionMaterial, this))
	{
		// Do not keep showing the material of the previous sequence entry.
		Cleanup();
		return;
	}

	// Destroy and invalidate volume if it belongs to a different (stale) world
	if (SpawnedVolume && SpawnedVolume->GetWorld() != World)
	{
		SpawnedVolume->Destroy();
		SpawnedVolume = nullptr;
	}

	// Reuse or Spawn Post Process Volume
	if (!SpawnedVolume)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SpawnParams.ObjectFlags = RF_Transient; // Don't save this actor

		SpawnedVolume = World->SpawnActor<APostProcessVolume>(SpawnParams);
		if (SpawnedVolume)
		{
			SpawnedVolume->bUnbound = true; // Infinite extent
		}
	}

	if (SpawnedVolume)
	{
		SpawnedVolume->bEnabled = true;

		// The world sorts a volume by its priority once, when the volume registers with it. The
		// volume has done that already, so it must register again for a new priority to count.
		if (SpawnedVolume->Priority != Preset->Priority)
		{
			SpawnedVolume->Priority = Preset->Priority;
			SpawnedVolume->ReregisterAllComponents();
		}

		// Update Weighted Blendables
		bool bNeedsUpdate = true;
		if (SpawnedVolume->Settings.WeightedBlendables.Array.Num() == 1)
		{
			const FWeightedBlendable& ExistingBlendable = SpawnedVolume->Settings.WeightedBlendables.Array[0];
			if (ExistingBlendable.Object == DynamicMaterial && FMath::IsNearlyEqual(ExistingBlendable.Weight, 1.0f))
			{
				bNeedsUpdate = false;
			}
		}

		if (bNeedsUpdate)
		{
			SpawnedVolume->Settings.WeightedBlendables.Array.Reset();
			SpawnedVolume->Settings.WeightedBlendables.Array.Add(FWeightedBlendable(1.0f, DynamicMaterial));
		}
	}
}

/** Sets the Progress scalar parameter on the dynamic material and invokes the virtual extension point. */
void UPostProcessTransitionEffect::UpdateProgress(float Progress)
{
	if (DynamicMaterial)
	{
		DynamicMaterial->SetScalarParameterValue(TransitionFXConfig::ProgressParamName, Progress);
		UpdateMaterialParameters(DynamicMaterial, Progress);
	}
}

/**
 * Destroys the post-process volume to hide the effect. The dynamic material is kept, so the next
 * Initialize with the same material reuses it (see TransitionFXMaterialUtils::AcquireTransitionMID).
 * The volume is not kept: a pooled effect that the subsystem later discards (pool full, or pooling
 * disabled) would otherwise leave it behind in the world.
 */
void UPostProcessTransitionEffect::Cleanup()
{
	if (SpawnedVolume)
	{
		SpawnedVolume->Destroy();
		SpawnedVolume = nullptr;
	}
}

/** Sets the Invert material parameter (1.0 / 0.0). The material uses |Invert - Mask| to flip the mask. */
void UPostProcessTransitionEffect::SetInvert(bool bInvert)
{
	TransitionFXMaterialUtils::SetInvert(DynamicMaterial, bInvert);
}

/** Applies runtime parameter overrides (scalar, vector, texture) to the dynamic material instance. */
void UPostProcessTransitionEffect::SetParameters(const FTransitionParameters& Params)
{
	TransitionFXMaterialUtils::ApplyParameters(DynamicMaterial, Params);
}

/** Virtual extension point for subclasses to apply additional material parameters each frame. */
void UPostProcessTransitionEffect::UpdateMaterialParameters(UMaterialInstanceDynamic* MID, float Progress)
{
	// Base implementation does nothing. Subclasses can override.
}
