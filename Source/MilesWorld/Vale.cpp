#include "Vale.h"
#include "WildlifeDetail.h"
#include "WorldRecord.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "StrikeMotion.h"
#include "Algo/Count.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "DrawDebugHelpers.h"
#include "UnrealClient.h"
#if PLATFORM_WINDOWS
#include "Widgets/SWindow.h"
#include "GenericPlatform/GenericWindow.h"
#include "Windows/WindowsHWrapper.h"
#include "Windows/AllowWindowsPlatformTypes.h"
#include <shobjidl.h>
#include "Windows/HideWindowsPlatformTypes.h"

static void SetMilesIcon(UGameViewportClient* Viewport)
{
    static TWeakObjectPtr<UGameViewportClient> Branded;
    if(!Viewport || Branded.Get()==Viewport)return;
    auto Window=Viewport->GetWindow();
    if(!Window || !Window->GetNativeWindow())return;
    HWND Handle=static_cast<HWND>(Window->GetNativeWindow()->GetOSWindowHandle());
    if(!Handle)return;
    Branded=Viewport;
    FString File=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Build/Windows/Application.ico"));
    FPaths::MakePlatformFilename(File);
    // Source builds run under UnrealEditor.exe. Give only this game process its own taskbar group.
    SetCurrentProcessExplicitAppUserModelID(L"MilesWorld.Game");
    for(int Size:{ICON_BIG,ICON_SMALL}){
        int Pixels=GetSystemMetrics(Size==ICON_BIG?SM_CXICON:SM_CXSMICON);
        static HICON Icons[2]={};
        if(!Icons[Size])Icons[Size]=static_cast<HICON>(LoadImageW(nullptr,*File,IMAGE_ICON,Pixels,Pixels,LR_LOADFROMFILE));
        if(!Icons[Size]){
            UE_LOG(LogTemp,Display,TEXT("Miles window icon unavailable at %s"),*File);
            continue;
        }
        {
            SendMessageW(Handle,WM_SETICON,Size,reinterpret_cast<LPARAM>(Icons[Size]));
            UE_LOG(LogTemp,Display,TEXT("Miles window icon %dpx applied=%d"),Pixels,int(SendMessageW(Handle,WM_GETICON,Size,0)==reinterpret_cast<LRESULT>(Icons[Size])));
        }
    }
}
#endif

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl,MilesWorld,"MilesWorld");


AValeMode::AValeMode()
{
    DefaultPawnClass=AValePawn::StaticClass();
    HUDClass=AValeHUD::StaticClass();
}

AValePawn::AValePawn()
{
    using namespace Vale;
    PrimaryActorTick.bCanEverTick=true;
    Cam=CreateDefaultSubobject<UCameraComponent>(TEXT("Eyes"));
    Music=CreateDefaultSubobject<UAudioComponent>(TEXT("Music"));
    MineLight=CreateDefaultSubobject<UPointLightComponent>(TEXT("CaveLamp"));
    MineLight->SetCastShadows(false);
    MineLight->SetLightColor(FLinearColor(1.f,.77f,.53f));
    MineLight->SetAttenuationRadius(1050);
    MineLight->SetIntensity(1150);
    MineLight->SetVisibility(false);
    Music->bAutoActivate=false;
    Music->bAllowSpatialization=false;
    SetRootComponent(Cam);
    Explorer=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Scout"));
    Explorer->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Forearm=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RightSleeve"));
    Held=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RightHand"));
    Guard=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Shield"));
    Cord=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Bowstring"));
    for(auto* Part:{Held.Get(),Guard.Get(),Cord.Get(),Forearm.Get()})
    {
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCastShadow(false);
        Part->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
    }
    Cam->SetEnableFirstPersonScale(true);
    // Keep the extended spear (under 160 cm) inside the 29.9 cm collision margin.
    Cam->SetFirstPersonScale(.17f);
    Cam->SetEnableFirstPersonFieldOfView(true);
    Cam->SetFirstPersonFieldOfView(90);
    Cam->FieldOfView=91;
    auto& Post=Cam->PostProcessSettings;
    Post.bOverride_AutoExposureBias=true;
    Post.AutoExposureBias=-.6f;
    Post.bOverride_BloomIntensity=true;
    Post.BloomIntensity=.24f;
    Post.bOverride_ColorSaturation=true;
    Post.ColorSaturation=FVector4(1,1,1,1.1);
    Post.bOverride_VignetteIntensity=true;
    Post.VignetteIntensity=.26f;
}

FString AValePawn::SlotName() const
{
    return SaveKey(SaveId);
}

void AValePawn::BeginPlay()
{
    using namespace Vale;
    Super::BeginPlay();
    Test=FParse::Param(FCommandLine::Get(),TEXT("ValeTest"));
#if !MILES_SOURCE_EDITION
    if(!Test && GConfig->GetBool(TEXT("MilesWorld"),TEXT("LiveVoices"),LiveVoices,GGameUserSettingsIni) && LiveVoices)
        VoiceStatus=TEXT("On");
#endif
    WorldSeed=FCString::Atoi(GetWorld()->URL.GetOption(TEXT("ValeSeed="),TEXT("0")));
    if(Test)FParse::Value(FCommandLine::Get(),TEXT("WorldSeed="),WorldSeed);
    else if(!GetWorld()->URL.GetOption(TEXT("ValeSeed="),nullptr))
    {
        int LastSeed=0;
        if(GConfig->GetInt(TEXT("MilesWorld"),TEXT("LastWorld"),LastSeed,GGameUserSettingsIni) && LastSeed>=-99999999 && LastSeed<=99999999 &&
           UGameplayStatics::DoesSaveGameExist(SaveKey(LastSeed),0))WorldSeed=LastSeed;
    }
    SiegeId=FCString::Atoi(GetWorld()->URL.GetOption(TEXT("ValeRun="),TEXT("-1")));
    if(SiegeId<0 || SiegeId>=8)SiegeId=-1;
    const uint32 CampAddress=uint32(FCString::Atoi64(GetWorld()->URL.GetOption(TEXT("ValeCamp="),TEXT("0"))));
    Visiting=CampAddress!=0;
    SaveId=WorldSeed;
    const bool LocalWorld=!Visiting && !Test && SiegeId<0;
    bool Existing=LocalWorld && UGameplayStatics::DoesSaveGameExist(SlotName(),0);
    if(Existing)
        Data=Vale::ReadWorld(SlotName());
    else if(!Visiting && !Test && SiegeId<0 && WorldSeed==0 && UGameplayStatics::DoesSaveGameExist(TEXT("MilesWorld_01"),0))
    {
        Existing=true;
        Data=Vale::ReadWorld(TEXT("MilesWorld_01"));
        if(Data)
        {
            TMap<int32,uint8> Expanded;
            for(const auto& Entry:Data->Changes)
            {
                int K=Entry.Key;
                if(K>=0 && K<Starter*Starter*Height)
                    Expanded.Add(Index(K%Starter,K/Starter%Starter,K/(Starter*Starter)),Entry.Value);
            }
            Data->Changes=MoveTemp(Expanded);
            UE_LOG(LogTemp,Display,TEXT("Imported %d original edits. Original slot retained."),Data->Changes.Num());
        }
    }
#if !MILES_SOURCE_EDITION
    // Import the pre-rename starter only when the current slot is absent.
    FString PriorSlot;
    if(LocalWorld && !Existing && WorldSeed==0 && GConfig->GetString(TEXT("LegacyWorld"),TEXT("StarterSlot"),PriorSlot,GEngineIni)
        && UGameplayStatics::DoesSaveGameExist(PriorSlot,0)){
        Existing=true;
        Data=Vale::ReadWorld(PriorSlot);
    }
#endif
    if(Existing && !Data){
        // Never write a blank world or its session backup into an unreadable slot.
        LoadWarning=TEXT("Save unreadable. Original kept. Opening a separate world.");
        do SaveId=FMath::RandRange(1,99999999);while(UGameplayStatics::DoesSaveGameExist(SlotName(),0));
        WorldSeed=SaveId;
    }
    FirstVisit=LocalWorld && !Data && !GetWorld()->URL.GetOption(TEXT("ValeSeed="),nullptr);
    const bool Fresh=!Data;
    if(Existing && Fresh)UE_LOG(LogTemp,Warning,TEXT("Unreadable world protected. Allocated independent save slot."));
    if(!Data){
        Data=NewObject<UValeSave>(this);
        Data->ShowSteps=FirstVisit;
    }
    if(SaveId<0)WorldSeed=Data->OriginalSeed;
    WildlifeRand.Initialize(5483+WorldSeed);
    Survival=Data->SurviveMode;
    Gear=FMath::Clamp(Data->LastTool,0,int(GearCount)-1);
#if MILES_SOURCE_EDITION
    Data->Classic=false;
#endif
    if(Locked(Gear))Gear=Pick;
    Equipped=Data->HoldingGear;
    Data->MachineSlot=FMath::Clamp(Data->MachineSlot,0,9);
    if(Data->Bar.Num()!=9) Data->Bar={Meadow,Granite,Cedar,Boards,Needles,Brick,Marble,Lantern,Coral};
    if(Data->Style.Num()!=5) Data->Style={0,1,0,2,1};
    if(!Data->Bar.IsValidIndex(Data->Slot))Data->Slot=0;
    Art();
    Terrain();
    Atmosphere();
    GConfig->GetBool(TEXT("MilesWorld"),TEXT("HighGraphics"),Rich,GGameUserSettingsIni);
    Quality(Rich);
    Character();
    if(Data->Feet.IsZero() || Overlap(Data->Feet))
    {
        Data->Feet=Home;
        while(Overlap(Data->Feet) && Data->Feet.Z<Height)Data->Feet.Z++;
        Data->Look=FRotator(-12,-6,0);
    }
    SetActorLocation(Data->Feet*100);
    if(auto* Player=Cast<APlayerController>(GetController()))
    {
        Player->bShowMouseCursor=false;
        Player->SetInputMode(FInputModeGameOnly());
    }
    Stream(true);
    Animals(0);
#if !MILES_SOURCE_EDITION
    LakeSong=LoadObject<USoundWave>(nullptr,TEXT("/Game/LanternLake.LanternLake"));
#endif
    if(LakeSong)LakeSong->bLooping=true;
    Composer.Initialize(WorldSeed+90371);
    StreamMusic=NewObject<USoundWaveProcedural>(this);
    StreamMusic->SetSampleRate(24000);
    StreamMusic->NumChannels=2;
    StreamMusic->Duration=INDEFINITELY_LOOPING_DURATION;
    StreamMusic->VirtualizationMode=EVirtualizationMode::PlayWhenSilent;
    ScoreTick();
    Tell(WorldSeed?FString::Printf(TEXT("Wildlands    /    Seed %d"),WorldSeed):FString(TEXT("MILES' WORLD    /    Lantern Lake")),4);
    if(SiegeId>=0){
        RoundTime=Trials[SiegeId].Build;Fort=Data->Feet;
        Data->Made=(1<<Plans)-1;Data->PickTier=5;
        Data->Bar={Brick,Boards,Granite,Lantern,Lever,Wire,LaserBlock,Snare,Spikes};
        SwitchMode();Equipped=false;Tell(TEXT("Protect the Fort Heart   /   Tab for machines   /   Enter starts the siege"),5);
    }else if(!Test && !GetWorld()->URL.GetOption(TEXT("ValeSeed="),nullptr))Menu=11;
    if(!LoadWarning.IsEmpty()){SaveIssue=LoadWarning;Tell(LoadWarning,8);}
    if(Visiting)ConnectCamp(CampAddress);
    if(!Visiting && Fresh && SiegeId<0 && ((Test && FParse::Param(FCommandLine::Get(),TEXT("ValeBirth"))) ||
        (!Test && GetWorld()->URL.GetOption(TEXT("ValeSeed="),nullptr))))BeginSeed();
    UE_LOG(LogTemp,Display,TEXT("Vale ready. %d detailed, %d distant, %d animals, %d saved changes."),int(Algo::Count(Detail,2)),int(Algo::Count(Detail,1)),Herd.Num(),Data->Changes.Num());
}

void AValePawn::CompleteStep(int Bits)
{
    if(Visiting || SiegeId>=0 || (Data->StepsDone&Bits)==Bits)return;
    Data->StepsDone|=Bits;
    Dirty=true;
    if(Data->ShowSteps && Data->StepsDone==63){
        Data->ShowSteps=false;
        Tell(TEXT("First steps complete!   /   Your adventure starts here."),5);
        Sound(true,Vale::Ruby);
    }
}

void AValePawn::Save()
{
    if(FirstVisit){Dirty=false;return;}
    using namespace Vale;
    if(Visiting || SiegeId>=0){Dirty=false;SaveIn=0;return;}
    if(!Test && Data)
    {
        if(!SessionBackup && UGameplayStatics::DoesSaveGameExist(SlotName(),0)){
            TArray<uint8> PreviousSave;
            if(!UGameplayStatics::LoadDataFromSlot(PreviousSave,SlotName(),0) ||
                !UGameplayStatics::SaveDataToSlot(PreviousSave,TEXT("Backup_")+SlotName(),0)){
                Dirty=true;SaveIn=0;Tell(TEXT("Backup failed. Original save kept."));return;
            }
            SessionBackup=true;
        }
        Data->OriginalSeed=WorldSeed;
        Data->SurviveMode=Survival;
        Data->HoldingGear=Equipped;
        Data->LastTool=Gear;
        Dirty=!UGameplayStatics::SaveGameToSlot(Data,SlotName(),0);
        if(Dirty) Tell(TEXT("Could not save world"));
        else
        {
            int PreviousSeed=MAX_int32;
            GConfig->GetInt(TEXT("MilesWorld"),TEXT("LastWorld"),PreviousSeed,GGameUserSettingsIni);
            if(PreviousSeed!=SaveId)
            {
                GConfig->SetInt(TEXT("MilesWorld"),TEXT("LastWorld"),SaveId,GGameUserSettingsIni);
                GConfig->Flush(false,GGameUserSettingsIni);
            }
        }
    }
    SaveIn=0;
}

void AValePawn::EndPlay(const EEndPlayReason::Type Reason)
{
    using namespace Vale;
    Save();
    CloseCamp();
    VoiceStop();
    StopBrain();
    CloseTV();
    Super::EndPlay(Reason);
}

void AValePawn::Tell(const FString& Text,float Time)
{
    using namespace Vale;
    Notice=Text;
    MessageTime=Time;
}

static FIntVector FloorCell(FVector P)
{
    return {FMath::FloorToInt32(P.X),FMath::FloorToInt32(P.Y),FMath::FloorToInt32(P.Z)};
}

bool AValePawn::Overlap(FVector Pos) const
{
    using namespace Vale;
    if(Pos.ContainsNaN() || Pos.X<-Origin+.3 || Pos.Y<-Origin+.3 || Pos.X>Limit-.3 || Pos.Y>Limit-.3 || Pos.Z<Bottom || Pos.Z>Height+12) return true;
    if(Occupied(FBox(Pos+FVector(-.30,-.30,0),Pos+FVector(.30,.30,1.8))))return true;
    // The companion (slot 44) yields to the player, even on sentry duty.
    if(Touching(FBox(Pos+FVector(-.30,-.30,0),Pos+FVector(.30,.30,1.8)),44)>=0)return true;
    FIntVector Low=FloorCell(Pos+FVector(-.299,-.299,.0001)),High=FloorCell(Pos+FVector(.299,.299,1.799));
    for(int Z=Low.Z;Z<=High.Z;Z++)for(int Y=Low.Y;Y<=High.Y;Y++)for(int X=Low.X;X<=High.X;X++)
    {
        if(RotorSpace.Contains({X,Y,Z}))continue;
        int B=At({X,Y,Z});
        if(B && B!=Water)return true;
        if(InFlight({X,Y,Z}))return true;
    }
    return RotorOverlap(Pos);
}

void AValePawn::Move(float Dt,FVector Wish,bool Jump)
{
    using namespace Vale;
    FVector& Feet=Data->Feet;
    bool Swimming=Submerged(Feet+FVector(0,0,.7));
    bool WetFeet=Submerged(Feet+FVector(0,0,.1));
    JumpBuffer=Jump && !WasJump?.16f:FMath::Max(0.f,JumpBuffer-Dt);
    WasJump=Jump;
    LedgeGrace=Ground?.13f:FMath::Max(0.f,LedgeGrace-Dt);
    ShoreGrace=Swimming?.22f:FMath::Max(0.f,ShoreGrace-Dt);
    if(Data->Flying){Speed=Wish;LedgeGrace=ShoreGrace=JumpBuffer=0;}
    else
    {
        Speed.X=Wish.X*(Swimming?.55:1.);
        Speed.Y=Wish.Y*(Swimming?.55:1.);
        bool Rise=Jump || JumpBuffer>0;
        if(Swimming)Speed.Z=Rise?5.2:-1.9;
        else {
            // Leaving the water at waist height used to cancel swimming too
            // early to clear a bank. Consume one impulse per surface crossing.
            if(Rise && ShoreGrace>0 && (Wish.Size2D()>.1 || JumpBuffer>0)){
                Speed.Z=10.5;LedgeGrace=ShoreGrace=JumpBuffer=0;
            }else if(Rise && LedgeGrace>0){
                Speed.Z=8.5;LedgeGrace=ShoreGrace=JumpBuffer=0;
            }
            Speed.Z=FMath::Max(-32.,Speed.Z-25.*Dt);
        }
        if(WetFeet){
            FVector Push=CurrentAt(FloorCell(Feet+FVector(0,0,.1)));
            Speed.X+=Push.X*1.35;Speed.Y+=Push.Y*1.35;
        }
    }
    Ground=false;
    int Steps=FMath::Max(1,FMath::CeilToInt(Speed.Size()*Dt/.18));
    for(int K=0;K<Steps;K++) for(int I=0;I<3;I++)
    {
        double D=Speed[I]*Dt/Steps;
        if(!D)continue;
        FVector Next=Feet;
        Next[I]+=D;
        if(SiegeId>=0 && I!=2 && WaveNo){
            bool Crowded=false;
            for(int J=38;J<=43 && J<Herd.Num();J++){
                const auto& Mob=Herd[J];
                if(Mob.Health<=0 || Mob.Rising>0 || FMath::Abs(Mob.Pos.Z-Feet.Z)>1.6)continue;
                double Gap=FVector::DistSquared2D(Next,Mob.Pos);
                if(Gap<1. && Gap<FVector::DistSquared2D(Feet,Mob.Pos)){Crowded=true;break;}
            }
            if(Crowded)continue;
        }
        if(!Overlap(Next)){ Feet=Next; continue; }
        if(I==2 && D<0) Ground=true;
        // Find the contact plane without rounding the player into a neighboring block.
        for(int J=0;J<10;J++)
        {
            D*=.5;
            Next=Feet; Next[I]+=D;
            if(!Overlap(Next))Feet=Next;
        }
        Speed[I]=0;
    }
    if(Ground) Walk+=Speed.Size2D()*Dt*1.9;
    SetActorLocation(Feet*100);
}

void AValePawn::CalcCamera(float Dt,FMinimalViewInfo& Out)
{
    using namespace Vale;
    Cam->GetCameraView(Dt,Out);
    if(!Third && !Menu && SeedTime<0)Out.PerspectiveNearClipPlane=2.f;
    if(!Data)return;
    if(Test && FParse::Param(FCommandLine::Get(),TEXT("ValeCoats")) && TestPhase>0){
        Out.Rotation=Data->Look;
        Out.Location=Data->Feet*100;
        Out.FOV=52;
        return;
    }
    if(!Menu && FallenScout()){
        FVector Focus=Fort+FVector(0,0,1);
        for(int I=0;I<Scouts.Num();I++){
            if(!Scouts[I] || !Scouts[I]->IsVisible() || (DownMask&(1<<I)))continue;
            Focus=Scouts[I]->GetComponentLocation()*.01+FVector(0,0,1.35);
            break;
        }
        FVector Boom=FRotator(0,Data->Look.Yaw,0).Vector()*-4+FVector(0,0,6);
        FVector Eye=Focus;
        for(int J=1;J<=40;J++){
            FVector V=Focus+Boom*(J/40.);
            int B=At(FIntVector(FMath::FloorToInt32(V.X),FMath::FloorToInt32(V.Y),FMath::FloorToInt32(V.Z)));
            if(B && B!=Water)break;
            Eye=V;
        }
        Out.Location=Eye*100;
        Out.Rotation=(Focus*100-Out.Location).Rotation();
        Out.FOV=80;return;
    }
    Out.Rotation=Data->Look;
    Out.Location=Data->Feet*100+FVector(0,0,161+FMath::Sin(Walk)*2);
    if(Test && Third && FParse::Param(FCommandLine::Get(),TEXT("ValeBlows"))){
        Out.Location=Data->Feet*100+FVector(12,418,166);
        Out.Rotation=(Data->Feet*100+FVector(123,0,105)-Out.Location).Rotation();
        Out.FOV=63;return;
    }
    if(SeedTime>=0){SeedCamera(Out);return;}
    if(!Menu && FinaleTime>1.25f){
        float Kick=(FinaleTime-1.25f)*.85f;
        Out.Rotation.Pitch+=Kick*FMath::Sin(FinaleTime*53);
        Out.Rotation.Roll+=Kick*.6f*FMath::Sin(FinaleTime*39);
    }
    if(Menu && Menu!=2 && !TakingPhoto){
        auto& Lens=Out.PostProcessSettings;
        Out.PostProcessBlendWeight=1;
        Lens.bOverride_DepthOfFieldFocalDistance=true;
        Lens.DepthOfFieldFocalDistance=32.f;
        Lens.bOverride_DepthOfFieldFstop=true;
        Lens.DepthOfFieldFstop=2.8f;
    }
    if(Menu==11){
        Out.Rotation.Yaw+=FMath::Sin(Panorama*.055f)*28;
        Out.Rotation.Pitch=FMath::Clamp(Out.Rotation.Pitch,-12.,10.);
        return;
    }
    if(Menu==2)
    {
        Out.Location=FVector(4000,6400,5750);
        Out.Rotation=FRotator(-12,0,0);
        Out.FOV=54;
    }
    else if(Third)
    {
        FVector Back=-Out.Rotation.Vector()*10;
        for(int I=0;I<36;I++)
        {
            auto B=At(FloorCell((Out.Location+Back*2)/100));
            FVector Probe=(Out.Location+Back*2)/100;
            if((B && B!=Water) || Touching(FBox(Probe-FVector(.12),Probe+FVector(.12)),44)>=0)break;
            Out.Location+=Back;
        }
        Explorer->SetVisibility(FVector::Dist2D(Out.Location,Data->Feet*100)>65 || Out.Location.Z>Data->Feet.Z*100+215,true);
    }
}

// Amanatides-Woo grid traversal visits exactly the cells crossed by the view ray.
void AValePawn::Aim()
{
    using namespace Vale;
    FVector Start=Data->Feet+FVector(0,0,1.61+FMath::Sin(Walk)*.02);
    FVector Dir=Data->Look.Vector();
    FIntVector Cell=FloorCell(Start),Step;
    FVector Next,Delta;
    for(int I=0;I<3;I++)
    {
        Step[I]=Dir[I]>0?1:-1;
        Delta[I]=1./FMath::Max(1.e-10,FMath::Abs(Dir[I]));
        Next[I]=FMath::Abs(Cell[I]+(Step[I]>0)-Start[I])*Delta[I];
    }
    Aiming=false;
    for(;;)
    {
        int Axis=Next.X<Next.Y?0:1;
        if(Next.Z<Next[Axis])Axis=2;
        if(Next[Axis]>7.)break;
        Adjacent=Cell;
        Cell[Axis]+=Step[Axis];
        Next[Axis]+=Delta[Axis];
        if(At(Cell) && !(At(Cell)==Water && (Submerged(Start) || WaterLevel(Cell)<9)))
        {
            Target=Cell;
            Aiming=true;
            break;
        }
    }
}

void AValePawn::Sound(bool Place,int Id)
{
    using namespace Vale;
    if(Test)return;
    auto* Wave=NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(24000);
    Wave->NumChannels=1;
    Wave->Duration=.14f;
    TArray<int16> PCM;
    FRandomStream R(Id*354+19);
    float Low=0;
    for(int I=0;I<3360;I++)
    {
        float T=I/24000.f;
        Low=Low*.78f+R.FRandRange(-.22f,.22f);
        float Tone=FMath::Sin(T*(Place?970:1470)*(1-T*2));
        if(Place && Id==Copper)
            Tone=1.5f*FMath::Sin(T*3520)+.7f*FMath::Sin(T*9100);
        else if(!Place && Id==42)
            Tone=2*FMath::Sin(T*2680*(1-T*3));
        PCM.Add(int16(12500*FMath::Exp(-T*34)*(Low+(Place?.38f:.12f)*Tone)));
    }
    Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*2);
    UGameplayStatics::PlaySound2D(this,Wave);
}

bool AValePawn::Use(bool Place)
{
    using namespace Vale;
    if(!Aiming)return false;
    FIntVector P=Place?Adjacent:Target;
    if(!In(P)) { Tell(TEXT("Edge of the valley")); return false; }
    if(P.Z==Bottom){Tell(TEXT("Bedrock   /   256 blocks below the valley"));return false;}

    uint8 Old=At(P),B=Place?HeldBlock():uint8(Air);
    if(B==BedEnd)B=Bed;
    if(Visiting){
        if(Place && Old && Old!=Water)return false;
        CampAction(Request::Edit,P,B);if(Place)Sound(true,B);else ContactAudio(ToolId(),Old);Swing=.18f;return true;
    }
    if(Place && CamperAt(P))return false;
    if(Place && Old && Old!=Water)return false;
    if(InFlight(P)){Tell(TEXT("Stop moving blocks before editing"));return false;}
    if((Place && Occupied(FBox(FVector(P),FVector(P)+FVector(1)))))return false;
    if(Place && Touching(FBox(FVector(P)+FVector(.00001),FVector(P)+FVector(.99999)))>=0)
    {
        Tell(TEXT("Give the animal some room"));
        return false;
    }
    if(Place && B!=Water && FBox(FVector(P),FVector(P)+FVector(1)).Intersect(
        FBox(Data->Feet+FVector(-.299,-.299,.0001),Data->Feet+FVector(.299,.299,1.799))))return false;
    if(!Place)return Mine(P,ToolId());
    if(B==Bed){
        auto End=P+FIntVector(1,0,0);
        FBox Area(FVector(End)+FVector(.001),FVector(End)+FVector(.999));
        FBox Player(Data->Feet-FVector(.3,.3,0),Data->Feet+FVector(.3,.3,1.8));
        if(!In(End) || CamperAt(End) || At(End) || InFlight(End) || Area.Intersect(Player) || Touching(Area)>=0 || Occupied(Area)){
            Tell(TEXT("Bed needs two clear blocks along X"));return false;
        }
        Change(End,BedEnd,true);
    }
    Burst(P,B,true);
    Change(P,B,true);
    if(SiegeId>=0)++FortBuilt;
    CompleteStep(B==Lantern?34:2);
    Sound(Place,Place?B:Old);
    Swing=.18f;
    return true;
}

void AValePawn::SetTray(int Kind)
{
    Equipped=Kind==2;
    Data->UsingMachines=Kind==1;
    if(Equipped && !Survival)Data->PackedKit=true;
    if(Equipped && Locked(Gear))Gear=Vale::Pick;
    Pending=Blocking=Drawing=false;Charge=0;CubeMode=0;
    MessageTime=0;TrayTime=1.65f;Dirty=true;
}

void AValePawn::WeaponMenu(APlayerController* PC)
{
    auto Press=[&](FKey K){return PadPress.Contains(K) || PC->WasInputKeyJustPressed(K);};
    int W,H;PC->GetViewportSize(W,H);Vale::Layout L(W,H);
    float X=0,Y=0;int Over=-1;
    if(Pointer(PC,X,Y)){
        X=(X-L.CX)/L.S;Y=(Y-L.Top)/L.S;
        for(int I=0;I<Vale::GearCount;I++){
            float A=-420+282*(I%3),B=64+111*(I/3);
            if(X>=A && X<A+276 && Y>=B && Y<B+105)Over=I;
        }
    }
    if(Over>=0 && Hover!=Over)Choice=Over;
    Hover=Over;
    Choice=(Choice+9+Press(EKeys::Right)-Press(EKeys::Left)+3*(Press(EKeys::Down)-Press(EKeys::Up)))%9;
    bool Click=Press(EKeys::LeftMouseButton);
    if(Click && X>=330 && X<430 && Y>=0 && Y<53){Open(0);return;}
    int Picked=Press(EKeys::Enter) || (Click && X>=174 && X<420 && Y>=417 && Y<470)?Choice:Click?Over:-1;
    const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
    for(int I=0;I<Vale::GearCount;I++)if(Press(Keys[I]))Picked=I;
    if(Picked<0)return;
    if(Locked(Picked)){
        Open(4);
        SetGrid(WeaponPlan(Picked));
        return;
    }
    Gear=Picked;SetTray(2);Open(0);
}

void AValePawn::Select(int Id)
{
    using namespace Vale;
    if(Id==BedEnd)Id=Bed;
    if(Id==LiveLever)Id=Lever;
    if(Id>=Shaft && Id<=Reliquary)return;
    for(int I=0;I<10;I++)if(Id==Device(I)){
        Data->MachineSlot=I;SetTray(1);Tell(Name(Id));return;
    }
    SetTray(0);
    int Found=Data->Bar.IndexOfByKey(uint8(Id));
    if(Found>=0) Data->Slot=Found;
    else Data->Bar[Data->Slot]=Id;
    Dirty=true;
    Tell(Name(Id));
}

void AValePawn::Open(int Id)
{
    using namespace Vale;
    auto* PC=Cast<APlayerController>(GetController());
    if(Menu==7 && Id==0 && Neighbor>=0)Speak(Neighbor,7);
    if(Id==7 && Neighbor>=0)Speak(Neighbor,5);
    if(Menu==7 || Id==7){RequestId++;Waiting=false;RetryIn=0;InputLine.Empty();Question.Empty();Answer.Empty();}
    if(!Test && !Menu && (Id==5 || Id==3) && SiegeId<0 && !FScreenshotRequest::IsScreenshotRequested()){
        TakingPhoto=true;
        UGameViewportClient::OnScreenshotCaptured().AddUObject(this,&AValePawn::CaptureView);
        FScreenshotRequest::RequestScreenshot(false);
    }
    OptionsPage=false;NewSeedPage=false;LibraryAction=0;
    CancelCommands();CancelMelee();
    Menu=Id;PadPage=-1;
    if(IsValid(CountdownVoice)){
        if(Id==13)CountdownVoice->Stop();
        else CountdownVoice->SetPaused(Visiting && SiegeId>=0?HostPaused:Id!=0);
    }
    if(Id){Monitor=false;Help=false;}
    CubeMode=0;
    if(Id==0){FirstVisit=false;FromTitle=false;LoadWarning.Empty();}
    if(Id==9){
        GuidePage=Data->Collection.IsEmpty();
        FamilyFilter=-1;
        Data->Chosen=FMath::Clamp(Data->Chosen,0,FMath::Max(0,Data->Collection.Num()-1));
        BookPage=FMath::Max(0,Data->Collection.Num()-1-Data->Chosen)/5;
    }
    Choice=0;SaveIssue=Id==11?LoadWarning:FString();
    if(Id==4)SetGrid(Own(Shield)?int(Fang):int(Shield));
    Pending=Blocking=false;
    Drawing=false;Charge=0;
    if(Id==1)SetTray(0);
    if(Id==10){SetTray(1);Choice=Data->MachineSlot;}
    if(Id==16){SetTray(2);Choice=Gear;}
    if(Id==3){ReadLibrary();SeedEntry.Empty();}
    Hover=Swap=-1;
    Speed=FVector::ZeroVector;
    Delay=.23f;
    PC->bShowMouseCursor=Id!=0;
    if(Id) PC->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
    else {PC->SetInputMode(FInputModeGameOnly());Save();}
    Explorer->SetVisibility(Third||Menu==2,true);
}

static const FKey Numbers[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};

void AValePawn::LoadWorld(int Seed)
{
    Save();
    if(Dirty && !Test){SaveIssue=TEXT("Save failed. Please try again.");return;}
    UGameplayStatics::OpenLevel(this,TEXT("/Engine/Maps/Entry"),true,FString::Printf(TEXT("ValeSeed=%d"),Seed));
}

int AValePawn::ButtonAt(APlayerController* PC) const
{
    int W,H;float X,Y; PC->GetViewportSize(W,H);
    if(!Pointer(PC,X,Y))return -1;
    Vale::Layout L(W,H);
    X=(X-L.CX)/L.S;Y=(Y-L.Top)/L.S;
    if(Menu==5){
        float Y0=OptionsPage?43:165,Pitch=OptionsPage?44:62;
        if(FMath::Abs(X)>202 || Y<Y0 || Y>=Y0+Pitch*(OptionsPage?SettingsRows:5))return -1;
        return int((Y-Y0)/Pitch);
    }
    X+=213;
    if(X<28 || X>=398)return -1;

    if(Menu==3){
        if(Y>=145 && Y<197)return 6;
        if(Y>=210 && Y<262)return 2;
        if(Y>=276 && Y<328)return 3;
        if(Y>=342 && Y<400)return 4;
        if(Y>=412 && Y<456)return 5;
    }
    return -1;
}

void AValePawn::PauseMenu(APlayerController* PC)
{
    auto Press=[this,PC](FKey K){return PadPress.Contains(K) || PC->WasInputKeyJustPressed(K);};
    if(Press(EKeys::P)){Open(0);return;}
    int Over=ButtonAt(PC);
    if(Over>=0 && Over!=Hover)Choice=Over;
    Hover=Over;
    int CountRows=OptionsPage?SettingsRows:5;
    Choice=(Choice+CountRows+Press(EKeys::Down)-Press(EKeys::Up))%CountRows;
    int Pick=Press(EKeys::Enter)?Choice:Press(EKeys::LeftMouseButton)?Over:-1;
    if(!Visiting && Press(EKeys::N)){Open(3);return;}
    if(Press(EKeys::O)){Open(9);return;}
    if(Press(EKeys::F6)){Open(Tray()==2?16:Tray()==1?10:1);return;}
    if(Press(EKeys::K)){Open(6);return;}
    if(!OptionsPage){
        if(Pick==1){if(Visiting)StartRun(-1);else Open(3);return;}
        if(Pick==2){OptionsPage=true;Hover=-1;Choice=0;return;}
        if(Pick==3){CampScreen();return;}
        if(Pick==4)Pick=7;
    }else if(Pick==0){Open(5);Choice=2;return;}
    else if(Pick==7){Open(6);return;}
    switch(Pick)
    {
    case 0:Open(0);break;
    case 1:if(Visiting)StartRun(-1);else{CloseCamp();Open(11);}break;
    case 2:if(!Visiting)SwitchMode();Open(0);break;
    case 3:
        if(Data->Muted){Data->Classic=false;ToggleMusic();}
        else if(LakeSong && !Data->Classic){Data->Classic=true;Dirty=true;ScoreTick();}
        else ToggleMusic();
        break;
    case 4:Open(2);break;
    case 5:Quality(!Rich);break;
    case 6:Open(9);break;
    case 8:
#if !MILES_SOURCE_EDITION
        Open(15);if(!TVSending)LaunchTV(TEXT("scan"));break;
#endif
    case 10:VoiceToggle();break;
    case 9:
        if(!Visiting && SiegeId<0){
            if(Data->StepsDone==63)Data->StepsDone=0;
            Data->ShowSteps=!Data->ShowSteps;Dirty=true;Open(0);
        }
        break;
    case 7:
        Save();
        if(Dirty){SaveIssue=TEXT("Save failed. Game still open.");return;}
        FPlatformMisc::RequestExit(false);
        break;
    }
}

void AValePawn::VisitSeed()
{
    if(SeedEntry.IsEmpty())return;
    int Selected=FCString::Atoi(*SeedEntry);
    if(Selected==SaveId)Open(0);
    else LoadWorld(Selected);
}

void AValePawn::WorldMenu(APlayerController* PC)
{
    auto Press=[this,PC](FKey K){return PadPress.Contains(K) || PC->WasInputKeyJustPressed(K);};
    if(!NewSeedPage){BrowseWorlds(PC);return;}
    if(Press(EKeys::Escape)){Open(FromTitle?11:3);return;}
    float PX=0,PY=0;int PW,PH;PC->GetViewportSize(PW,PH);Vale::Layout SL(PW,PH);
    if(Press(EKeys::LeftMouseButton) && Pointer(PC,PX,PY) && PX>SL.CX+293*SL.S && PY<SL.Top+55*SL.S){Open(FromTitle?11:3);return;}
    Hover=ButtonAt(PC);
    int Action=Press(EKeys::LeftMouseButton)?Hover:-1;
    if(Press(EKeys::N)){Open(FromTitle?11:0);return;}
    if(Action==5){Open(FromTitle?11:3);return;}
    if(Press(EKeys::BackSpace)&&SeedEntry.Len())SeedEntry.LeftChopInline(1);
    if(Press(EKeys::Delete)||Action==6)SeedEntry.Empty();
    if(Action==3)SeedEntry=TEXT("0");
    if(Press(EKeys::R)||Action==2)
    {
        int NewSeed;
        do NewSeed=FMath::RandRange(1,99999999);while(Worlds.Contains(NewSeed));
        SeedEntry=FString::FromInt(NewSeed);
    }
    for(int I=0;I<10;I++)if(Press(I?Numbers[I-1]:EKeys::Zero))
    {
        if(SeedEntry==TEXT("0"))SeedEntry.Empty();
        if(SeedEntry.Len()<8)SeedEntry+=FString::FromInt(I);
    }
    if(Worlds.Num() && (Press(EKeys::Left)||Press(EKeys::Right)))
    {
        int Pos=Worlds.IndexOfByKey(FCString::Atoi(*SeedEntry));
        bool Forward=Press(EKeys::Right)||Action==1;
        Pos=(Pos<0?(Forward?0:Worlds.Num()-1):(Pos+Worlds.Num()+(Forward?1:-1))%Worlds.Num());
        SeedEntry=FString::FromInt(Worlds[Pos]);
    }
    if(Press(EKeys::Enter)||Action==4){if(SeedEntry.IsEmpty())StartFresh();else VisitSeed();}
}

void AValePawn::HandleMenu(APlayerController* PC)
{
    using namespace Vale;
    auto Press=[this,PC](FKey Key){return PadPress.Contains(Key) || PC->WasInputKeyJustPressed(Key);};
    int W,H; PC->GetViewportSize(W,H);
    float X=0,Y=0;
    Hover=Pointer(PC,X,Y)?Layout(W,H).Hit(X,Y,Menu==2):-1;
    bool Click=Press(EKeys::LeftMouseButton);
    if(Press(EKeys::Escape) || (Click && Hover==99)){Open(0);return;}
    if(Menu==1)
    {
        if(Press(EKeys::E)){Open(0);return;}
        for(int I=0;I<9;I++) if(Press(Numbers[I]))
        {
            Data->Slot=I;
            if(Hover>0 && Hover<=Practice)Data->Bar[I]=Hover;
            Swap=-1;
        }
        if(Press(EKeys::RightMouseButton)) Swap=-1;
        if(Click && Hover>0 && Hover<=Practice)
        {
            Data->Bar[Data->Slot]=Hover;
            Swap=-1;
        }
        if(Click && Hover>=40 && Hover<49)
        {
            int Dest=Hover-40;
            if(Swap>=0){Data->Bar.Swap(Swap,Dest);Swap=-1;}
            else Swap=Dest;
            Data->Slot=Dest;
        }
    }
    else
    {
        if(Press(EKeys::F4)){Open(0);return;}
        for(TCHAR C='A';C<='Z';C++)
        {
            FKey Key(FName(*FString::Chr(C)));
            if(Press(Key) && Prompt.Len()<32)Prompt.AppendChar(FChar::ToLower(C));
        }
        if(Press(EKeys::SpaceBar) && Prompt.Len()<32)Prompt+=TEXT(" ");
        if(Press(EKeys::BackSpace) && Prompt.Len())Prompt.LeftChopInline(1);
        if(Press(EKeys::Delete))Prompt.Empty();
        if(Press(EKeys::Enter) || (Click && Hover==70))Generate(Prompt);
        if(Click && Hover>=50 && Hover<60)
        {
            int Part=(Hover-50)/2, N=Part==0?5:Part==4?4:10;
            Data->Style[Part]=(Data->Style[Part]+N+(Hover%2?1:-1))%N;
            Character();
        }
        if(PC->IsInputKeyDown(EKeys::RightMouseButton))
        {
            static float LastX=0;
            if(!Press(EKeys::RightMouseButton))Orbit+=(X-LastX)*.65f;
            LastX=X;
        }
    }
}

void AValePawn::Tick(float Delta)
{
    using namespace Vale;
    Super::Tick(Delta);
#if PLATFORM_WINDOWS
    // The game window may not be attached to the viewport during BeginPlay.
    if(!GIsEditor)SetMilesIcon(GetWorld()->GetGameViewport());
#endif
    if(VoiceProcess.IsValid())VoiceTick();
    auto* PC=Cast<APlayerController>(GetController());
    if(!PC || !Data)return;
    if(Menu==11 && !Camp)BrowseCamp();
    if(Camp && !Visiting && !Hosting && Menu!=11 && Menu!=17)CloseCamp();
    if(Camp)CampTick(Delta);
    if(MapStream && TVSending)TVMap();
    if(Visiting && !ReadyLAN){
        if(PC->WasInputKeyJustPressed(EKeys::Escape)||PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right))StartRun(-1);
        if(Test)SelfTest();
        return;
    }
    if(SeedTime>=0){
        bool Skip=PC->WasInputKeyJustPressed(EKeys::Escape) || PC->WasInputKeyJustPressed(EKeys::SpaceBar)
            || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right);
        TickSeed(FMath::Min(.0667f,Delta),Skip);
        ScoreTick();
        if(Test)SelfTest();
        return;
    }
    if(TakingPhoto && !FScreenshotRequest::IsScreenshotRequested()){
        TakingPhoto=false;
        UGameViewportClient::OnScreenshotCaptured().RemoveAll(this);
    }
    const bool WasChoosing=CommandWheel;
    if(!Test)ReadCommands(PC,Delta);
    if(CommandWheel && !Hosting && !Visiting && !Camp)Delta*=.16f;
    if(Menu==11)Panorama+=Delta;
    if(Menu==11 && !PC->bShowMouseCursor)Open(11);
    Elapsed+=Delta;
    float Dt=FMath::Min(.05f,Delta);
    if(!Menu){
        ChainTime-=Dt;FollowTime-=Dt;BufferTime-=Dt;
        if(ChainGear>=0 && (!Equipped || ChainGear!=Gear || (Pending && Placing)))CancelMelee();
    }
    if(!Menu)TrayTime=FMath::Max(0.f,TrayTime-Dt);
    Delay-=Dt; Swing=FMath::Max(0.f,Swing-Dt); MessageTime-=Dt;
    SaveIn+=Dt;
    if(!Menu && !Visiting && SiegeId<0 && !(Data->StepsDone&8)){
        for(auto Town:Data->Towns)if(FVector::Dist2D(Data->Feet,FVector(Town))<18){CompleteStep(8);break;}
    }
    if(Dirty && SaveIn>2)Save();
    auto Press=[this,PC](FKey K){return PadPress.Contains(K) || PC->WasInputKeyJustPressed(K);};
    auto Down=[this,PC](FKey K){return PadHold.Contains(K) || PC->IsInputKeyDown(K);};
    ReadPad(PC,Dt);
    if(TVProcess.IsValid())PollTV();
    if(!Menu && Down(EKeys::LeftControl) && Press(EKeys::F7)){Monitor=!Monitor;WatchTown=-1;}
    if(Monitor && !Menu){
        if(Press(EKeys::PageDown))WatchTown=(WatchTown+2)%5-1;
        if(Press(EKeys::PageUp))WatchTown=(WatchTown+5)%5-1;
    }
    int TabClick=-1;
    if((Menu==1 || Menu==10 || Menu==16) && Press(EKeys::LeftMouseButton)){
        int W,H;PC->GetViewportSize(W,H);Layout L(W,H);float MX=0,MY=0;
        if(Pointer(PC,MX,MY)){
            float X=(MX-L.CX)/L.S+211,Y=(MY-L.Top)/L.S+74;
            if(X>=0 && X<411 && Y>=0 && Y<36)TabClick=int(X/137);
        }
    }
    bool ReturnToGame=false;
    if(Menu && Menu!=3 && Menu!=5 && Menu!=9 && Press(EKeys::LeftMouseButton))
    {
        float MX=0,MY=0;int W=0,H=0;
        PC->GetViewportSize(W,H);
        float S=FMath::Min(W/1280.f,H/720.f);
        ReturnToGame=Pointer(PC,MX,MY) && MX>=W-214*S && MY<=72*S;
    }
    if(Test && !FParse::Param(FCommandLine::Get(),TEXT("ValeBlows")) && !FParse::Param(FCommandLine::Get(),TEXT("ValePad")) && !FParse::Param(FCommandLine::Get(),TEXT("ValeTrays")) && !FParse::Param(FCommandLine::Get(),TEXT("ValeAwareness"))){Aim();Ground=true;}
    else if(Menu==17)CampMenu(PC);
    else if(Menu==15)TVMenu(PC);
    else if(TabClick>=0)Open(TabClick==0?1:TabClick==1?10:16);
    else if((Menu==1 || Menu==10 || Menu==16) && Press(EKeys::Tab))Open(Menu==1?10:Menu==10?16:1);
    else if((Menu==1 || Menu==10 || Menu==16) && Press(EKeys::F6))Open(0);
    else if(Menu==16){
        if(ReturnToGame || Press(EKeys::Escape))Open(0);
        else WeaponMenu(PC);
    }
    else if(Menu>=11)StageMenu(PC);
    else if(Menu==3)WorldMenu(PC);
    else if(Menu==5 && OptionsPage && Press(EKeys::Escape)){Open(5);Choice=2;}
    else if(Menu && (ReturnToGame||Press(EKeys::Escape)||Press(EKeys::F1)))Open(0);
    else if(!Menu && CubeMode && Press(EKeys::Escape))Open(9);
    else if(Menu==9)Roster(PC);
    else if(Menu>=6)Journal(PC);
    else if(Menu==5)PauseMenu(PC);
    else if(Menu==4)Workshop(PC);
    else if(Menu)HandleMenu(PC);
    else if(CommandWheel || WasChoosing){
        if(Press(EKeys::Escape) || Press(EKeys::RightMouseButton) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom)){
            CancelCommands();Requested=-1;
        }
        Pending=Drawing=false;CancelMelee();
        Move(Dt,FVector::ZeroVector,false);
    }
    else if(Press(EKeys::Escape)||Press(EKeys::F1)||Press(EKeys::P))Open(SiegeId>=0?14:5);
    else if(Press(EKeys::F9))CampScreen();
    else if(SiegeId>=0 && (HostPaused || FallenScout())){
        Pending=Blocking=Drawing=false;
        Speed=FVector::ZeroVector;
        float MX,MY;PC->GetInputMouseDelta(MX,MY);
        Data->Look.Yaw=FRotator::NormalizeAxis(Data->Look.Yaw+MX*.145+PadLook.X*Dt*175);
        Data->Look.Pitch=FMath::Clamp(Data->Look.Pitch+MY*.145+PadLook.Y*Dt*118,-89.,89.);
    }
    else if(Press(EKeys::C) && Survival)Open(4);
    else if(!Visiting && SiegeId<0 && Press(EKeys::N))Open(3);
    else if(Press(EKeys::O))Open(9);
    else if(SiegeId<0 && Press(EKeys::K))Open(6);
    else if(Press(EKeys::I))Open(8);
    else if(Press(EKeys::F6))Open(Tray()==2?16:Tray()==1?10:1);
    else if(Press(EKeys::X) && Aiming && At(Target)>=Lever)Operate(Target);
    else if(!Visiting && Press(EKeys::X) && Aiming && (At(Target)==Bed || At(Target)==BedEnd || At(Target)==Chest))Furnish(Down(EKeys::LeftShift));
    else if(Press(EKeys::X) && Neighbor>=0)Open(7);
    else if(Press(EKeys::E))Open(1);
    else if(Press(EKeys::F4) && !Down(EKeys::LeftAlt) && !Down(EKeys::RightAlt))Open(2);
    else
    {
        if(Press(EKeys::H))Help=!Help;
        if(SiegeId>=0 && Press(EKeys::F))FieldAid(ScoutId);
        if(Press(EKeys::J)){
            if(SiegeId>=0 && HeartHP<100 && FVector::Dist(Data->Feet,Fort)<=3)MendHeart(Data->Feet);
            else Service(false);
        }
        if(Press(EKeys::U))Service(true);
        if(Press(EKeys::F8))Quality(!Rich);
        if(!Visiting && Press(EKeys::B))Invite();
        if(!Visiting && Press(EKeys::Z)){CubeMode=0;ThrowCube(false);}
        if(!Visiting && Press(EKeys::Y)){CubeMode=0;ThrowCube(true);}
        if(Press(EKeys::M))ToggleMusic();
        if(Press(EKeys::V)) Third=!Third;
        if(!Visiting && Press(EKeys::T)){
            const bool ChangeHour=!Survival && (Partner<0 || PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift));
            if(ChangeHour){
                Data->Hour=Data->Hour<8?8.5f:Data->Hour<12?12:Data->Hour<17?17:Data->Hour<19?21:8.5f;
                SunTimer=0;Dirty=true;
            }else if(Partner>=0)SetStance(Partner,(Stance(Partner)+1)%5);
        }
        if(SiegeId<0 && Press(EKeys::F)){Data->Flying=!Data->Flying;Speed.Z=0;Tell(Data->Flying?TEXT("Flight   /   Space up     Ctrl down"):TEXT("Walking"));}
        if(!Visiting && SiegeId<0 && Press(EKeys::G))SwitchMode();
        if(!Visiting && SiegeId>=0 && !WaveNo && Press(EKeys::Enter))RoundTime=0;
        if(SiegeId<0 && Press(EKeys::Home))Homeward();
        float X,Y;PC->GetInputMouseDelta(X,Y);
        Data->Look.Yaw=FRotator::NormalizeAxis(Data->Look.Yaw+X*.145+PadLook.X*Dt*175);
        Data->Look.Pitch=FMath::Clamp(Data->Look.Pitch+Y*.145+PadLook.Y*Dt*118,-89.,89.);
        FRotator Flat(0,Data->Look.Yaw,0);
        int Forward=(Down(EKeys::W)||Down(EKeys::Up))-(Down(EKeys::S)||Down(EKeys::Down));
        int Rightward=(Down(EKeys::D)||Down(EKeys::Right))-(Down(EKeys::A)||Down(EKeys::Left));
        FVector Wish=Flat.RotateVector(FVector(Forward+PadMove.Y,Rightward+PadMove.X,0)).GetClampedToMaxSize(1.);
        if(Test && TestPhase>=599 && TestPhase<672 && FParse::Param(FCommandLine::Get(),TEXT("ValeBlows")))
            Wish=FVector(8./4.9,0,0);
        if(Data->Flying)Wish.Z=Down(EKeys::SpaceBar)-Down(EKeys::LeftControl);
        Blocking=CanGuard() && Down(EKeys::R);
        if(Blocking){Drawing=Pending=false;Charge=0;CancelMelee();}
        Move(Dt,Wish*(Chill>0?.57:1.)*(Data->Flying?1.55:1.)*(Blocking?2.6:Down(EKeys::LeftShift)?8.:4.9),Down(EKeys::SpaceBar));
        bool Toggle=Press(EKeys::Q) || Press(EKeys::Tab);
        if(Toggle)SetTray(Press(EKeys::Tab)?(Tray()+1)%3:Equipped?0:2);
        bool Machine=Tray()==1;
        int Slots=Machine?10:Equipped?int(GearCount):9;
        int Old=Machine?Data->MachineSlot:Equipped?Gear:Data->Slot, Selected=Old;
        for(int I=0;I<Slots;I++)if(Press(I==9?EKeys::Zero:Numbers[I]))Selected=I;
        int Scroll=Press(EKeys::MouseScrollDown)-Press(EKeys::MouseScrollUp);
        if(Scroll)do Selected=(Selected+Slots+Scroll)%Slots;while(Equipped && Locked(Selected));
        if(Equipped && Locked(Selected))
        {
            Tell(Survival?TEXT("Craft this weapon with C"):TEXT("G   Survive to earn this weapon"));
            Selected=Locked(Gear)?int(Pick):Gear;
        }
        if(Old!=Selected)Dirty=true;
        if(Machine)Data->MachineSlot=Selected;else if(Equipped)Gear=Selected;else Data->Slot=Selected;
        if(Toggle || Old!=Selected || Press(EKeys::MiddleMouseButton)){Pending=false;CancelMelee();}
        if(Toggle || Old!=Selected)
        {
            Drawing=false; Charge=0;
            Tell(Equipped?GearName(Gear):Name(HeldBlock()));
        }
        Aim();
        if(Aiming && Press(EKeys::MiddleMouseButton))
        {
            Select(At(Target));
            Drawing=false;Charge=0;
        }
        bool Left=Down(EKeys::LeftMouseButton),RightButton=Down(EKeys::RightMouseButton);
        if(Test && FParse::Param(FCommandLine::Get(),TEXT("ValeBlows"))){
            Left=(TestPhase>=39 && TestPhase<85) || (TestPhase>=115 && TestPhase<161) ||
                (TestPhase>=191 && TestPhase<272) || (TestPhase>=321 && TestPhase<349) || (TestPhase>=390 && TestPhase<436) || (TestPhase>=486 && TestPhase<534) || (TestPhase>=550 && TestPhase<576) || (TestPhase>=687 && TestPhase<767);
        }
        bool Melee=Equipped && Blows::Melee(Gear);
        if(Melee && !Blocking && Press(EKeys::LeftMouseButton))BufferTime=.17f;
        if(Pending && StrikeLead>0 && Gear==ChainGear && !Placing){
            if(Gear==Lance && Ground && !Data->Flying && !Blocking && !CubeMode &&
               (!Survival || Data->Wear.FindRef(Gear)<Capacity(Gear))){
                auto Drive=[this](float LeftTime){return FMath::SmoothStep(0.f,1.f,1-LeftTime/(.72f*StrikeLead));};
                Lunge(-1,ThrustAxis,(ChainIndex==2?1.12:.82)*(Drive(ImpactIn-Dt)-Drive(ImpactIn)));
            }
            float Lead=Gear==Hammer?.23f:Gear==Blade?.12f:.10f;
            if(ImpactIn>Lead && ImpactIn-Dt<=Lead)SwingAudio(Gear,ChainIndex==2?1.08f:.94f);
        }
        if(CubeMode){
            CancelMelee();
            Pending=Drawing=Blocking=false;
            if(Press(EKeys::RightMouseButton)){CubeMode=0;Tell(TEXT("Cube put away"));}
            else if(Press(EKeys::LeftMouseButton) && !CubeFlight){ThrowCube(CubeMode==2);CubeMode=0;}
            Delay=.32f;
        }
        else if(Pending && (ImpactIn-=Dt)<=0)
        {
            Pending=false;
            if(Equipped && !Placing)ToolAction();
            else {if(!Use(Placing) && Placing && SiegeId>=0)Tell(TEXT("Placement blocked   /   Try a clear space"),.9f);Delay=.15f;}
            Aim();
        }
        if(CubeMode || CubeFlight)Delay=.24f;
        else if(Blocking)Delay=.13f;
        else if(Equipped && (Gear==Bow || Gear==Volley))
        {
            if(RightButton){Drawing=false;Charge=0;}
            else if(Delay<=0 && Left){Drawing=true;Charge=FMath::Min(1.f,Charge+Dt*1.35f);}
            else if(Drawing && !Left)Shoot();
        }
        else if(!Pending && Delay<=0 && (Left||RightButton||(Melee && BufferTime>0)))
        {
            Pending=true;
            Placing=!Left && RightButton;
            if(Melee && !Placing)BeginMelee();
            else{CancelMelee();ImpactIn=.075f;Swing=.255f;}
        }
        if(!Equipped && !Left && !RightButton && Delay<.14)Delay=0;
        if(Aiming && (!Equipped || Gear<=Spade))DrawDebugBox(GetWorld(),FVector(Target)*100+FVector(50),FVector(50.45),FColor(255,245,195),false,0,0,1.2f);
    }
    Explorer->SetVisibility(Third||Menu==2,true);
    if(Menu==2)
    {
        FVector View=FRotator(-12,0,0).Vector();
        Explorer->SetWorldLocationAndRotation(FVector(4000,6400,5750)+View*475+FVector(0,-106,-96),FRotator(0,150+Orbit,0));
    }
    else Explorer->SetWorldLocationAndRotation(Data->Feet*100,FRotator(0,Data->Look.Yaw,0));
    Gait=FMath::FInterpTo(Gait,!Menu && !Data->Flying?FMath::Clamp(float(Speed.Size2D()/7.),0.f,1.f):0.f,Dt,13);
    PoseWalker(0,Walk,Gait,Swing*3.8f);
    if(Third && !Menu)PoseFighter(0,AttackCode());
    for(USceneComponent* Layer:Cam->GetAttachChildren())if(Layer && Layer->ComponentHasTag(TEXT("Skyline"))){
        FVector Anchor=Menu==2?FVector(4000,6400,0):FVector(Data->Feet.X,Data->Feet.Y,0)*100;
        Anchor.Z=Layer->GetRelativeLocation().Z;
        Layer->SetWorldLocation(Anchor);
    }
    Stream();
    if(!Menu)
    {
        if(!HostPaused)RallyTime=FMath::Max(0.f,RallyTime-Delta);
        if(SiegeId>=0 && !Visiting)SiegeTick(Delta);
        if(SiegeId>=0 && Visiting && FVector::Dist(Data->Feet,Fort)>32)FallInSiege();
        if(Menu==13)return;
        Day(Dt);
        Chill=Survival?FMath::Max(0.f,Chill-Dt):0;
        if(!FallenScout() && !HostPaused)FightTick(Dt);
        // Large raiders can lean into the lens even with separated feet.
        if(SiegeId>=0 && FortSight)for(int I=38;I<44 && I<Herd.Num() && I*3+2<Wildlife.Num();I++){
            bool Near=!Third && !FallenScout() && FVector::DistSquared(Data->Feet,Herd[I].Pos)<2.25;
            auto* Mat=Near?FortSight.Get():Land.Get();
            for(int J=0;J<3;J++){
                auto* Part=Wildlife[I*3+J].Get();
                if(Part && Part->GetMaterial(0)!=Mat)Part->SetMaterial(0,Mat);
            }
        }
        if(!Visiting){
            Animals(Dt);
            Realm(Dt);StormTick(Dt);MachineTick(Dt);Sparkle(Dt);
            FlyArrows(Dt);
            PartnerTick(Dt,CommandMove);CommandMove=false;FinaleTick(Dt);
        }
    }
    // Rebuild at most one animal per frame. Separate entry/exit radii avoid
    // repeated mesh uploads when walking back and forth at the boundary.
    for(int Id=0;Id<Herd.Num();++Id){
        const auto& Beast=Herd[Id];
        if(Beast.Pos.Z<0 || !Wildlife.IsValidIndex(Id*3+2))continue;
        if(Beast.DetailedCoat!=WildlifeDetail::ShouldDetail(Beast,Rich,Data->Feet)){
            Species(Beast.Kind,Beast.Variant,Id);
            break;
        }
    }
    if(!Menu && !HostPaused)TrailTick(Dt);
    if(SiegeId>=0 && (!Visiting || ReadyLAN))FortVisuals(Menu || HostPaused?0:Dt);
    if(!Visiting)Gravity(Menu?0:Dt);
    VillageTick(Menu?0:Dt);
    bool Torch=Night() && Equipped && !Locked(Gear) && (!Survival || Data->Wear.FindRef(Gear)<Capacity(Gear));
    int Power=Torch?ToolTier(Gear)+(Gear>=Blade?2:0)+(Gear==Volley?2:0)+Own(Fang):0;
    MineLight->SetWorldLocation(Data->Feet*100+FVector(0,0,135)+FRotator(0,Data->Look.Yaw,0).RotateVector(FVector(13,12,0)));
    const bool Arcane=Torch && Gear==Staff;
    // A wide, gently fading light keeps the staff bright across a clearing
    // without a hot spot on the player's hands. Restore physical falloff on swap.
    MineLight->SetUseInverseSquaredFalloff(!Arcane);
    MineLight->SetLightFalloffExponent(Arcane?3.f:8.f);
    MineLight->SetLightColor(Arcane?FLinearColor(.66f,.20f,1.f):FLinearColor(1.f,.77f,.53f));
    MineLight->SetAttenuationRadius(Arcane?1850:Torch?360+Power*174:1050);
    MineLight->SetIntensity(Arcane?(Rich?2.1f:1.65f):Torch?(280+Power*185)*(Rich?1.28f:1.f):1150);
    MineLight->SetVisibility((Torch || Data->Feet.Z<14) && Menu!=2);
    ScoreTick();
    Lanterns(Dt);
    ScatterTick(Menu?0:Dt);
    Animate(Dt);
    if(Waiting && RetryIn>0 && (RetryIn-=Delta)<=0)Reply();
    if(Test)SelfTest();
}
