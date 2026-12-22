// Copyright (c) 2026 Kurorekishi (EmbarrassingMoment).

#include "TransitionFXMaterialUtils.h"
#include "TransitionPreset.h"
#include "TransitionFXConfig.h"
#include "TransitionFX.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace TransitionFXMaterialUtils
{
	bool AcquireTransitionMID(TObjectPtr<UMaterialInstanceDynamic>& InOutMID, UMaterialInterface* Material, UObject* Outer)
	{
		if (InOutMID && InOutMID->Parent == Material)
		{
			InOutMID->ClearParameterValues();
		}
		else
		{
			InOutMID = UMaterialInstanceDynamic::Create(Material, Outer);
		}

		if (!InOutMID)
		{
			UE_LOG(LogTransitionFX, Error, TEXT("TransitionFX: Failed to create a Dynamic Material Instance of '%s' for %s."), *GetNameSafe(Material), *GetNameSafe(Outer));
			return false;
		}

		float ProgressValue = 0.0f;
		static const FMaterialParameterInfo ProgressInfo(TransitionFXConfig::ProgressParamName);
		if (!InOutMID->GetScalarParameterValue(ProgressInfo, ProgressValue))
		{
			UE_LOG(LogTransitionFX, Error, TEXT("TransitionFX: Material '%s' is missing 'Progress' parameter. Transition will not animate."), *GetNameSafe(Material));
			InOutMID = nullptr;
			return false;
		}

		return true;
	}

	void SetInvert(UMaterialInstanceDynamic* MID, bool bInvert)
	{
		if (MID)
		{
			MID->SetScalarParameterValue(TransitionFXConfig::InvertParamName, bInvert ? 1.0f : 0.0f);
		}
	}

	void ApplyParameters(UMaterialInstanceDynamic* MID, const FTransitionParameters& Params)
	{
		if (!MID)
		{
			return;
		}

		const UMaterialInterface* ParentMaterial = MID->Parent;

		for (const auto& Pair : Params.ScalarParams)
		{
			// GetScalarParameterValue returns false when the parameter does not exist on
			// the material, so a missing parameter would otherwise be silently ignored.
			float ExistingValue;
			const FMaterialParameterInfo Info(Pair.Key);
			if (!MID->GetScalarParameterValue(Info, ExistingValue))
			{
				UE_LOG(LogTransitionFX, Warning, TEXT("TransitionFX: Material '%s' has no scalar parameter '%s'. Override ignored."), *GetNameSafe(ParentMaterial), *Pair.Key.ToString());
				continue;
			}
			MID->SetScalarParameterValue(Pair.Key, Pair.Value);
		}

		for (const auto& Pair : Params.VectorParams)
		{
			FLinearColor ExistingValue;
			const FMaterialParameterInfo Info(Pair.Key);
			if (!MID->GetVectorParameterValue(Info, ExistingValue))
			{
				UE_LOG(LogTransitionFX, Warning, TEXT("TransitionFX: Material '%s' has no vector parameter '%s'. Override ignored."), *GetNameSafe(ParentMaterial), *Pair.Key.ToString());
				continue;
			}
			MID->SetVectorParameterValue(Pair.Key, Pair.Value);
		}

		for (const auto& Pair : Params.TextureParams)
		{
			if (!Pair.Value)
			{
				continue;
			}

			UTexture* ExistingTexture = nullptr;
			const FMaterialParameterInfo Info(Pair.Key);
			if (!MID->GetTextureParameterValue(Info, ExistingTexture))
			{
				UE_LOG(LogTransitionFX, Warning, TEXT("TransitionFX: Material '%s' has no texture parameter '%s'. Override ignored."), *GetNameSafe(ParentMaterial), *Pair.Key.ToString());
				continue;
			}
			MID->SetTextureParameterValue(Pair.Key, Pair.Value);
		}
	}
}
