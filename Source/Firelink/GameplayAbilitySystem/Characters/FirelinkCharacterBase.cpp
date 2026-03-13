// Fill out your copyright notice in the Description page of Project Settings.


#include "FirelinkCharacterBase.h"
#include "Components/CapsuleComponent.h"
#include "Firelink/GameplayAbilitySystem/AttributeSets/BasicAttributeSet.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Firelink/GameplayAbilitySystem/FirelinkAbilitySystemComponent.h"
#include "Firelink/GameplayAbilitySystem/Abilities/FirelinkGameplayAbility.h"
#include "Firelink/GameplayAbilitySystem/AttributeSets/CombatAttributeSet.h"
#include "GameFramework/CharacterMovementComponent.h"

// Sets default values
AFirelinkCharacterBase::AFirelinkCharacterBase()
{
 	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	
	// Add the ability system component
	AbilitySystemComponent = CreateDefaultSubobject<UFirelinkAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(AscReplicationMode);
	
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(35.0f, 90.0f);
	
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;
	
	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);
	
	GetCharacterMovement()->JumpZVelocity = 500.0f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.0f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.0f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.0f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;
	
	// Add the attribute sets
	BasicAttributeSet = CreateDefaultSubobject<UBasicAttributeSet>(TEXT("BasicAttributeSet"));
	
	CombatAttributeSet = CreateDefaultSubobject<UCombatAttributeSet>(TEXT("CombatAttributeSet"));
	
	
}

// Called when the game starts or when spawned
void AFirelinkCharacterBase::BeginPlay()
{
	Super::BeginPlay();
	
	{AbilitySystemComponent->RegisterGameplayTagEvent(FGameplayTag::RequestGameplayTag("State.Dead"))
	.AddUObject(this, &AFirelinkCharacterBase::OnDeadTagChanged);}
	
}

// Called every frame
void AFirelinkCharacterBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

}

// Called to bind functionality to input
void AFirelinkCharacterBase::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

}

void AFirelinkCharacterBase::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);
		GrantAbilities(StartingAbilities);
	}
}

void AFirelinkCharacterBase::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);
	}
}

// Provide the implementation for the IAbilitySystemInterface method
UAbilitySystemComponent* AFirelinkCharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

TArray<FGameplayAbilitySpecHandle> AFirelinkCharacterBase::GrantAbilities(
	TArray<TSubclassOf<UGameplayAbility>> AbilitiesToGrant, const int32 Level)
{
	if (!AbilitySystemComponent || !HasAuthority())
	{
		return TArray<FGameplayAbilitySpecHandle>();
	}
	
	TArray<FGameplayAbilitySpecHandle> AbilityHandles;
	
	for (TSubclassOf<UGameplayAbility> Ability : AbilitiesToGrant)
	{
		int32 InputID = -1;
		bool ShouldActivate = false;
		if (const UFirelinkGameplayAbility* FirelinkAbilityCDO = GetDefault<UFirelinkGameplayAbility>(Ability))
		{
			InputID = static_cast<int32>(FirelinkAbilityCDO->AbilityInputID);
			ShouldActivate = FirelinkAbilityCDO->AutoActivateWhenGranted;
		}
		
		FGameplayAbilitySpecHandle SpecHandle =   AbilitySystemComponent ->GiveAbility(FGameplayAbilitySpec(
			Ability, Level, InputID, this
		));
		AbilityHandles.Add(SpecHandle);
		
		if (ShouldActivate)
		{
			AbilitySystemComponent->TryActivateAbility(SpecHandle);
		}
	}
	
	
	SendAbilitiesChangedEvent();
	return AbilityHandles;
}

void AFirelinkCharacterBase::RemoveAbilities(TArray<FGameplayAbilitySpecHandle> AbilityHandlesToRemove)
{
	if (!AbilitySystemComponent || !HasAuthority())
	{
		return;
	}
	
	for (FGameplayAbilitySpecHandle& AbilityHandle : AbilityHandlesToRemove)
	{
	AbilitySystemComponent ->ClearAbility(AbilityHandle);
	}
	
	SendAbilitiesChangedEvent();
}

void AFirelinkCharacterBase::SendAbilitiesChangedEvent()
{
	FGameplayEventData EventData;
	EventData.EventTag = FGameplayTag::RequestGameplayTag(FName("Event.Abilities.Changed"));
	EventData.Instigator = this;
	EventData.Target = this;
	
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(this, EventData.EventTag, EventData);
	
}

void AFirelinkCharacterBase::ServerSendGameplayEventToSelf_Implementation(FGameplayEventData EventData)
{
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(this, EventData.EventTag, EventData);
}

void AFirelinkCharacterBase::HandleDeath_Implementation()
{
	 GetMesh ()->SetSimulatePhysics(true);
	 GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	 GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	 GetCharacterMovement() ->DisableMovement();
	
	FVector Impulse = GetActorForwardVector() * -20000;
	Impulse.Z += 15000; // Add some upward force
	GetMesh()->AddImpulseAtLocation(Impulse, GetActorLocation());
}

void AFirelinkCharacterBase::OnDeadTagChanged(const FGameplayTag CallbackTag, const int32 NewCount)
{
	if (NewCount > 0)
	{
		HandleDeath();
	}
	
}

