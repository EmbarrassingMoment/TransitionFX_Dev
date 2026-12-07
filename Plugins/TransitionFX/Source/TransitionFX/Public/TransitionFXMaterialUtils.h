// Copyright (c) 2026 Kurorekishi (EmbarrassingMoment).

#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectPtr.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
struct FTransitionParameters;

/**
 * Helpers for the TransitionFX material contract (the Progress / Invert / FadeColor parameters named
 * in TransitionFXConfig), shared by the transition effect implementations. They only touch the
 * dynamic material instance: where the material is displayed, and how long the instance lives (its
 * Outer, when it is released), stay with each effect.
 */
namespace TransitionFXMaterialUtils
{
	/**
	 * Prepares the dynamic material instance for a transition. An instance whose parent is already
	 * Material is reused with its parameter overrides cleared; otherwise a new one is created with the
	 * given Outer. A material without the Progress parameter is rejected with an error.
	 * @param InOutMID The effect's dynamic material instance; replaced, or set to null on failure.
	 * @param Material The preset's transition material. Must not be null.
	 * @param Outer The Outer for a newly created instance (the effect that owns it).
	 * @return True if InOutMID is ready to use.
	 */
	TRANSITIONFX_API bool AcquireTransitionMID(TObjectPtr<UMaterialInstanceDynamic>& InOutMID, UMaterialInterface* Material, UObject* Outer);

	/**
	 * Writes the Invert parameter: 1.0 when inverted, 0.0 otherwise.
	 * @param MID The dynamic material instance to modify. Null is ignored.
	 * @param bInvert Whether the transition mask is inverted.
	 */
	TRANSITIONFX_API void SetInvert(UMaterialInstanceDynamic* MID, bool bInvert);

	/**
	 * Applies scalar, vector, and texture parameter overrides to a dynamic material instance.
	 * Parameters that do not exist on the material are skipped with a warning.
	 * @param MID The dynamic material instance to modify. Null is ignored.
	 * @param Params The parameter overrides to apply.
	 */
	TRANSITIONFX_API void ApplyParameters(UMaterialInstanceDynamic* MID, const FTransitionParameters& Params);
}
