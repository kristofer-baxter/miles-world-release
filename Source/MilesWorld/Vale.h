#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/HUD.h"
#include "GameFramework/SaveGame.h"
#include "Vale.generated.h"

class UCameraComponent;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;

namespace Vale
{
    constexpr int Bottom=-256, Starter=128, Size=1280, Height=64, Chunk=16, Across=Size/Chunk, Sea=14;
    constexpr int Origin=(Size-Starter)/2, Limit=Size-Origin;
    enum Block : uint8
    {
        Air, Meadow, Loam, Granite, Cedar, Needles, Boards, Sand, Brick, Lantern,
        Birch, Honey, Snow, Slate, Water, Clay, Moss, Copper, Marble,
        Ocean, Sun, Coral, Mint, Plum, Coal, Ruby, Frost, Gold,
        Practice, Bed, Chest, Table, Chair, Shelf, BedEnd, Lever, Wire, Rotor, Ram, ChargeBox, EchoBox, Beacon, LiveLever, Shaft, Hatch, Reliquary, LaserBlock, Snare, Spikes, Count, GrassEdge=Count, Rings, White
    };
    const TCHAR* Name(int Id);
    int Hardness(int Id);
    int Strength(int Id);
    const TCHAR* TierName(int Tier);
    int Tile(int Id,int Up);
    constexpr int Index(int X,int Y,int Z) { return X+Origin + Size*(Y+Origin+Size*Z); }
    inline bool In(FIntVector P) { return P.X>=-Origin && P.Y>=-Origin && P.Z>=Bottom && P.X<Limit && P.Y<Limit && P.Z<Height; }
    // Direction indices are stored in the world save. Zero keeps legacy motors upright.
    inline const FIntVector MachineAxes[]={{0,0,1},{1,0,0},{0,1,0},{-1,0,0},{0,-1,0},{0,0,-1}};
    inline const TCHAR* const AxisNames[]={TEXT("Up"),TEXT("East +X"),TEXT("South +Y"),TEXT("West -X"),TEXT("North -Y"),TEXT("Down")};
    constexpr int Device(int I){return I<7?int(Lever)+I:int(LaserBlock)+I-7;}
    struct Siege {const TCHAR* Title;const TCHAR* Detail;int Build, Waves, Seconds, Mob, Cap;};
    extern const Siege Trials[8];
    struct RotorAssembly
    {
        TArray<FIntVector> Blocks, Sweep;
        TMap<FIntVector,FIntVector> Tips; // spike cell -> local outward normal
        TMap<int,float> NextHit;
        double Radius=0;
        uint32 Revision=0;
        bool Paused=false,Spindle=false;
    };
    struct Critter
    {
        FVector Pos=FVector(0,0,-1), Goal=FVector::ZeroVector;
        TArray<FBox> Parts, Hull;
        FBox Bounds{ForceInit};
        int LegsStart=0;
        bool DetailedCoat=false, HeavyGrip=false;
        TArray<FVector> Waypoints;
        FVector RouteGoal=FVector::ZeroVector;
        float ReplanIn=0;
        float Detour=0, Sidestep=0, RamIn=0, Panic=0, Alert=0, Bite=0, Windup=0;
        bool Crowned=false;
        int KitTier=0, DuelTarget=-1;
        float ClashWait=0, ClashDraw=0, StrikePose=0;
        int Beat=0;
        float ChainLeft=0;
        void BeginBlow(int Id){
            Beat=ChainLeft>0?(Beat+1)%3:Id%3;
            ChainLeft=0;
        }
        void LandBlow(float Recovery){
            StrikePose=.48f;
            ChainLeft=Recovery+.62f;
        }
        bool Scout() const {return Kind>=19 && Kind<=22 && Variant==200;}
        int Armor() const {return Scout()?5*(KitTier>=1)+5*(KitTier>=2)+12*(KitTier>=4)+4*(KitTier>=6):0;}
        int Absorb(int Damage,FVector Source) const {
            if(!Scout() || Damage<=0)return Damage;
            int Block=KitTier>=3 && Windup<=0 && ClashDraw<=0 && StrikePose<=0 &&
                FVector::DotProduct((Source-Pos).GetSafeNormal2D(),FRotator(0,Turn,0).Vector())>.42?(HeavyGrip?6:KitTier>=6?24:15):0;
            return FMath::Max(1,(Damage*(100-Armor()-Block)+50)/100);
        }
        int Health=0;
        int SiegeBoost=0;
        int MaxHealth() const {return BaseHealth()*(100+35*SiegeBoost)/100;}
        int BaseHealth() const {return Scout()?(Crowned?88:72):Kind>=19?175:Kind==18?900:Kind==12?72:Kind==13?110:Kind==14?82:Kind==15?165:Kind==16?355:Kind==17?155:Kind==11?310:Kind==10?140:Kind==7?420:Kind>=4 && Kind<=8?280:Kind==1||Kind==3?145:Kind==0?110:55;}
        bool Defends() const {return Kind!=2 && Kind!=9 && Kind!=4;}
        float Turn=0, Wait=0, Phase=0, Notice=0;
        double SightRange(FVector Offset) const {
            double Dot=FVector::DotProduct(FRotator(0,Turn,0).Vector(),Offset.GetSafeNormal2D());
            return Dot>.35?(Crowned?18:14):Dot>-.35?(Crowned?11:8):(Crowned?7:5);
        }
        int Kind=0, Variant=0;
        float Rising=0, Fury=0;
        float CallIn=0, Scale=1;
    };
    enum GearId { Pick, Axe, Spade, Blade, Lance, Bow, Staff, Hammer, Volley, GearCount };
    inline bool TwoHanded(int Tool){return Tool==Lance || Tool==Hammer;}
    inline int HeavyDamage(int Tool){return Tool==Lance?44:105;}
    const TCHAR* GearName(int Id);
    enum Pattern { SwordPlan, SpearPlan, BowPlan, Shield, Helm, Vest, Boots, Fang, Shell, MaulPlan, VolleyPlan, Forge, Bulwark, StaffPlan, Plans };
    struct Recipe {const TCHAR* Title; const TCHAR* Benefit; const TCHAR* Pattern; int Cost(int Type) const;};
    extern const Recipe Book[Plans];
    struct Scatter
    {
        TArray<FVector> Centers,Velocity,Vertices;
        bool Debris=false;
        float Time=0;
    };
    struct Fall
    {
        FIntVector BottomCell;
        int Height, Distance;
        float Time=0;
    };
    struct Resident
    {
        FVector Feet=FVector::ZeroVector;
        float Wait=0,Stride=0,Yaw=0;
        int Stop=0;
        bool Active=false;
    };
    struct Chip {FVector Pos,Vel;float Life;};
    struct Arrow
    {
        FVector Tip, Velocity;
        float Age=0;
        bool Stuck=false;
        int Damage=0;
        int Source=-1;
    };
    struct Mesh
    {
        TArray<FVector> Vertices, Normals;
        TArray<FVector2D> UV;
        TArray<int32> Triangles;
        TArray<FColor> Colors;
        void Face(FVector Center,FVector Half,int Side,int Texture,FColor Tint,const float* AO=nullptr);
        void Furniture(FVector Base,int Kind);
        void Box(FVector Center,FVector Half,FColor Tint);
        void Finish(UProceduralMeshComponent* Component,int Slot,UMaterialInterface* Material);
    };
    struct Layout
    {
        float W,H,S,CX,Top,Bar,Unit;
        Layout(float Width,float Height);
        int Hit(float X,float Y,bool Studio) const;
    };
}

UCLASS()
class UValeSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() FString WorldTitle;
    UPROPERTY() int32 StepsDone=0;
    UPROPERTY() bool ShowSteps=false;
    UPROPERTY() int32 OriginalSeed=0;
    UPROPERTY() TArray<uint8> Postcard;
    UPROPERTY() TMap<int32,uint8> Changes;
    UPROPERTY() TArray<uint8> Bar;
    UPROPERTY() TArray<int32> Style;
    UPROPERTY() FVector Feet=FVector::ZeroVector;
    UPROPERTY() FRotator Look=FRotator::ZeroRotator;
    UPROPERTY() int32 Slot=0;
    UPROPERTY() bool Flying=false;
    UPROPERTY() bool SurviveMode=false;
    UPROPERTY() bool PackedKit=false;
    UPROPERTY() bool HoldingGear=false;
    UPROPERTY() bool UsingMachines=false;
    UPROPERTY() int32 MachineSlot=0;
    UPROPERTY() int32 LastTool=0;
    UPROPERTY() bool Muted=false;
    UPROPERTY() bool Classic=false;
    UPROPERTY() FIntVector Rest=FIntVector(0,0,-999);
    UPROPERTY() TMap<int32,FIntVector> Stash;
    UPROPERTY() bool HoundDefeated=false;
    UPROPERTY() float Hour=8.5f;
    UPROPERTY() TArray<int32> Collection;
    UPROPERTY() TMap<int32,int32> Lessons;
    UPROPERTY() int32 Chosen=0;
    UPROPERTY() TMap<int32,float> Bond;
    UPROPERTY() TMap<int32,int32> Stances;
    UPROPERTY() TMap<int32,int32> Training;
    UPROPERTY() TMap<int32,float> TeamEnergy;
    UPROPERTY() TMap<FIntVector,int32> Machines;
    UPROPERTY() TMap<FIntVector,float> Fuses;
    UPROPERTY() TMap<FIntVector,int32> Recover;
    UPROPERTY() TMap<FIntVector,float> RestoreIn;
    UPROPERTY() TArray<FIntVector> Vaults;
    UPROPERTY() TArray<int32> Slain;
    UPROPERTY() TArray<int32> Owners;
    UPROPERTY() TArray<int32> Population;
    UPROPERTY() int32 Departed=0;
    UPROPERTY() TArray<float> Growth;
    UPROPERTY() TArray<int32> Tamed;
    UPROPERTY() TArray<float> Trek;
    UPROPERTY() TArray<int32> Quarry;
    UPROPERTY() int32 Relics=0;
    // Relic, finder (-1 for player), and the world-specific storm seed.
    UPROPERTY() TArray<FIntVector> Discoveries;
    UPROPERTY() int32 Announced=0;
    UPROPERTY() float StormLeft=0;
    UPROPERTY() int32 StormIndex=-1;
    UPROPERTY() int32 Metal=0;
    UPROPERTY() int32 Gems=0;
    UPROPERTY() TArray<FIntVector> PendingDrops;
    UPROPERTY() TSet<int32> MovedNatural;
    UPROPERTY() TArray<FIntVector> Towns;
    UPROPERTY() TArray<int32> Stages;
    UPROPERTY() TArray<int32> Supplies;
    UPROPERTY() TArray<int32> Favor;
    UPROPERTY() int32 ScoutTown=-1;
    UPROPERTY() TArray<float> VillageTime;
    UPROPERTY() int32 TownEdition=0;
    UPROPERTY() TArray<int32> Built;
    UPROPERTY() TSet<int32> Rubble;
    UPROPERTY() TArray<int32> Inputs;
    UPROPERTY() TArray<float> ShiftTime;
    UPROPERTY() float Season=0;
    UPROPERTY() int32 Treaties=0;
    UPROPERTY() int32 Round=0;
    UPROPERTY() int32 PickTier=2;
    UPROPERTY() TMap<int32,int32> Wear;
    UPROPERTY() TMap<int32,int32> Fracture;
    UPROPERTY() int32 Wood=0;
    UPROPERTY() int32 Stone=0;
    UPROPERTY() int32 Fiber=0;
    UPROPERTY() int32 Made=0;
    UPROPERTY() int32 Shards=0;
};

UCLASS()
class AValeMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AValeMode();
};

UCLASS()
class AValePawn : public APawn
{
    GENERATED_BODY()
public:
    AValePawn();
    FProcHandle TVProcess;
    void *TVRead=nullptr,*TVWrite=nullptr;
    bool TVEntering=false,TVBusy=false,TVSending=false;
    FString TVBuffer,TVPaired,TVStatus,TVPin;
    TArray<FString> TVNames,TVHosts;
    void CloseTV();
    TSharedPtr<struct FCamp> Camp;
    bool Visiting=false,Hosting=false,ReadyLAN=false,CampTitle=false;
    struct FTrail {
        int Id=-1;
        float Range=1000, Angle=0, Cooldown=0, Pulse=0;
        bool Hostile=false, Alerted=false, Crown=false;
    };
    FTrail Tracks[2];
    int PartyFlags[4]{};
    void TrailTick(float Dt);
    int ScoutId=0;
    FString CampStatus;
    TArray<FString> CampRows() const;
    void CampMenu(APlayerController* PC);
    void CampTick(float Dt);
    void BrowseCamp();
    int NearbyCount() const;
    void NearbyLabel(int Index,FString& Title,FString& Info) const;
    void CampScreen();
    void CloseCamp();
    void HostCamp();
    void VisitCamp(int Index);
    void ConnectCamp(uint32 Address);
    enum class Request { Edit=3, Attack=4, Switch=5, Make=18, Mend=23, Again=27, Aid=29 };
    void CampAction(Request Kind,FIntVector Cell,int Item);
    void CampTest();
    FVector ClosestScout(FVector Location,int* Index=nullptr) const;
    void HitScout(int Id,int Amount,FVector Enemy);
    bool CamperAt(FIntVector Cell) const;
    void TVMap(bool Preview=false);
    double NextMap=0;
    bool MapStream=false;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Scouts;
    void LaunchTV(const FString& Action);
    void PollTV();
    void TVMenu(APlayerController* PC);
    TArray<FString> TVRows() const;
    static float TVRowTop(int Rows){return 240.f-25.f*Rows+43.f;}
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void CalcCamera(float Delta,FMinimalViewInfo& Out) override;

    UPROPERTY() TObjectPtr<UCameraComponent> Cam;
    UPROPERTY() TObjectPtr<class UAudioComponent> Music;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Explorer;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Land;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Lake;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Chunks;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Wildlife;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> PatrolParts;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> ScoutWeapons;
    void PosePatrol(int Id,int Code);
    void PoseFighter(int Id,int Code);
    int AttackCode() const;
    void BeginMelee();
    void AnimationTest();
    int ChainGear=-1,ChainIndex=0;
    float ChainTime=0,StrikeLead=0,FollowTime=0,FollowLength=0,BufferTime=0;
    void CancelMelee();
    UPROPERTY() TArray<TObjectPtr<class USoundWave>> Voices;
    UPROPERTY() TObjectPtr<class USoundAttenuation> Falloff;
    float CallDelay=1;
    int NextGuest=4;
    int CallingGuest=-1;
    void Invite();
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> CapsuleArt;
    bool CubeFlight=false;
    float CubeAge=0,PetRest=0,CounterDelay=0;
    FVector CubeVel=FVector::ZeroVector,CubePos=FVector::ZeroVector;
    int Partner=-1,CubeKey=-1;
    void Roster(APlayerController* PC);
    int CubeMode=0,GuidePage=0,FamilyFilter=-1,BookPage=0;
    bool CommandMove=false;
    // Timers use simulation time. Swapping or recalling never refreshes a cooldown.
    TMap<int,double> SkillEnd;
    double PartnerTime=0;
    float Remaining(int Key,int Slot) const;
    int Mastery(int Key,int Slot) const;
    int Stance(int Key) const;
    void SetStance(int Key,int Mode);
    void TeamGain(float Amount);
    int PickEnemy(int& Nearby);
    bool Rival(int Id) const;
    void ScoutFind(float Dt);
    int Recommended=-1,Requested=-1,Queued=-1,RecentMove=-1;
    float QueueLife=0,AutoWait=0,RecentTime=0,ScoutDelay=0,WarningDelay=0;
    FVector PostPoint{};
    float HoldTime=0;
    bool CommandWheel=false,CommandHeld=false;
    int WheelSlot=-1;
    FVector2D WheelVector{};
    void ReadCommands(APlayerController* PC,float Dt);
    void CancelCommands();
    void CommandTick(bool Down,FVector2D Motion,bool Stick,float Dt);
    bool FinishMove(int Enemy);
    void FinaleTick(float Dt);
    void FinaleEffects(int SpeciesId,FVector Where);
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> FinaleMesh;
    UPROPERTY() TObjectPtr<class UPointLightComponent> FinaleLight;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Rampart;
    TArray<FVector> FinaleVertices,FinaleOffsets;
    float FinaleTime=0,WallTime=0;
    FVector WallPoint{},WallNormal{};
    bool WallBlocks(FVector SourcePoint,FVector Victim) const;
    TArray<int> BookRows() const;
    int BookHit(float X,float Y) const;
    void BookAction(int Action);
    static const TCHAR* Lesson(int Key,int N);
    void ThrowCube(bool Release);
    void Catch(int Id);
    bool SendOut(int Key,FVector Point);
    void PartnerTick(float Dt,bool Trigger);
    int Rank(int Key) const {return 1+FMath::Clamp(int(Data->Bond.FindRef(Key)/100),0,19);}
    void Earn(float Points);
    void Sparkle(float Dt);
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Halo;
    float Celebration=0;
    FVector StarPos{};
    FString Congratulations;
    void MachineTick(float Dt);
    void DriveRotors(float Dt);
    void StartRotor(FIntVector Motor,FIntVector Axis);
    void RefreshRotor(const Vale::RotorAssembly& Group);
    bool RotorOverlap(FVector Feet) const;
    TMap<FIntVector,Vale::RotorAssembly> Assemblies;
    TSet<FIntVector> RotorSpace, ArmedSpace;
    bool DefenseTarget(int I) const;
    void TrapHit(int I,int Damage);
    void SweepTips(Vale::RotorAssembly& Group,FIntVector Load,FQuat Pose);
    TMap<FIntVector,FString> MotorFaults;
    uint32 BlockRevision=0;
    TMap<FIntVector,FIntVector> RotorOwners; // moving cell -> driving motor
    UPROPERTY() TMap<FIntVector,TObjectPtr<UProceduralMeshComponent>> Rotors;
    void Operate(FIntVector P);
    void Blast(FIntVector P,bool Echo);
    bool FreeCell(FIntVector P) const;
    TSet<FIntVector> Lit;
    float CircuitTime=0,MachineClock=0;
    double TrapRangeSq[8]{};
    float NextTrapTick[8]{},NextRemoteTrapTick=0;
    void ListenForTrap(const FBox& Zone);
    void PlayTrapTicks();
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> MachineArt;
    void Chambers();
    void Realm(float Dt);
    void Enter(FIntVector P);
    bool Present(int Id) const {return !(Data->Departed & (1<<Id));}
    int Founders(int I) const {return int(Present(2*I))+int(Present(2*I+1));}
    void LoseResident(int I,int Named=-1);
    int Might(int I) const;
    bool CrownedTown(int I) const;
    static const TCHAR* RelicName(int I);
    static FString StormName(int Seed);
    static FLinearColor StormColor(int Seed);
    void Discover(int V,int Town);
    void StormTick(float Dt);
    int NearbyParty=-1, PartyDistance=0;
    float Proclamation=0;
    int PaintedStorm=-1;
    TArray<int> OreRefresh;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Aurora;
    bool Friendly(int I) const {return Data->Favor[I]>0 || (Data->Treaties&(1<<I));}
    bool Standing(int I) const;
    int ActiveVault=-1;
    int TaggedGuardians=0;
    int RemainingGuards(int Room) const;
    float Census=0;
    bool Living[4]={true,true,true,true};
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Regalia;
    TArray<Vale::Critter> Herd;
    bool Fit(int Id,FVector& Pos,float Yaw,bool Commit,bool Step=false);
    int Touching(const FBox& Box,int Skip=-1) const;
    bool Blocked(const FBox& Box) const;
    void Stow(int Id);
    bool Equipped=false, Drawing=false;
    float Charge=0;
    int Gear=0, Hits=0;
    TArray<Vale::Arrow> Arrows;
    void GearArt();
    bool Own(int I) const {return !Survival || (Data->Made & (1<<I));}
    bool HeavyGrip() const {return Equipped && Vale::TwoHanded(Gear);}
    bool CanGuard() const {return HeavyGrip()?!Locked(Gear):Own(Vale::Shield);}
    int Protection() const {return 6*Data->Relics+10*Own(Vale::Helm)+25*Own(Vale::Vest)+10*Own(Vale::Boots)+10*Own(Vale::Shell);}
    static int WeaponPlan(int Id){return Id==Vale::Staff?int(Vale::StaffPlan):Id==Vale::Hammer?int(Vale::MaulPlan):Id==Vale::Volley?int(Vale::VolleyPlan):Id>=Vale::Blade && Id<=Vale::Bow?Id-Vale::Blade:-1;}
    bool Locked(int Id) const {if(!Survival)return false;int Plan=WeaponPlan(Id);
        return Plan>=0 && !(Data->Made & (1<<Plan));}
    bool Affordable(int I) const;
    int Grid[9]={}, Paint=1;
    void SetGrid(int I);
    int Match() const;
    void Craft(int I);
    void Workshop(APlayerController* PC);
    void ShardHeal();
    void CastStaff(FVector Eye,FVector Axis);
    struct StaffRay {FVector Start,End;float Born;bool Local;};
    TArray<StaffRay> StaffRays;
    void Shatter(int Id,bool RewardPlayer=true);
    void ScatterTick(float Dt);
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> CloudsOfCubes;
    TArray<Vale::Scatter> Bursts;
    bool Topple(int Id,FVector Next,float Yaw);
    bool Advance(int Id,FVector Next,float Yaw,bool Commit=true);
    bool SteerAnimal(int Id,FVector Direction,double Distance,float Heading,bool CanRam,bool GuardPost=false);
    TMap<FIntPoint,FIntPoint> Trees;
    void Harvest(FIntVector Point,int Id);
    void Animate(float Dt);
    void BuildHands(int Id);
    void Burst(FIntVector Point,int Id,bool Place);
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Forearm;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Held;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Guard;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Cord;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Chips;
    TArray<Vale::Chip> Fragments;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Shafts;
    float BuiltCharge=-1;
    int HandId=-1,Cursor=0;
    bool Blocking=false,Pending=false,Placing=false;
    float Raise=0,Recoil=0,SwapTime=0,Weight=0,ImpactIn=0;
    FVector2D Lag=FVector2D::ZeroVector;
    FRotator Previous=FRotator::ZeroRotator;
    void ToolAction();
    int ToolId() const;
    int ToolTier(int Id) const;
    int Capacity(int Id) const;
    bool Spend(int Id,int Amount);
    bool Mine(FIntVector P,int Id,bool Secondary=false);
    void Service(bool Upgrade);
    bool Rich=true;
    float LampTimer=0;
    TSet<FIntVector> Lamps;
    UPROPERTY() TArray<TObjectPtr<class UPointLightComponent>> Glow;
    UPROPERTY() TObjectPtr<class UExponentialHeightFogComponent> Mist;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Surface;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Ripples;
    float WakeAge=2;
    FVector WakeOrigin=FVector::ZeroVector;
    bool Wet=false;
    void WaterTick(float Dt);
    // Only springs and excavations are saved. Currents are derived from them.
    TMap<int32,uint8> Currents;
    TSet<FIntVector> WaterPending;
    TArray<int32> WaterMeshes;
    float WaterTime=0;
    void Disturb(FIntVector P);
    void FlowTick(float Dt);
    int WaterLevel(FIntVector P) const;
    double WaterTop(FIntVector P) const;
    bool Submerged(FVector Point) const;
    FVector CurrentAt(FIntVector P) const;
    void LiquidCell(Vale::Mesh& Liquid,FIntVector P) const;
    // Challenge construction is temporary. Each camera fades its own view.
    TSet<FIntVector> FortPieces;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> PetSight;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> FortSight;
    void SetCell(FIntVector P,uint8 B,bool Constructed=false);
    void RefreshColumn(FIntVector P);
    void Gravity(float Dt);
    void QueueDrop(FIntVector P);
    bool InFlight(FIntVector P) const;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> FallingMeshes;
    TArray<Vale::Fall> Falls;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> People;
    TArray<Vale::Resident> Residents;
    float SunTimer=0,Caption=0,ShoreGrace=0,JumpBuffer=0,LedgeGrace=0,Chill=0;
    bool WasJump=false;
    bool Night() const{return Data->Hour>=19 || Data->Hour<5;}
    void Day(float Dt);
    int Neighbor=-1;
    FString InputLine,Question,Answer,Token;
    FProcHandle VoiceProcess;
    void* VoiceRead=nullptr;
    FString VoiceKey,VoiceHandshake;
    int VoicePort=0,VoicePending=-1;
    bool LiveVoices=false;
    double VoiceCheck=0,VoiceDeadline=0;
    const TCHAR* VoiceStatus=TEXT("Off");
    void VoiceToggle();
    void VoiceStart();
    void VoiceTick();
    void VoiceStop();
    FProcHandle Brain;
    double StoryDeadline=0;
    int Port=0,RequestId=0,Retries=0;
    float RetryIn=0;
    bool Waiting=false;
    TArray<FString> Conversations[8];
    UPROPERTY() TObjectPtr<class UAudioComponent> Speech;
    void Speak(int Id,int Cue);
    void Ask();
    void Reply();
    void StopBrain();
    FString Exchange;
    void Settle();
    void BuildTown(int Town);
    TArray<TPair<FIntVector,int>> PlansByTown[4];
    int Ends[4][3]={};
    void Construction(int Town,float Dt);
    float BuilderTime[4]={};
    TArray<TPair<FIntVector,int>> TownBase[4];
    float RepairTime[4]={};
    void RepairTown(int Town,float Dt);
    bool PatrolStep(int Id,FVector Goal,double Distance,float Dt);
    float VolleyTime=0;
    int RaidTarget=-1;
    FVector RaidFrom{},RaidTo{};
    FIntVector RaidCell{};
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Comet;
    void Relations(float Dt);
    bool Accord(int Town,const FString& Words);
    void VillageTick(float Dt);
    void Journal(APlayerController* PC);
    void VisitTown(int Town);
    void Trade(int Town);
    bool CanScout(int I) const;
    void TrackScout(int I);
    bool Occupied(FBox Box,int Skip=-1) const;
    static const TCHAR* TownName(int Town);
    static const TCHAR* Citizen(int Id);
    static const TCHAR* Offer(int Town);
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Cracks;
    int LastChipKey=0,LastLoss=0;
    FIntVector LastSide{};
    void ShowCracks();
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Relief;
    TArray<int> ReliefQueue;
    FIntPoint DetailOrigin=FIntPoint(-5000,-5000);
    void DetailTick();
    void DetailMesh(int Id);
    void SurfaceArt();
    void Quality(bool High);
    void Lanterns(float Dt);
    void Shoot();
    void FlyArrows(float Dt);
    bool Strike(const FVector& Start,const FVector& End,double Width,FVector& Impact,int Damage=0,bool TerrainOnly=false,int Source=-1);
    int SiegeId=-1, WaveNo=0;
    int FortDamage=0,FortKills=0,FortAssists=0,FortTraps=0,FortRepairs=0,FortBuilt=0,ActingScout=0,RematchMask=0;
    int Contributors[6]={};
    void CreditHit(int Id,int Dealt,bool Trap=false);
    FVector ScoutStart(int Id) const;
    float RoundTime=0, RallyTime=0;
    int SiegePlayers=1, DownMask=0, ActiveMask=1;
    bool HostPaused=false, HaveTimer=false;
    int SiegeBoost() const {return FMath::Clamp(SiegePlayers-1,0,3);}
    bool FallenScout() const {return SiegeId>=0 && (DownMask & (1<<ScoutId));}
    void FallInSiege();
    void StartWave(int Wave);
    // Field aid is shared by the team, independent of the Heart's patches.
    float AidWait=0;
    int AidUses=0,TrapsReset=0;
    int ScoutHP[8]={100,100,100,100,100,100,100,100};
    void FieldAid(int Sender);
    void ReceiveAid(int Sender,int Patients,int Devices);
    bool Pincer() const {return SiegeId>=0 && SiegePlayers>=2 && WaveNo==Vale::Trials[SiegeId].Waves;}
    int HeartHP=100, Patches=2, RaidSide=0, BreachKind=0;
    float HeartFlash=0, RepairWait=0, BreachLeft=0, HeartBeat=0;
    FVector BreachAt=FVector::ZeroVector;
    TSet<FIntVector> BrokenTraps;
    struct FRaider {
        float Work=0, StrikeIn=0, Reroute=0;
        FIntVector Wall{};
        int HP=0;
        bool Burrowed=false;
    };
    FRaider Raiders[6];
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> HeartArt;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> SiegeMarks;
    void FortVisuals(float Dt);
    void MendHeart(FVector Feet);
    void WarHorn();
    int RaidRole(int I) const;
    FVector RaidPoint(int I) const;
    void RaidOrder(int I,float Dt,bool& Chasing);
    void HitHeart(int Amount);
    bool RepairTrap(FIntVector Q);
    void WeakenWall(FIntVector Q);
    void UpdateTeam(int Count,int Mask);
    TArray<uint8> CountdownPCM;
    UPROPERTY() TObjectPtr<class UAudioComponent> CountdownVoice;
    void CountdownCue(int Number);
    bool Won=false, FromTitle=false;
    FVector Fort=FVector::ZeroVector;
    void StageMenu(APlayerController* PC);
    void StartRun(int Id);
    void SiegeTick(float Seconds);
    void FinishRun(bool Victory);
    void Defense(Vale::Mesh& Parts,FIntVector P,int B,FIntVector Axis,bool On,float Slice);
    TMap<int,float> CaughtUntil;
    bool Survival=false;
    float Health=100, Grace=0, Recovery=0, Flash=0, TargetTime=0;
    int LastHit=-1, Threat=-1;
    void SwitchMode();
    void FightTick(float Dt);
    bool Hunt(int Id,float Dt);
    bool Skirmish(int Id,float Dt,FVector& Goal,bool SeekPrey=false);
    int PatrolTier(int Town) const;
    enum class Sfx { Slash, Thrust, Smash, Loose, Impact, Guard, Hurt, Catch, Summon, Bite, Magic, Ward, Mend, Ready, Level, Clash,
        Cut, Pierce, Thud, ArrowHit, Timber, Rock, Earth, Metal, Rustle, Chop, Dig, PickTap, TrapTick, TripleLoose, Total };
    FVector ThrustAxis=FVector::ZeroVector;
    void Lunge(int Id,FVector Direction,double Travel);
    int SwingPower(int Weapon,int Beat) const;
    struct FEdgeSample {
        FVector Tip,Base;
        double At;
        int Code,Power;
        bool Close;
    };
    TMap<int,TArray<FEdgeSample>> Strokes;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> NearRibbon;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> FarRibbon;
    void TraceEdge(int Id,int Code,const FTransform& Tool,double Length,int Power,bool Close=false);
    void PaintStrokes(const FTransform& Frame);
    void SwingAudio(int Tool,float Volume=1.f);
    void ContactAudio(int Tool,int Surface,float Volume=1.f);
    int LastSurface=-1;
    void Effect(Sfx Which,float Volume=1.f);
    void PatrolTest();
    double NextClash=0;
    void Homeward();
    void Furnish(bool Withdraw);
    const TCHAR* Family(int Kind) const;
    TArray<int32> Work;
    TArray<uint8> Detail;
    FIntPoint LastCell=FIntPoint(-1,-1);
    FRandomStream WildlifeRand{5483};
    float NatureTime=0;
    UPROPERTY() TObjectPtr<UTexture2D> Cover;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> Icons;
    UPROPERTY() TObjectPtr<UValeSave> Data;
    UPROPERTY() TObjectPtr<class UDirectionalLightComponent> Sunlight;
    UPROPERTY() TObjectPtr<class USkyLightComponent> Sky;
    TArray<uint8> Cells;
    TMap<int,int> Depths;
    void NoteDepth(int Key);
    UPROPERTY() TObjectPtr<class UPointLightComponent> MineLight;
    UPROPERTY() TObjectPtr<class USoundWaveProcedural> StreamMusic;
    UPROPERTY() TObjectPtr<class USoundWave> LakeSong;
    FRandomStream Composer;
    TArray<float> Tail;
    int Measure=0;
    void ScoreTick();
    void ComposeBar();
    void ToggleMusic();
    void PauseMenu(APlayerController* PC);
    void VisitSeed();
    int ButtonAt(APlayerController* PC) const;
    int Choice=0;
    FString SaveIssue;
    FIntVector Target{}, Adjacent{};
    bool Aiming=false, Ground=false, Third=false, Help=false, Dirty=false, Test=false;
    // Controller translation is local to this pawn, never injected into Windows.
    FVector2D PadMove{},PadLook{},PadPoint{},LastPointer{};
    bool PadActive=false,PadFocus=false;
    int PadPage=-1,PadIndex=0;
    float RepeatIn=0;
    TArray<FKey> PadPress,PadHold;
    void ReadPad(APlayerController* PC,float Dt);
    bool Pointer(APlayerController* PC,float& X,float& Y) const;
    bool Monitor=false;
    int WatchTown=-1;
    FVector PatrolSite[4]{}, PatrolEnd[4]{};
    int RouteType[4]{};
    static const TCHAR* Career(int Id);
    static const TCHAR* Duty(int Id);
    static const TCHAR* Harvest(int I);
    static constexpr float FirstRaid=720.f, RaidSpacing=38.f;
    bool Eligible(int I) const {return Living[I] && Data->Stages[I]>0 && !(Data->Treaties&(1<<I));}
    int Menu=0, Hover=-1, Swap=-1, Mood=0;
    float Walk=0, Swing=0, Delay=0, SaveIn=0, MessageTime=0, Orbit=0, Elapsed=0;
    FString Notice, Prompt;
    int WorldSeed=0;
    FString SeedEntry;
    TArray<int32> Worlds;
    FString SlotName() const;
    int SaveId=0;
    static constexpr int SettingsRows=MILES_SOURCE_EDITION?9:11;
    bool FirstVisit=false;
    FString LoadWarning;
    void CompleteStep(int Bits);
    bool OptionsPage=false, NewSeedPage=false, TakingPhoto=false, SessionBackup=false;
    float Panorama=0,TrayTime=0;
    int LibraryAction=0;
    FString EditName;
    static FString SaveKey(int Id);
    static FString WorldLabel(int Seed,const FString& Title);
    struct FEntry { int Id,Seed; FString Title,When; bool Hard; int Relics; };
    TArray<FEntry> Library;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> Photos;
    void ReadLibrary();
    void CaptureView(int32 W,int32 H,const TArray<FColor>& Pixels);
    void BrowseWorlds(APlayerController* PC);
    void StartFresh();
    void WorldMenu(APlayerController* PC);
    void LoadWorld(int Seed);
    FVector Speed=FVector::ZeroVector;
    FVector Home=FVector(37.5,64.5,0);
    int TestPhase=0;
    void Art();
    void Terrain();
    void Wilderness();
    void Forest();
    void Stream(bool Immediate=false);
    // Temporary rendering state only. No edits, simulation or save writes during the reveal.
    struct FSeedBlock { FVector Center,Offset; float Start; };
    TArray<FSeedBlock> SeedBlocks;
    TArray<FVector> SeedVertices,SeedPose;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> SeedHeart;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> SeedGround;
    TArray<TWeakObjectPtr<UProceduralMeshComponent>> SeedHidden;
    float SeedTime=-1;
    void BeginSeed();
    void TickSeed(float Dt,bool Skip);
    void SeedCamera(FMinimalViewInfo& Out) const;
    void RevealLand();
    void Horizon(int X,int Y);
    void Animals(float Dt);
    void Species(int Kind,int Variant,int Id);
    bool FindGround(FVector& Location) const;
    void Rebuild(int X,int Y,bool LiquidOnly=false);
    void Atmosphere();
    void Lighting();
    uint8 At(FIntVector P) const;
    void Change(FIntVector P,uint8 B,bool Constructed=false);
    bool Overlap(FVector Pos) const;
    void Move(float Dt,FVector Wish,bool Jump);
    void Aim();
    bool Use(bool Place);
    int Tray() const {return Equipped?2:Data->UsingMachines?1:0;}
    uint8 HeldBlock() const {return Tray()==1?uint8(Vale::Device(Data->MachineSlot)):Data->Bar[Data->Slot];}
    void SetTray(int Kind);
    void WeaponMenu(APlayerController* PC);
    void Select(int Id);
    void Open(int Id);
    void HandleMenu(APlayerController* PC);
    void Save();
    void Tell(const FString& Text,float Time=1.7f);
    void Character(int Remote=-1);
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Limbs;
    void Rig(int Id,UProceduralMeshComponent* Body,const Vale::Mesh& M);
    void PoseWalker(int Id,float Cycle,float WeightValue,float Reach);
    float Gait=0;
    void Generate(const FString& Text);
    void SelfTest();
    void Sound(bool Place,int Id);
};

UCLASS()
class AValeHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    void PatrolMap(AValePawn* P);
private:
    UPROPERTY(Transient) TObjectPtr<class UFont> LanternFont;
    void InitLanternFont();
};

