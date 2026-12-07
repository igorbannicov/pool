#include "PoolGame.h"
#include "Camera/CameraComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "GameFramework/PlayerController.h"
#include "Async/Async.h"
#include "Components/PointLightComponent.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Heights in cm. The cloth surface is at z = 0.
	constexpr float M = 100.f;                       // metres to Unreal units
	constexpr float MaxShotSpeed = 9.f;              // m/s, a hard break
	constexpr float ChargeTime = 3.f;                // seconds of Ctrl to full power
	constexpr float DropDuration = 0.45f;            // the fall into a pocket
	constexpr float BotError = 0.35f;                // degrees, one standard deviation of the bot's aim
	constexpr float MaxSpin = 0.5f;                  // furthest tip offset before a miscue

	// Menu rows are centred on the screen; the same numbers draw them and catch the mouse.
	constexpr float MenuTop = 0.40f, MenuStep = 0.07f;

	// Pool ball colours by number: cue ball, then 1-7 (9-15 repeat them as stripes).
	const FColor PoolColours[8] = {
		FColor(240, 236, 220), FColor(245, 190, 10), FColor(20, 60, 170), FColor(195, 25, 25),
		FColor(75, 30, 120), FColor(235, 105, 10), FColor(15, 110, 55), FColor(115, 20, 30)};
	const FColor SnookerColours[6] = {
		FColor(240, 200, 10), FColor(10, 110, 55), FColor(110, 55, 20), FColor(20, 60, 180), FColor(240, 110, 140), FColor(12, 12, 12)};
	const FColor SnookerRed(170, 8, 14);
	FColor PoolColour(int32 Number) { return Number == 8 ? FColor(12, 12, 12) : PoolColours[Number > 8 ? Number - 8 : Number]; }
}

APoolGameMode::APoolGameMode()
{
	DefaultPawnClass = APoolPawn::StaticClass();
	HUDClass = APoolHUD::StaticClass();
}

APoolPawn::APoolPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->SetFieldOfView(60.f);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Ball(TEXT("/Game/Materials/M_Ball"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Surface(TEXT("/Game/Materials/M_Surface"));
	CubeMesh = Cube.Object;
	SphereMesh = Sphere.Object;
	CylinderMesh = Cylinder.Object;
	BallMaterial = Ball.Object;
	SurfaceMaterial = Surface.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FeltFinder(TEXT("/Game/Materials/M_Felt"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> WoodFinder(TEXT("/Game/Materials/M_Wood"));
	FeltMaterial = FeltFinder.Object;
	WoodMaterial = WoodFinder.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowFinder(TEXT("/Game/Materials/M_Glow"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> FloorFinder(TEXT("/Game/Materials/M_Floor"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BrickFinder(TEXT("/Game/Materials/M_Brick"));
	GlowMaterial = GlowFinder.Object;
	FloorMaterial = FloorFinder.Object;
	BrickMaterial = BrickFinder.Object;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Floor(TEXT("/Game/Table/SM_Floor"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Walls(TEXT("/Game/Table/SM_Walls"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Panels(TEXT("/Game/Table/SM_Woodwork"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Dark(TEXT("/Game/Table/SM_Leather"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Brass(TEXT("/Game/Table/SM_Brass"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Ceiling(TEXT("/Game/Table/SM_Ceiling"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Bulbs(TEXT("/Game/Table/SM_Bulbs"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Shades(TEXT("/Game/Table/SM_Shades"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Rods(TEXT("/Game/Table/SM_Rods"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LampGlow(TEXT("/Game/Table/SM_LampGlow"));
	RoomMeshes = {Floor.Object, Walls.Object, Panels.Object, Dark.Object, Brass.Object, Ceiling.Object, Bulbs.Object,
		Shades.Object, Rods.Object, LampGlow.Object};

	static ConstructorHelpers::FObjectFinder<USoundBase> Click(TEXT("/Game/Sounds/S_Click"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Rail(TEXT("/Game/Sounds/S_Cushion"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Drop(TEXT("/Game/Sounds/S_Pocket"));
	static ConstructorHelpers::FObjectFinder<USoundBase> Tip(TEXT("/Game/Sounds/S_Cue"));
	ClickSound = Click.Object;
	CushionSound = Rail.Object;
	PocketSound = Drop.Object;
	CueSound = Tip.Object;
}

// Engine basic shapes are 100 cm across, so the scale is the size divided by 100.
UStaticMeshComponent* APoolPawn::AddMesh(UStaticMesh* Mesh, UMaterialInterface* Material, const FVector& Location,
	const FVector& SizeCm, const FLinearColor& Color, float Roughness)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(Mesh);
	C->SetupAttachment(RootComponent);
	C->SetRelativeLocation(Location);
	C->SetRelativeScale3D(SizeCm / 100.f);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->RegisterComponent();
	UMaterialInstanceDynamic* Dyn = C->CreateDynamicMaterialInstance(0, Material);
	Dyn->SetVectorParameterValue(TEXT("Color"), Color);
	Dyn->SetScalarParameterValue(TEXT("Roughness"), Roughness);
	return C;
}

void APoolPawn::BuildScene()
{
	const FLinearColor Felt(0.005f, 0.16f, 0.07f), Rubber(0.004f, 0.11f, 0.05f);
	const FLinearColor Leather(0.012f, 0.008f, 0.006f), Brass(0.75f, 0.52f, 0.2f), Chalk(0.55f, 0.55f, 0.5f);
	// Cloth, cushions, rails, pockets, castings and markings; the meshes are set per game.
	UMaterialInterface* const Materials[6] = {FeltMaterial, FeltMaterial, WoodMaterial, SurfaceMaterial, SurfaceMaterial, SurfaceMaterial};
	const FLinearColor Tints[6] = {Felt, Rubber, FLinearColor::White, Leather, Brass, Chalk};
	const float Rough[6] = {0.95f, 0.9f, 0.22f, 0.55f, 0.42f, 0.9f};
	for (int32 i = 0; i < 6; ++i)
		TableParts.Add(AddMesh(nullptr, Materials[i], FVector::ZeroVector, FVector(100), Tints[i], Rough[i]));
	Cast<UMaterialInstanceDynamic>(TableParts[4]->GetMaterial(0))->SetScalarParameterValue(TEXT("Metallic"), 1.f);
	TableParts[5]->SetCastShadow(false);

	BuildRoom();

	for (int32 i = 0; i < 22; ++i)
		BallMeshes.Add(AddMesh(SphereMesh, BallMaterial, FVector::ZeroVector, FVector(5), FLinearColor::White, 0.07f));

	Cue = AddMesh(CylinderMesh, SurfaceMaterial, FVector::ZeroVector, FVector(1.6f, 1.6f, 145),
		FLinearColor(0.45f, 0.24f, 0.08f), 0.3f);
	AimLine = AddMesh(CubeMesh, SurfaceMaterial, FVector::ZeroVector, FVector(1),
		FLinearColor(0.6f, 0.6f, 0.6f), 1.f);
	AimLine->SetCastShadow(false);
}

// Dresses the room for the current game: table meshes, ball set and lamps.
void APoolPawn::SetUpTable()
{
	const pool::Table& T = pool::GetTable(Match.game);
	const TCHAR* Name = Match.game == pool::Game::Snooker ? TEXT("Snooker") : Match.game == pool::Game::Pyramid ? TEXT("Pyramid") : TEXT("Pool");
	const TCHAR* Parts[6] = {TEXT("Cloth"), TEXT("Cushions"), TEXT("Rails"), TEXT("Pockets"), TEXT("Castings"), TEXT("Lines")};
	for (int32 i = 0; i < 6; ++i)
	{
		const bool bNone = i == 5 && Match.game == pool::Game::Pool;     // no markings on a pool table
		const FString Asset = FString::Printf(TEXT("SM_%s_%s"), Parts[i], Name);
		TableParts[i]->SetStaticMesh(bNone ? nullptr : LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Table/%s.%s"), *Asset, *Asset)));
	}

	for (int32 i = 0; i < 22; ++i)
	{
		FColor Color = PoolColours[0];
		float Stripe = 0.f, Number = i;                // 0: cue ball with red dots, <0: plain
		if (Match.game == pool::Game::Pool && i > 0)
		{
			Color = PoolColour(i);
			Stripe = i > 8 ? 1.f : 0.f;
		}
		else if (Match.game == pool::Game::Snooker && i > 0)
		{
			Color = i <= 15 ? SnookerRed : SnookerColours[i - 16];
			Number = -1.f;
		}
		else if (Match.game == pool::Game::Pyramid)
		{
			Color = i == 0 ? FColor(235, 180, 20) : FColor(238, 232, 212);
		}
		UMaterialInstanceDynamic* Skin = Cast<UMaterialInstanceDynamic>(BallMeshes[i]->GetMaterial(0));
		Skin->SetVectorParameterValue(TEXT("Color"), FLinearColor::FromSRGBColor(Color));
		Skin->SetScalarParameterValue(TEXT("Stripe"), Stripe);
		Skin->SetScalarParameterValue(TEXT("Number"), Number);
		BallMeshes[i]->SetRelativeScale3D(FVector(2 * T.R * M / 100.f));
		BallMeshes[i]->SetRelativeRotation(FRotator::ZeroRotator);
		BallMeshes[i]->SetVisibility(false);
		DropTime[i] = DropDuration;
	}

	LampCount = Match.game == pool::Game::Pool ? 2 : 3;
	const float Spacing = Match.game == pool::Game::Pool ? 130.f : 120.f;
	for (int32 i = 0; i < 3; ++i)
	{
		const float X = (i - (LampCount - 1) / 2.f) * Spacing;
		for (int32 Part = 0; Part < 3; ++Part) Lamps[3 * i + Part]->SetRelativeLocation(FVector(X, 0, 0));
		LampLights[i]->SetRelativeLocation(FVector(X, 0, 110));
		LampLights[i]->SetVisibility(i < LampCount);
	}
}

// The room is modelled in Scripts/make_room.py, in real size, with the cloth at z = 0.
void APoolPawn::BuildRoom()
{
	struct FPart { UMaterialInterface* Material; FLinearColor Color; float Roughness; float Metallic; };
	const FPart Parts[10] = {
		{FloorMaterial, FLinearColor::White, 0.35f, 0},                       // floor
		{BrickMaterial, FLinearColor::White, 0.8f, 0},                        // walls
		{WoodMaterial, FLinearColor(0.8f, 0.8f, 0.8f), 0.3f, 0},              // panelling, bar, stools, cue rack
		{SurfaceMaterial, FLinearColor(0.09f, 0.01f, 0.008f), 0.4f, 0},       // leather seats
		{SurfaceMaterial, FLinearColor(0.7f, 0.45f, 0.14f), 0.25f, 1},        // brass
		{SurfaceMaterial, FLinearColor(0.02f, 0.014f, 0.01f), 0.9f, 0},       // ceiling
		{GlowMaterial, FLinearColor(5.f, 3.1f, 1.2f), 0, 0},                  // wall lamps
		{SurfaceMaterial, FLinearColor(0.004f, 0.06f, 0.03f), 0.15f, 0.3f},   // table lamp shades
		{SurfaceMaterial, FLinearColor(0.7f, 0.45f, 0.14f), 0.25f, 1},        // table lamp rods
		{GlowMaterial, FLinearColor(6.f, 5.f, 3.6f), 0, 0},                   // table lamp diffusers
	};
	auto Part = [&](int32 i)
	{
		UStaticMeshComponent* C = AddMesh(RoomMeshes[i], Parts[i].Material, FVector::ZeroVector, FVector(100),
			Parts[i].Color, Parts[i].Roughness);
		Cast<UMaterialInstanceDynamic>(C->GetMaterial(0))->SetScalarParameterValue(TEXT("Metallic"), Parts[i].Metallic);
		if (i >= 6) C->SetCastShadow(false);
		return C;
	};
	for (int32 i = 0; i < 7; ++i) Part(i);

	// The lamps over the table; SetUpTable places them.
	for (int32 Lamp = 0; Lamp < 3; ++Lamp)
	{
		for (int32 i = 7; i < 10; ++i) Lamps.Add(Part(i));
		URectLightComponent* Light = NewObject<URectLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->SetRelativeRotation(FRotator(-90, 0, 0));
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(3.5f);
		Light->SetLightColor(FLinearColor(1.f, 0.9f, 0.76f));
		Light->SetSourceWidth(60.f);
		Light->SetSourceHeight(30.f);
		Light->SetAttenuationRadius(900.f);
		Light->RegisterComponent();
		LampLights.Add(Light);
	}

	// Warm light by the wall lamps, positions as in make_room.py.
	static const FVector Sconces[6] = {{-180, -325, 90}, {180, -325, 90}, {-180, 325, 90}, {180, 325, 90}, {-405, 0, 90}, {405, 0, 90}};
	for (const FVector& At : Sconces)
	{
		UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
		Light->SetupAttachment(RootComponent);
		Light->SetRelativeLocation(At);
		Light->SetIntensityUnits(ELightUnits::Candelas);
		Light->SetIntensity(5.f);
		Light->SetLightColor(FLinearColor(1.f, 0.68f, 0.38f));
		Light->SetAttenuationRadius(600.f);
		Light->SetSourceRadius(6.f);
		Light->RegisterComponent();
	}
}

void APoolPawn::BeginPlay()
{
	Super::BeginPlay();
	BuildScene();
	NewGame(Choice);                    // a racked table behind the menu
	bStarted = false;
	ShowMenu(Cast<APlayerController>(GetController()), true);
}

FVector APoolPawn::BallLocation(const pool::Ball& Ball) const
{
	return FVector(Ball.p.x * M, Ball.p.y * M, pool::GetTable(Match.game).R * M);
}

void APoolPawn::NewGame(pool::Game Game)
{
	if (Match.winner >= 0) ++Frames[Match.winner];
	Match = pool::Match();
	Match.game = Game;
	if (bTour) Match.player = (Frames[0] + Frames[1]) % 2;     // the break alternates
	Balls = pool::Rack(Game);
	Events.clear();
	LastShot.Balls.clear();
	BotPlan = TFuture<pool::Shot>();
	BotTime = 0.f;
	AimYaw = 0.f;
	Pitch = -28.f;
	Distance = Game == pool::Game::Pool ? 170.f : 220.f;
	Power = 0.f;
	Spin = FVector2D::ZeroVector;
	bPlacing = bShot = bTopView = false;
	bStarted = true;
	SetUpTable();
}

void APoolPawn::StartFromMenu()
{
	// The frame tally runs on while the same two keep playing the same game.
	if (bTour || Mode == 2 || Choice != Match.game || (Mode != 1) != bBot)
	{
		Frames[0] = Frames[1] = 0;
		Match.winner = -1;
	}
	bBot = Mode != 1;
	bTour = bDraw = Mode == 2;
	if (bTour) Tour.Start(Choice, FMath::Rand());
	NewGame(Choice);
}

// The draw screen and the end of a tournament frame: Space moves on.
bool APoolPawn::TourContinue(APlayerController* PC)
{
	if (!bTour || (!bDraw && (Match.winner < 0 || bShot))) return false;
	if (!PC->WasInputKeyJustPressed(EKeys::SpaceBar) && !PC->WasInputKeyJustPressed(EKeys::Enter) &&
		!(bDraw && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))) return bDraw;

	if (bDraw)
	{
		if (Tour.Over()) ShowMenu(PC, true);
		else
		{
			Frames[0] = Frames[1] = 0;
			Match.winner = -1;
			NewGame(Tour.game);
			bDraw = false;
		}
	}
	else if (Frames[Match.winner] + 1 < Tour.Race(Tour.round)) NewGame(Tour.game);
	else
	{
		Tour.Finish(Frames[0] + (Match.winner == 0), Frames[1] + (Match.winner == 1));
		bDraw = true;
	}
	return true;
}

void APoolPawn::ShowMenu(APlayerController* PC, bool bShow)
{
	bMenu = bShow;
	MenuRow = bStarted ? 3 : 2;
	if (!PC) return;
	PC->bShowMouseCursor = bShow;
	if (bShow) PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
	else PC->SetInputMode(FInputModeGameOnly());
}

// Rows: game, opponent, new game, resume, quit.
void APoolPawn::RunMenu(APlayerController* PC)
{
	auto Pressed = [PC](const FKey& A, const FKey& B) { return PC->WasInputKeyJustPressed(A) || PC->WasInputKeyJustPressed(B); };
	if (Pressed(EKeys::Up, EKeys::W)) MenuRow = (MenuRow + MenuRows() - 1) % MenuRows();
	if (Pressed(EKeys::Down, EKeys::S)) MenuRow = (MenuRow + 1) % MenuRows();
	int32 Change = int32(Pressed(EKeys::Right, EKeys::D)) - int32(Pressed(EKeys::Left, EKeys::A));
	bool bAccept = Pressed(EKeys::Enter, EKeys::SpaceBar);

	float X = 0, Y = 0;
	int32 Width = 0, Height = 0;
	PC->GetViewportSize(Width, Height);
	if (Height > 0 && PC->GetMousePosition(X, Y))
	{
		const int32 Under = FMath::FloorToInt((Y / Height - MenuTop) / MenuStep);
		const bool bOn = Under >= 0 && Under < MenuRows() && FMath::Abs(X - Width / 2.f) < Height * 0.35f;
		if (bOn && FVector2D(X, Y) != LastMouse) MenuRow = Under;
		LastMouse = FVector2D(X, Y);
		if (bOn && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))
		{
			MenuRow = Under;
			bAccept = true;
		}
	}

	if (bAccept && MenuRow < 2) Change = 1;
	if (Change != 0 && MenuRow == 0) Choice = pool::Game((int32(Choice) + 3 + Change) % 3);
	if (Change != 0 && MenuRow == 1) Mode = (Mode + 3 + Change) % 3;
	if (PC->WasInputKeyJustPressed(EKeys::Escape) && bStarted) ShowMenu(PC, false);
	if (!bAccept) return;
	if (MenuRow == 2)
	{
		StartFromMenu();
		ShowMenu(PC, false);
	}
	else if (MenuRow == 3 && bStarted) ShowMenu(PC, false);
	else if (MenuRow == 4) UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
}

void APoolPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) return;

	if (bMenu)
	{
		if (!PC->bShowMouseCursor) ShowMenu(PC, true);    // the controller may arrive after BeginPlay
		RunMenu(PC);
		UpdateView(DeltaSeconds);
		return;
	}
	if (PC->WasInputKeyJustPressed(EKeys::Escape))
	{
		ShowMenu(PC, true);
		return;
	}
	if (TourContinue(PC))
	{
		UpdateView(DeltaSeconds);
		return;
	}
	if (PC->WasInputKeyJustPressed(EKeys::Tab)) bTopView = !bTopView;
	if (PC->WasInputKeyJustPressed(EKeys::BackSpace) && !bTour) Retake();
	const bool bBotTurn = bBot && Match.player == 1 && Match.winner < 0 && !bShot;
	// B picks the cue ball up again, as long as the player still has ball in hand.
	if (PC->WasInputKeyJustPressed(EKeys::B) && Match.ballInHand && !bShot && !bBotTurn) bPlacing = !bPlacing;

	if (bShot)
	{
		LookAround(PC);
		RunBalls(DeltaSeconds);
	}
	else if (bBotTurn) BotTurn(DeltaSeconds);
	else if (bPlacing) PlaceCueBall(PC);
	else if (Match.winner < 0) AimAndShoot(PC, DeltaSeconds);

	UpdateView(DeltaSeconds);
}

void APoolPawn::LookAround(APlayerController* PC)
{
	float MouseX = 0, MouseY = 0;
	PC->GetInputMouseDelta(MouseX, MouseY);
	MouseTravel += FMath::Abs(MouseX) + FMath::Abs(MouseY);
	ViewYaw += MouseX * 1.5f;
	Pitch = FMath::Clamp(Pitch + MouseY * 1.5f, -75.f, -8.f);
	const int32 Wheel = int32(PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)) - int32(PC->WasInputKeyJustPressed(EKeys::MouseScrollDown));
	Distance = FMath::Clamp(Distance - Wheel * 15.f, 60.f, 350.f);
}

void APoolPawn::RunBalls(float DeltaSeconds)
{
	// Rotate each ball by its spin, then advance the physics.
	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	for (int32 i = 0; i < int32(Balls.size()); ++i)
	{
		const FVector W(Balls[i].w.x, Balls[i].w.y, Balls[i].w.z);
		const float Rate = W.Size();
		if (Rate > 0)
			BallMeshes[i]->SetRelativeRotation(FQuat(W / Rate, Rate * Dt) * BallMeshes[i]->GetRelativeRotation().Quaternion());
	}

	const size_t Before = Events.size();
	pool::Step(pool::GetTable(Match.game), Balls, Dt, &Events);
	for (size_t i = Before; i < Events.size(); ++i)
	{
		const pool::Event& E = Events[i];
		const float Volume = FMath::Clamp(E.speed / 3.0, 0.05, 1.0);
		const float Pitched = FMath::FRandRange(0.95f, 1.05f);
		if (E.type == pool::Event::Hit) UGameplayStatics::PlaySound2D(this, ClickSound, Volume, Pitched);
		else if (E.type == pool::Event::Cushion) UGameplayStatics::PlaySound2D(this, CushionSound, Volume, Pitched);
		else
		{
			UGameplayStatics::PlaySound2D(this, PocketSound, 0.8f, Pitched);
			DropTime[E.a] = 0.f;
		}
	}

	if (!pool::Moving(Balls))
	{
		for (pool::Ball& B : Balls) B.w = {};
		pool::Judge(Match, Balls, Events);
		bShot = false;
		AimYaw = ViewYaw;               // the next aim starts where the player is looking
		bPlacing = Match.ballInHand && !(bBot && Match.player == 1);
	}
}

// Move the cue ball with the mouse, seen from above, inside the area the rules allow.
void APoolPawn::PlaceCueBall(APlayerController* PC)
{
	float MouseX = 0, MouseY = 0;
	PC->GetInputMouseDelta(MouseX, MouseY);
	const double Step = PC->IsInputKeyDown(EKeys::LeftShift) ? 0.004 : 0.025;
	pool::Ball& CueBall = Balls[Match.cue];
	double X = CueBall.p.x + MouseX * Step, Y = CueBall.p.y - MouseY * Step;
	pool::Constrain(Match, X, Y);
	if (pool::Free(pool::GetTable(Match.game), Balls, Match.cue, X, Y))
	{
		CueBall.p.x = X;
		CueBall.p.y = Y;
	}
	if (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)) bPlacing = false;
}

void APoolPawn::AimAndShoot(APlayerController* PC, float DeltaSeconds)
{
	float MouseX = 0, MouseY = 0;
	PC->GetInputMouseDelta(MouseX, MouseY);
	const bool bFine = PC->IsInputKeyDown(EKeys::LeftShift);
	AimYaw += MouseX * (bFine ? 0.15f : 1.5f);
	Pitch = FMath::Clamp(Pitch + MouseY * 1.5f, -75.f, -8.f);

	// Pyramid: Q and E choose which ball to strike (not on the break).
	const int32 Pick = int32(PC->WasInputKeyJustPressed(EKeys::E)) - int32(PC->WasInputKeyJustPressed(EKeys::Q));
	if (Pick != 0 && Match.game == pool::Game::Pyramid && !Match.breaking)
	{
		const int32 N = int32(Balls.size());
		do Match.cue = (Match.cue + N + Pick) % N;
		while (Balls[Match.cue].pocketed);
	}

	// Power: hold Ctrl to build it up, it stays when released. Ctrl + wheel adjusts by 1%.
	const bool bCtrl = PC->IsInputKeyDown(EKeys::LeftControl) || PC->IsInputKeyDown(EKeys::RightControl);
	const int32 Wheel = int32(PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)) - int32(PC->WasInputKeyJustPressed(EKeys::MouseScrollDown));
	if (bCtrl) Power = FMath::Clamp(Power + (Wheel ? Wheel * 0.01f : DeltaSeconds / ChargeTime), 0.f, 1.f);
	else Distance = FMath::Clamp(Distance - Wheel * 15.f, 60.f, 350.f);
	if (PC->WasInputKeyJustPressed(EKeys::RightMouseButton)) Power = 0.f;

	auto Down = [PC](const FKey& A, const FKey& B) { return PC->IsInputKeyDown(A) || PC->IsInputKeyDown(B) ? 1.f : 0.f; };
	Spin.X += (Down(EKeys::D, EKeys::Right) - Down(EKeys::A, EKeys::Left)) * 0.5f * DeltaSeconds;
	Spin.Y += (Down(EKeys::W, EKeys::Up) - Down(EKeys::S, EKeys::Down)) * 0.5f * DeltaSeconds;
	if (Spin.Size() > MaxSpin) Spin *= MaxSpin / Spin.Size();
	if (PC->WasInputKeyJustPressed(EKeys::X)) Spin = FVector2D::ZeroVector;

	if (Power > 0 && (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) || PC->WasInputKeyJustPressed(EKeys::SpaceBar)))
	{
		const FVector Aim = FRotator(0, AimYaw, 0).Vector();
		LastShot = {Balls, Match, AimYaw, Power, Spin};
		Shoot(Aim.X, Aim.Y, MaxShotSpeed * FMath::Max(Power, 0.03f), Spin.X, Spin.Y);
	}
}

// Back to just before the last shot, with the same aim, power and spin. Against the
// computer this also takes back its reply.
void APoolPawn::Retake()
{
	if (LastShot.Balls.empty()) return;
	Balls = LastShot.Balls;
	Match = LastShot.Match;
	AimYaw = LastShot.AimYaw;
	Power = LastShot.Power;
	Spin = LastShot.Spin;
	Events.clear();
	BotPlan = TFuture<pool::Shot>();
	BotTime = 0.f;
	bShot = bPlacing = false;
	for (float& Time : DropTime) Time = DropDuration;
}

void APoolPawn::Shoot(float DirX, float DirY, float Speed, float Side, float Height)
{
	pool::Strike(pool::GetTable(Match.game), Balls[Match.cue], DirX, DirY, Speed, Side, Height);
	UGameplayStatics::PlaySound2D(this, CueSound, FMath::Clamp(Speed / 4.f, 0.15f, 1.f));
	Events.clear();
	Power = 0.f;
	Spin = FVector2D::ZeroVector;
	bShot = true;
	ViewYaw = AimYaw;
	MouseTravel = 0.f;
	Pivot = BallLocation(Balls[Match.cue]);
	Match.ballInHand = false;
	Match.message = "";
}

// Think on a worker thread, then show the aim and power for a moment before striking.
void APoolPawn::BotTurn(float DeltaSeconds)
{
	if (!BotPlan.IsValid())
	{
		BotPlan = Async(EAsyncExecution::Thread, [Table = Balls, State = Match] { return pool::Choose(Table, State); });
		BotTime = 0.f;
		return;
	}
	if (!BotPlan.IsReady()) return;

	const pool::Shot S = BotPlan.Get();
	Match.cue = S.cue;
	Balls[S.cue].p.x = S.cueX;
	Balls[S.cue].p.y = S.cueY;
	const float Wanted = FMath::RadiansToDegrees(FMath::Atan2(S.dirY, S.dirX));
	BotTime += DeltaSeconds;
	AimYaw += FMath::FindDeltaAngleDegrees(AimYaw, Wanted) * FMath::Min(DeltaSeconds * 5.f, 1.f);
	Power = S.speed / MaxShotSpeed * FMath::Clamp(BotTime - 0.8f, 0.f, 1.f);
	Spin = FVector2D(S.side, S.height);
	if (BotTime < 2.2f) return;

	// Box-Muller: a normally distributed aiming error keeps the bot beatable.
	const float Error = FMath::Sqrt(-2.f * FMath::Loge(FMath::FRandRange(0.0001f, 1.f))) * FMath::Cos(FMath::FRandRange(0.f, 2.f * PI)) *
		(bTour ? float(pool::Field[Tour.Opponent()].error) : BotError);
	AimYaw = Wanted + Error;
	const FVector Aim = FRotator(0, AimYaw, 0).Vector();
	BotPlan = TFuture<pool::Shot>();
	Shoot(Aim.X, Aim.Y, S.speed, S.side, S.height);
}

void APoolPawn::UpdateView(float DeltaSeconds)
{
	const pool::Table& T = pool::GetTable(Match.game);
	const float BallR = T.R * M, HalfL = T.Length / 2 * M, HalfW = T.Width / 2 * M;
	for (int32 i = 0; i < int32(Balls.size()); ++i)
	{
		FVector At = BallLocation(Balls[i]);
		bool bVisible = !Balls[i].pocketed;
		if (Balls[i].pocketed && DropTime[i] < DropDuration)
		{
			// Slide towards the middle of the nearest pocket and fall (positions as in make_table.py).
			DropTime[i] += DeltaSeconds;
			const bool bSide = FMath::Abs(At.X) < HalfL / 2;
			const FVector Hole(bSide ? 0.f : FMath::Sign(At.X) * (HalfL + 1.5f), FMath::Sign(At.Y) * (HalfW + (bSide ? 4.5f : 1.5f)), BallR);
			At = FMath::Lerp(At, Hole, FMath::Min(DropTime[i] / 0.2f, 1.f));
			At.Z = FMath::Max(BallR - 490.f * FMath::Square(DropTime[i]), -9.f);
			bVisible = true;
		}
		BallMeshes[i]->SetVisibility(bVisible);
		BallMeshes[i]->SetRelativeLocation(At);
	}

	const FVector CueBall = BallLocation(Balls[Match.cue]);
	const FVector Aim = FRotator(0, AimYaw, 0).Vector();
	const bool bAiming = !bMenu && !bDraw && !bShot && !bPlacing && Match.winner < 0;
	Cue->SetVisibility(bAiming);
	AimLine->SetVisibility(bAiming);
	if (bAiming)
	{
		const FVector Back = (-Aim + FVector(0, 0, 0.12f)).GetSafeNormal();
		const FVector Offset = FVector(-Aim.Y, Aim.X, 0) * Spin.X * BallR + FVector(0, 0, Spin.Y * BallR);
		Cue->SetRelativeLocation(CueBall + Offset + Back * (BallR + 1.5f + 30.f * Power + 72.5f));
		Cue->SetRelativeRotation(FRotationMatrix::MakeFromZ(Back).Rotator());

		// Guide line up to the first ball or cushion.
		float Length = 0.f;
		for (; Length < 450.f; Length += 0.5f)
		{
			const FVector P = CueBall + Aim * Length;
			bool bHit = FMath::Abs(P.X) > HalfL - BallR || FMath::Abs(P.Y) > HalfW - BallR;
			for (int32 i = 0; i < int32(Balls.size()) && !bHit; ++i)
				bHit = i != Match.cue && !Balls[i].pocketed && FVector::Dist(P, BallLocation(Balls[i])) < 2 * BallR;
			if (bHit) break;
		}
		AimLine->SetRelativeLocation(CueBall + Aim * (Length / 2) - FVector(0, 0, BallR - 0.1f));
		AimLine->SetRelativeRotation(FRotator(0, AimYaw, 0));
		AimLine->SetRelativeScale3D(FVector(Length, 0.25f, 0.05f) / 100.f);
	}

	const bool bOverhead = !bMenu && !bDraw && (bTopView || bPlacing);
	// Wide enough to see the whole table from just under the ceiling.
	Camera->SetFieldOfView(bOverhead ? 2.f * FMath::RadiansToDegrees(FMath::Atan((HalfL + 22.f) / 255.f)) : 60.f);
	if (bMenu || bDraw)
	{
		const FVector At(-290, -230, 80);
		Camera->SetRelativeLocationAndRotation(At, (FVector(20, 0, 0) - At).Rotation());
	}
	else if (bOverhead)
	{
		Camera->SetRelativeLocationAndRotation(FVector(0, 0, 260), FRotator(-90, -90, 0));
	}
	else
	{
		// While the balls run the camera stands still; once the mouse moves it orbits the table.
		if (bShot && MouseTravel > 1.f) Pivot = FMath::VInterpTo(Pivot, FVector(0, 0, BallR), DeltaSeconds, 3.f);
		const FRotator View(Pitch, bShot ? ViewYaw : AimYaw, 0);
		const FVector Target = bShot ? Pivot : Balls[Match.cue].pocketed ? FVector::ZeroVector : CueBall;
		// Stay inside the room: below the beams, off the walls and in front of the bar.
		const FVector Free = Target - View.Vector() * Distance;
		const FVector At(FMath::Clamp(Free.X, -300.0, 400.0), FMath::Clamp(Free.Y, -320.0, 320.0), FMath::Min(Free.Z, 255.0));
		Camera->SetRelativeLocationAndRotation(At, (Target - At).Rotation());
	}
	const bool bAbove = Camera->GetRelativeLocation().Z > 85.f;
	for (int32 i = 0; i < Lamps.Num(); ++i) Lamps[i]->SetVisibility(!bAbove && i / 3 < LampCount);
}

APoolHUD::APoolHUD()
{
	static ConstructorHelpers::FObjectFinder<UFont> Font(TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	Roboto = Font.Object;
}

void APoolHUD::Label(const FString& Text, float X, float Y, float Size, const FLinearColor& Color, float Align, bool bBold)
{
	// Rendered from the TrueType font at the final pixel size, so it stays sharp.
	const FSlateFontInfo Info(Roboto, Size * U * 0.75f, bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")));
	FCanvasTextItem Item(FVector2D::ZeroVector, FText::FromString(Text), Info, Color);
	const FVector2D Extent = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Info);
	Item.Position = FVector2D(FMath::RoundToFloat(X * U - Extent.X * Align), FMath::RoundToFloat(Y * U - Extent.Y / 2));
	Item.EnableShadow(FLinearColor(0, 0, 0, Color.GetLuminance() > 0.2f ? 0.6f : 0.f));
	Canvas->DrawItem(Item);
}

void APoolHUD::Box(float X, float Y, float W, float H, const FLinearColor& Color)
{
	DrawRect(Color, X * U, Y * U, W * U, H * U);
}

void APoolHUD::Disc(float X, float Y, float Radius, const FLinearColor& Color)
{
	FCanvasNGonItem Item(FVector2D(X, Y) * U, FVector2D(Radius * U), 32, Color);
	Canvas->DrawItem(Item);
}

namespace
{
	const FLinearColor White(0.92f, 0.92f, 0.92f), Grey(0.28f, 0.3f, 0.36f), Gold(1.f, 0.66f, 0.06f);
	const FLinearColor Navy(0.006f, 0.011f, 0.036f, 0.94f), Slate(0.018f, 0.03f, 0.08f, 0.94f);
	const FLinearColor Ink(0.004f, 0.006f, 0.02f), Paper(0.82f, 0.83f, 0.86f), Red(0.35f, 0.008f, 0.012f, 0.95f);
}

void APoolHUD::DrawMenu(const APoolPawn& Game)
{
	const float W = Canvas->SizeX / U, H = Canvas->SizeY / U, Mid = W / 2;
	Box(Mid - H * 0.38f, H * 0.2f, H * 0.76f, H * 0.62f, Navy);
	Box(Mid - H * 0.38f, H * 0.2f, H * 0.76f, 5, Gold);
	Label(TEXT("CUE SPORTS"), Mid, H * 0.29f, 60, Gold);
	const TCHAR* Names[3] = {TEXT("8-Ball Pool"), TEXT("Snooker"), TEXT("Russian Pyramid")};
	const FString Rows[5] = {
		FString::Printf(TEXT("Game:  <  %s  >"), Names[int32(Game.Choice)]),
		FString::Printf(TEXT("Opponent:  <  %s  >"), Game.Mode == 0 ? TEXT("Computer") : Game.Mode == 1 ? TEXT("Two players") : TEXT("Tournament")),
		Game.Mode == 2 ? TEXT("New tournament") : TEXT("New game"), TEXT("Resume"), TEXT("Quit")};
	for (int32 i = 0; i < Game.MenuRows(); ++i)
	{
		const float Y = H * (MenuTop + MenuStep * (i + 0.5f));
		if (i == Game.MenuRow) Box(Mid - H * 0.35f, Y - H * MenuStep * 0.45f, H * 0.7f, H * MenuStep * 0.9f, Slate);
		Label(Rows[i], Mid, Y, 32, i == Game.MenuRow ? Gold : i == 3 && !Game.bStarted ? Grey : White);
	}
}

// The scoreboard, laid out like a television broadcast: names outside, scores beside
// the frame tally in the middle, and a thin line of detail underneath.
void APoolHUD::DrawBoard(const APoolPawn& Game)
{
	const pool::Match& Match = Game.Match;
	const float Mid = Canvas->SizeX / U / 2, Top = Canvas->SizeY / U - 90;
	constexpr float NameW = 270, ScoreW = 80, FrameW = 160, RowH = 46, SubH = 30;
	const bool bSnooker = Match.game == pool::Game::Snooker, bPyramid = Match.game == pool::Game::Pyramid;

	Box(Mid - FrameW / 2, Top, FrameW, RowH, Red);
	Box(Mid - FrameW / 2, Top + RowH, FrameW, SubH, Ink);
	Label(Game.bTour ? FString::Printf(TEXT("RACE TO %d"), Game.Tour.Race(Game.Tour.round)) : FString(TEXT("FRAMES")),
		Mid, Top + RowH / 2, Game.bTour ? 13 : 15, White);

	for (int32 P = 0; P < 2; ++P)
	{
		const float Side = P ? 1.f : -1.f;
		const float ScoreX = Mid + Side * (FrameW / 2 + ScoreW / 2);
		const float NameX = Mid + Side * (FrameW / 2 + ScoreW + NameW / 2);
		const float Outer = NameX + Side * (NameW / 2 - 18);          // where text starts, from the outside in
		const bool bTurn = Match.player == P && Match.winner < 0;

		Box(NameX - NameW / 2, Top, NameW, RowH, bTurn ? Slate : Navy);
		Box(NameX - NameW / 2, Top + RowH, NameW, SubH, Navy);
		if (bTurn)
		{
			Box(NameX - NameW / 2, Top - 4, NameW, 4, Gold);
			Disc(NameX - Side * (NameW / 2 - 20), Top + RowH / 2, 7, Paper);     // at the table: a small cue ball
		}
		const FString Name = !Game.bBot ? FString::Printf(TEXT("PLAYER %d"), P + 1) : !P ? FString(TEXT("YOU"))
			: Game.bTour ? FString(UTF8_TO_TCHAR(pool::Field[Game.Tour.Opponent()].name)) : FString(TEXT("COMPUTER"));
		Label(Name, Outer, Top + RowH / 2, 25, Match.winner == P ? Gold : White, P ? 1.f : 0.f);

		int32 Score = Match.score[P];
		if (!bSnooker && !bPyramid)
			Score = Match.group[P] == pool::Group::Open ? 0 : 7 - pool::Left(Game.Balls, Match.group[P]);
		Box(ScoreX - ScoreW / 2, Top, ScoreW, RowH + SubH, bTurn ? Gold : Paper);
		Label(FString::FromInt(Score), ScoreX, Top + (RowH + SubH) / 2, 46, Ink);
		Label(FString::FromInt(Game.Frames[P] + (Match.winner == P)), Mid + Side * 56, Top + RowH / 2, 28, Gold);

		const float SubY = Top + RowH + SubH / 2;
		if (bPyramid)
		{
			// One pip for each ball needed.
			for (int32 i = 0; i < pool::PyramidTarget; ++i)
				Disc(Outer - Side * (8 + 22 * i), SubY, 8, i < Match.score[P] ? Paper : Grey);
		}
		else if (bSnooker)
		{
			if (!bTurn) continue;
			const std::vector<int> On = pool::Targets(Game.Balls, Match);
			const TCHAR* Colours[6] = {TEXT("YELLOW"), TEXT("GREEN"), TEXT("BROWN"), TEXT("BLUE"), TEXT("PINK"), TEXT("BLACK")};
			const bool bRed = !Match.onColour && !On.empty() && On[0] <= 15;
			const FString What = Match.onColour ? TEXT("COLOUR") : bRed || On.empty() ? TEXT("RED") : Colours[On[0] - 16];
			if (Match.onColour)
				for (int32 i = 0; i < 6; ++i) Disc(Outer - Side * (4 + 9 * i), SubY, 6, FLinearColor::FromSRGBColor(SnookerColours[i]));
			else
				Disc(Outer - Side * 8, SubY, 8, FLinearColor::FromSRGBColor(bRed || On.empty() ? SnookerRed : SnookerColours[On[0] - 16]));
			Label(Match.onColour ? What : TEXT("ON ") + What, Outer - Side * (Match.onColour ? 64 : 24), SubY, 17, White, P ? 1.f : 0.f);
			if (Match.run > 0)
				Label(FString::Printf(TEXT("BREAK %d"), Match.run), NameX - Side * (NameW / 2 - 14), SubY, 18, Gold, P ? 0.f : 1.f);
		}
		else if (Match.group[P] == pool::Group::Open)
		{
			Label(TEXT("OPEN TABLE"), Outer, SubY, 16, Grey * 2.f, P ? 1.f : 0.f);
		}
		else
		{
			// The balls this player still has to pot; the 8 once the group is cleared.
			const int32 First = Match.group[P] == pool::Group::Solids ? 1 : 9;
			TArray<int32> Left;
			for (int32 i = First; i < First + 7; ++i)
				if (!Game.Balls[i].pocketed) Left.Add(i);
			if (Left.IsEmpty()) Left.Add(8);
			for (int32 i = 0; i < Left.Num(); ++i)
			{
				const float X = Outer - Side * (10 + 27 * i);
				const FLinearColor Colour = FLinearColor::FromSRGBColor(PoolColour(Left[i]));
				Disc(X, SubY, 12, Left[i] > 8 ? Paper : Colour);
				if (Left[i] > 8) Box(X - 10.5f, SubY - 6, 21, 12, Colour);
				Disc(X, SubY, 7, Paper);
				Label(FString::FromInt(Left[i]), X, SubY, 11, Ink);
			}
		}
	}

	FString Detail = bPyramid ? TEXT("FIRST TO 8") : TEXT("8-BALL");
	if (bSnooker)
	{
		int32 Reds = 0, Colours = 0;
		for (int32 i = 1; i <= 15; ++i) Reds += !Game.Balls[i].pocketed;
		for (int32 i = 16; i <= 21; ++i) Colours += Game.Balls[i].pocketed ? 0 : pool::SnookerValue(i);
		const bool bReds = Reds > 0 || Match.onColour;
		Detail = FString::Printf(TEXT("REMAINING %d"), bReds ? Reds * 8 + 27 + (Match.onColour ? 7 : 0) : Colours);
	}
	else if (Match.run > 1) Detail = FString::Printf(TEXT("%d IN A ROW"), Match.run);
	Label(Detail, Mid, Top + RowH + SubH / 2, 16, White);
}

void APoolHUD::DrawTour(const APoolPawn& Game)
{
	const pool::Tournament& Tour = Game.Tour;
	const float Mid = Canvas->SizeX / U / 2;
	constexpr float ColW = 260, Gap = 40, RowH = 38, Left = -(4 * ColW + 3 * Gap) / 2;
	Box(Mid - 630, 80, 1260, 740, Navy);
	Box(Mid - 630, 80, 1260, 5, Gold);
	const TCHAR* Games[3] = {TEXT("8-BALL"), TEXT("SNOOKER"), TEXT("PYRAMID")};
	Label(FString::Printf(TEXT("%s CUP"), Games[int32(Tour.game)]), Mid, 140, 48, Gold);

	const TCHAR* Rounds[4] = {TEXT("QUARTER-FINALS"), TEXT("SEMI-FINALS"), TEXT("FINAL"), TEXT("CHAMPION")};
	for (int32 R = 0; R < 4; ++R)
	{
		const float X = Mid + Left + R * (ColW + Gap);
		Label(Rounds[R], X + ColW / 2, 210, 20, White);
		const int32 Matches = R < 3 ? 4 >> R : 1;
		for (int32 N = 0; N < Matches; ++N)
		{
			const float Centre = 245 + 480.f / Matches * (N + 0.5f);
			for (int32 Side = 0; Side < (R < 3 ? 2 : 1); ++Side)
			{
				const int32 Slot = 2 * N + Side;
				const float Y = R < 3 ? Centre - RowH + Side * (RowH + 2) : Centre - RowH / 2;
				const bool bKnown = R <= Tour.round, bPlayed = R < Tour.round && R < 3;
				const bool bYou = bKnown && Tour.slot[R][Slot] == 0;
				Box(X, Y, ColW, RowH, bYou ? FLinearColor(0.12f, 0.08f, 0.01f) : Slate);
				if (!bKnown) continue;
				const bool bLost = bPlayed && Tour.frames[R][Slot] < Tour.frames[R][Slot ^ 1];
				const FLinearColor Colour = bYou || R == 3 ? Gold : bLost ? Grey * 1.6f : White;
				Label(UTF8_TO_TCHAR(pool::Field[Tour.slot[R][Slot]].name), X + 16, Y + RowH / 2, 21, Colour, 0.f);
				if (bPlayed) Label(FString::FromInt(Tour.frames[R][Slot]), X + ColW - 16, Y + RowH / 2, 22, Colour, 1.f);
			}
		}
	}

	FString Next;
	if (!Tour.Over())
		Next = FString::Printf(TEXT("%s:  you against %s,  race to %d"), Tour.round == 0 ? TEXT("Quarter-final") : Tour.round == 1 ? TEXT("Semi-final") : TEXT("Final"),
			UTF8_TO_TCHAR(pool::Field[Tour.Opponent()].name), Tour.Race(Tour.round));
	else
		Next = Tour.out ? FString::Printf(TEXT("You are out. %s takes the cup"), UTF8_TO_TCHAR(pool::Field[Tour.slot[3][0]].name)) : FString(TEXT("You win the cup!"));
	Label(Next, Mid, 755, 28, White);
	Label(Tour.Over() ? TEXT("Space for the menu") : TEXT("Space to play    Esc menu"), Mid, 795, 18, Gold);
}

void APoolHUD::DrawHUD()
{
	Super::DrawHUD();
	const APoolPawn* Game = Cast<APoolPawn>(GetOwningPawn());
	if (!Game || !Canvas || Game->Balls.empty()) return;

	U = Canvas->SizeY / 900.f;
	if (Game->bMenu)
	{
		DrawMenu(*Game);
		return;
	}
	if (Game->bDraw)
	{
		DrawTour(*Game);
		return;
	}
	const pool::Match& Match = Game->Match;
	const float W = Canvas->SizeX / U, H = Canvas->SizeY / U;
	DrawBoard(*Game);

	FString Keys = TEXT("Ctrl power    click shoot    right click reset    WASD spin    X centre    B move cue ball    Tab top view    Backspace retake    Esc menu");
	if (Game->bTour) Keys.ReplaceInline(TEXT("    Backspace retake"), TEXT(""));
	if (Match.game == pool::Game::Pyramid) Keys = TEXT("Q/E choose ball    ") + Keys;
	Label(Keys, W / 2, 16, 14, FLinearColor(0.6f, 0.6f, 0.6f, 0.8f), 0.5f, false);

	// Referee's calls in a strap under the key help.
	FString Status = UTF8_TO_TCHAR(Match.message);
	if (Match.winner >= 0)
	{
		const FString Winner = !Game->bBot ? FString::Printf(TEXT("Player %d wins"), Match.winner + 1) : FString(Match.winner ? TEXT("The computer wins") : TEXT("You win"));
		Status = FString::Printf(TEXT("%s. %s!  Esc for the menu"), *Status, *Winner);
		if (Game->bTour)
		{
			const bool bMatch = Game->Frames[Match.winner] + 1 >= Game->Tour.Race(Game->Tour.round);
			const FString Who = Match.winner ? FString(UTF8_TO_TCHAR(pool::Field[Game->Tour.Opponent()].name)) + TEXT(" wins") : FString(TEXT("You win"));
			Status = FString::Printf(TEXT("%s the %s!  Space to continue"), *Who, bMatch ? TEXT("match") : TEXT("frame"));
		}
	}
	else if (Game->bPlacing)
		Status += Status.IsEmpty() ? TEXT("Place the cue ball and click") : TEXT("  -  place the cue ball and click");
	if (!Status.IsEmpty())
	{
		Box(W / 2 - 300, 34, 600, 34, Status.StartsWith(TEXT("Foul")) ? Red : Navy);
		Label(Status, W / 2, 51, 20, White);
	}

	// Power bar.
	Label(FString::Printf(TEXT("Power %d%%"), FMath::RoundToInt(Game->Power * 100)), 20, H - 58, 18, White, 0.f);
	Box(20, H - 42, 240, 18, FLinearColor(0, 0, 0, 0.6f));
	Box(20, H - 42, 240 * Game->Power, 18, Gold);

	// Where the tip hits the cue ball.
	const float X = W - 90, Y = H - 90;
	Disc(X, Y, 60, FLinearColor(0.75f, 0.73f, 0.65f));
	Disc(X + Game->Spin.X * 60, Y - Game->Spin.Y * 60, 9, FLinearColor(0.6f, 0.02f, 0.02f));
}
