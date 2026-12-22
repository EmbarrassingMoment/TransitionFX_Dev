// Copyright (c) 2026 Kurorekishi (EmbarrassingMoment).

#include "TransitionFXEasing.h"
#include "Curves/CurveFloat.h"

namespace TransitionFXEasing
{
	/**
	 * Maps a linear alpha value through the specified easing function.
	 * Supports sine, cubic, exponential, elastic, bounce, and custom curve easing.
	 */
	float Apply(float Alpha, ETransitionEasing EasingType, const UCurveFloat* CustomCurve)
	{
		// Clamp input
		float x = FMath::Clamp(Alpha, 0.0f, 1.0f);

		switch (EasingType)
		{
		case ETransitionEasing::Linear:
			return x;

		case ETransitionEasing::EaseInSine:
			return 1.0f - FMath::Cos((x * PI) / 2.0f);

		case ETransitionEasing::EaseOutSine:
			return FMath::Sin((x * PI) / 2.0f);

		case ETransitionEasing::EaseInOutSine:
			return -(FMath::Cos(PI * x) - 1.0f) / 2.0f;

		case ETransitionEasing::EaseInCubic:
			return x * x * x;

		case ETransitionEasing::EaseOutCubic:
			return 1.0f - FMath::Pow(1.0f - x, 3.0f);

		case ETransitionEasing::EaseInOutCubic:
			return x < 0.5f ? 4.0f * x * x * x : 1.0f - FMath::Pow(-2.0f * x + 2.0f, 3.0f) / 2.0f;

		case ETransitionEasing::EaseInExpo:
			return x == 0.0f ? 0.0f : FMath::Pow(2.0f, 10.0f * (x - 1.0f));

		case ETransitionEasing::EaseOutExpo:
			return x == 1.0f ? 1.0f : 1.0f - FMath::Pow(2.0f, -10.0f * x);

		case ETransitionEasing::EaseInOutExpo:
		{
			if (x == 0.0f) return 0.0f;
			if (x == 1.0f) return 1.0f;
			const float x2 = x * 2.0f;
			if (x2 < 1.0f) return 0.5f * FMath::Pow(2.0f, 10.0f * (x2 - 1.0f));
			return 0.5f * (2.0f - FMath::Pow(2.0f, -10.0f * (x2 - 1.0f)));
		}

		case ETransitionEasing::EaseOutElastic:
		{
			static constexpr float ELASTIC_C4 = (2.0f * PI) / 3.0f;
			return x == 0.0f ? 0.0f : x == 1.0f ? 1.0f : FMath::Pow(2.0f, -10.0f * x) * FMath::Sin((x * 10.0f - 0.75f) * ELASTIC_C4) + 1.0f;
		}

		case ETransitionEasing::EaseOutBounce:
		{
			static constexpr float BOUNCE_N1 = 7.5625f;
			static constexpr float BOUNCE_D1 = 2.75f;

			if (x < 1.0f / BOUNCE_D1)
			{
				return BOUNCE_N1 * x * x;
			}
			else if (x < 2.0f / BOUNCE_D1)
			{
				x -= 1.5f / BOUNCE_D1;
				return BOUNCE_N1 * x * x + 0.75f;
			}
			else if (x < 2.5f / BOUNCE_D1)
			{
				x -= 2.25f / BOUNCE_D1;
				return BOUNCE_N1 * x * x + 0.9375f;
			}
			else
			{
				x -= 2.625f / BOUNCE_D1;
				return BOUNCE_N1 * x * x + 0.984375f;
			}
		}

		case ETransitionEasing::Custom:
			if (CustomCurve)
			{
				return CustomCurve->GetFloatValue(x);
			}
			return x;

		default:
			return x;
		}
	}
}
