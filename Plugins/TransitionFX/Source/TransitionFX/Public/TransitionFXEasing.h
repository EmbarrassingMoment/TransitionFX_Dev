// Copyright (c) 2026 Kurorekishi (EmbarrassingMoment).

#pragma once

#include "CoreMinimal.h"
#include "TransitionFXTypes.h"

class UCurveFloat;

/**
 * Easing math shared by the subsystem, the Blueprint library and the editor preview.
 * Blueprint users reach it through UTransitionBlueprintLibrary::ApplyEasing.
 */
namespace TransitionFXEasing
{
	/**
	 * Maps a linear alpha through an easing function.
	 * @param Alpha The input alpha; clamped to [0, 1].
	 * @param EasingType The easing function to apply.
	 * @param CustomCurve The curve used when EasingType is Custom. A null curve behaves like Linear.
	 * @return The eased alpha.
	 */
	TRANSITIONFX_API float Apply(float Alpha, ETransitionEasing EasingType, const UCurveFloat* CustomCurve = nullptr);
}
