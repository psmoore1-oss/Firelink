#include "BasicAttributeSet.h"
#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"
#include "Engine/Engine.h"

UBasicAttributeSet ::UBasicAttributeSet()
	: Super()
{
	Health = 100.f;
	MaxHealth = 100.f;
	Stamina = 100.f;
	MaxStamina = 100.f;
	Damage = 0.f;
	Shield = 0.f;
	MaxShield = 100.f;
	
}

void UBasicAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UBasicAttributeSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UBasicAttributeSet, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UBasicAttributeSet, Stamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UBasicAttributeSet, MaxStamina, COND_None, REPNOTIFY_Always);
}
void UBasicAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}else if (Attribute == GetStaminaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxStamina());
	}	
	else if (Attribute == GetShieldAttribute())	
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxShield());
	}
}

void UBasicAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);
	
	if (Data.EvaluatedData.Attribute == GetDamageAttribute())
	{
		float TotalDamage = GetDamage();
		SetDamage(0.f); 
		
		float CurrentShield = GetShield();
		if (CurrentShield > 0.f)
		{
			SetShield(CurrentShield-TotalDamage);
			float RemainingDamage = TotalDamage - CurrentShield;
			
			if (RemainingDamage > 0.f)
			{
				SetHealth(GetHealth() - RemainingDamage);
			}
		}
		else
		{
			SetHealth(GetHealth() - TotalDamage);
		}
		
		// Log source tags and new health for diagnostics
		UE_LOG(LogTemp, Warning, TEXT("[BasicAttributeSet] PostGameplayEffectExecute Health changed. NewHealth=%f; EffectAssetTagCount=%d"),
			GetHealth(), Data.EffectSpec.Def->GetAssetTags().Num());
		
		if	(Data.EffectSpec.Def->GetAssetTags().HasTag(FGameplayTag::RequestGameplayTag("Effects.HitReaction")) 
			&& Data.EvaluatedData.Magnitude != 0.f)
		{
			FGameplayTagContainer HitReactionTagContainer;
			HitReactionTagContainer.AddTag(FGameplayTag::RequestGameplayTag("GameplayAbility.HitReaction"));
			GetOwningAbilitySystemComponent()->TryActivateAbilitiesByTag(HitReactionTagContainer);
		}
	}
	
	if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		//Clamp Health
		SetHealth( GetHealth());
	}
	else if (Data.EvaluatedData.Attribute == GetStaminaAttribute())
	{
		//Clamp Stamina
		SetStamina(GetStamina());
	}
}

void UBasicAttributeSet::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);
	
	if (Attribute == GetHealthAttribute() && OldValue > 0.f && NewValue <= 0.f)
	{
		// Add the State.Dead tag when health reaches zero and activate death abilities
		if (UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent())
		{
			FGameplayTag DeadTag = FGameplayTag::RequestGameplayTag(FName("State.Dead"));
			UE_LOG(LogTemp, Warning, TEXT("[BasicAttributeSet] Health dropped to <=0. Adding State.Dead tag."));
			ASC->AddLooseGameplayTag(DeadTag);

			FGameplayTagContainer DeathAbilityTagContainer;
			DeathAbilityTagContainer.AddTag(FGameplayTag::RequestGameplayTag(FName("GameplayAbility.Death")));
			ASC->TryActivateAbilitiesByTag(DeathAbilityTagContainer);
		}
	}
	else if (Attribute == GetHealthAttribute() && OldValue <= 0.f && NewValue > 0.f)
	{
		// Remove the State.Dead tag if health is restored above 0
		if (UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent())
		{
			FGameplayTag DeadTag = FGameplayTag::RequestGameplayTag(FName("State.Dead"));
			UE_LOG(LogTemp, Warning, TEXT("[BasicAttributeSet] Health restored above 0. Removing State.Dead tag."));
			ASC->RemoveLooseGameplayTag(DeadTag);
		}
	}
	
	if (Attribute == GetShieldAttribute())
	{
		if (NewValue > 0.f && OldValue <= 0.f)
		{
			GetOwningAbilitySystemComponent()->AddGameplayCue(FGameplayTag::RequestGameplayTag("GameplayCue.ShieldUp"));
		}
		 else if (NewValue <= 0.f && OldValue > 0.f)
		{
			GetOwningAbilitySystemComponent()->RemoveGameplayCue(FGameplayTag::RequestGameplayTag("GameplayCue.ShieldUp"));
		 	GetOwningAbilitySystemComponent()->ExecuteGameplayCue(FGameplayTag::RequestGameplayTag("GameplayCue.ShieldDown"));
		}
	}
}
