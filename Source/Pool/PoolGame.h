#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "Async/Future.h"
#include "PoolBot.h"
#include "PoolPhysics.h"
#include "PoolRules.h"
#include "PoolTournament.h"
#include "PoolGame.generated.h"

class UCameraComponent;
class URectLightComponent;
class USoundBase;
class UStaticMeshComponent;

UCLASS()
class APoolGameMode : public AGameModeBase
{
	GENERATED_BODY()
public:
	APoolGameMode();
};

// Score, turn, power and spin on screen.
UCLASS()
class APoolHUD : public AHUD
{
	GENERATED_BODY()
public:
	APoolHUD();
	virtual void DrawHUD() override;

private:
	UPROPERTY() TObjectPtr<UFont> Roboto;
	float U = 1.f;                      // layout unit, one pixel at 900p

	// Text centred on (X, Y); Align 0 starts it at X, 1 ends it there. Size is in layout units.
	void Label(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, float Align = 0.5f, bool bBold = true);
	void Box(float X, float Y, float W, float H, const FLinearColor& Color);
	void Disc(float X, float Y, float Radius, const FLinearColor& Color);
	void DrawMenu(const APoolPawn& Game);
	void DrawBoard(const APoolPawn& Game);
	void DrawTour(const APoolPawn& Game);
};

// The player: owns the table, the balls, the cue and the camera. Both players share it.
UCLASS()
class APoolPawn : public APawn
{
	GENERATED_BODY()
public:
	APoolPawn();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	pool::Match Match;
	std::vector<pool::Ball> Balls;
	float Power = 0.f;                  // 0..1
	FVector2D Spin = FVector2D::ZeroVector;   // tip offset in ball radii, x right, y up
	bool bPlacing = false;              // moving the cue ball by hand
	bool bShot = false;                 // balls are running
	bool bBot = true;                   // player 2 is the computer
	int32 Frames[2] = {0, 0};           // frames won, not counting the one on the table
	bool bTour = false;                 // playing a tournament
	bool bDraw = false;                 // showing the tournament draw
	pool::Tournament Tour;

	bool bMenu = true;
	bool bStarted = false;              // a game exists to go back to
	pool::Game Choice = pool::Game::Pool;     // what "New game" will start
	int32 Mode = 0;                     // and against whom: computer, two players, tournament
	int32 MenuRow = 2;
	int32 MenuRows() const { return 5; }

private:
	UStaticMeshComponent* AddMesh(UStaticMesh* Mesh, UMaterialInterface* Material, const FVector& Location,
		const FVector& SizeCm, const FLinearColor& Color, float Roughness);
	void BuildScene();
	void BuildRoom();
	void SetUpTable();
	void NewGame(pool::Game Game);
	void StartFromMenu();
	bool TourContinue(APlayerController* PC);
	void ShowMenu(APlayerController* PC, bool bShow);
	void RunMenu(APlayerController* PC);
	void RunBalls(float DeltaSeconds);
	void LookAround(APlayerController* PC);
	void PlaceCueBall(APlayerController* PC);
	void AimAndShoot(APlayerController* PC, float DeltaSeconds);
	void Shoot(float DirX, float DirY, float Speed, float Side, float Height);
	void BotTurn(float DeltaSeconds);
	void Retake();
	void UpdateView(float DeltaSeconds);
	FVector BallLocation(const pool::Ball& Ball) const;

	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> BallMeshes;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> TableParts;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Cue;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> AimLine;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY() TObjectPtr<UMaterialInterface> BallMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> SurfaceMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> FeltMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> WoodMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> GlowMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> FloorMaterial;
	UPROPERTY() TObjectPtr<UMaterialInterface> BrickMaterial;
	UPROPERTY() TArray<TObjectPtr<UStaticMesh>> RoomMeshes;
	// Up to three lamps over the table (three parts each), hidden when the camera goes above them.
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Lamps;
	UPROPERTY() TArray<TObjectPtr<URectLightComponent>> LampLights;
	UPROPERTY() TObjectPtr<USoundBase> ClickSound;
	UPROPERTY() TObjectPtr<USoundBase> CushionSound;
	UPROPERTY() TObjectPtr<USoundBase> PocketSound;
	UPROPERTY() TObjectPtr<USoundBase> CueSound;

	// Seconds since a ball went down, for the fall into the pocket.
	float DropTime[22];
	std::vector<pool::Event> Events;    // everything that happened during the current shot
	// The table just before the last shot a person played, to take it again.
	struct FBefore
	{
		std::vector<pool::Ball> Balls;
		pool::Match Match;
		float AimYaw, Power;
		FVector2D Spin;
	} LastShot;
	TFuture<pool::Shot> BotPlan;        // computed on a worker thread
	float BotTime = 0.f;                // seconds since the plan was ready
	float AimYaw = 0.f;
	// While the balls run the mouse turns the view without touching the aim.
	float ViewYaw = 0.f;
	float MouseTravel = 0.f;
	FVector Pivot = FVector::ZeroVector;
	float Pitch = -28.f;
	float Distance = 170.f;
	FVector2D LastMouse = FVector2D::ZeroVector;
	int32 LampCount = 2;
	bool bTopView = false;
};
