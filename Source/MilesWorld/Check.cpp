#include "Vale.h"
#include "Talents.h"
#include "GameFramework/PlayerInput.h"
#include "InputKeyEventArgs.h"
#include "Engine/GameViewportClient.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"
#include "Sound/SoundWave.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "Components/DirectionalLightComponent.h"

void AValePawn::SelfTest()
{
    using namespace Vale;
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeVoiceTest"))){
        static double Started=FPlatformTime::Seconds(),Answered=0;
        const double Now=FPlatformTime::Seconds();
        static bool VoiceRequested=false;
        if(!VoiceRequested && Now-Started>1){VoiceRequested=true;VoiceToggle();}
        if(VoiceRequested && TestPhase==0 && !LiveVoices){FPlatformMisc::RequestExit(false);return;}
        if(!TestPhase && VoicePort){
            Neighbor=0;Open(7);InputLine=TEXT("What can you make for my adventure?");Ask();TestPhase++;
        }else if(TestPhase==1 && !Waiting){
            Answered=Now;TestPhase++;
            UE_LOG(LogTemp,Display,TEXT("VOX local reply in %.3fs length=%d"),Now-Started-1,Answer.Len());
        }
        if(TestPhase==2 && Now-Answered>26){
            VoiceToggle();TestPhase++;
            UE_LOG(LogTemp,Display,TEXT("VOX stopped=%d"),int(!VoiceProcess.IsValid() && !LiveVoices));
        }
        if((Answered && Now-Answered>35) || Now-Started>150)FPlatformMisc::RequestExit(false);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeLightStudy"))){
        struct Viewpoint {FVector Feet;FRotator Look;float Hour;};
        static const Viewpoint Views[]={
            {{43,63,22},{-11,-12,0},9},
            {{63,55,19},{-23,100,0},14},
            {{62,55,17},{6,0,0},17.1f},
            {{43,63,22},{-11,-12,0},21},
            {{45,62,27},{-18,15,0},7.25f},
            {{38.5,64.5,20},{-12,15,0},11},
        };
        if(FScreenshotRequest::IsScreenshotRequested())return;
        int I=TestPhase/80;
        if(I>=UE_ARRAY_COUNT(Views)){FPlatformMisc::RequestExit(false);return;}
        if(!TestPhase){Open(0);Quality(!FParse::Param(FCommandLine::Get(),TEXT("StudyStandard")));}
        TakingPhoto=true;
        Held->SetVisibility(false,true);Forearm->SetVisibility(false,true);Guard->SetVisibility(false,true);
        Data->Flying=true;Data->Feet=Views[I].Feet;Data->Look=Views[I].Look;Data->Hour=Views[I].Hour;
        if(TestPhase%80==0){Lighting();Stream(true);}
        static double StartTime;
        if(TestPhase%80==30)StartTime=FPlatformTime::Seconds();
        if(TestPhase++%80==79){
            UE_LOG(LogTemp,Display,TEXT("STUDY view=%d frame_ms=%.2f"),I,(FPlatformTime::Seconds()-StartTime)*1000/49);
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Study%d.png"),I)),false,false);
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeBlows"))){AnimationTest();return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeArmory"))){PatrolTest();return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeLanHost")) || FParse::Param(FCommandLine::Get(),TEXT("ValeLanGuest"))){CampTest();return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("FortSightTest"))){
        if(SiegeId<0){StartRun(1);return;}
        if(FScreenshotRequest::IsScreenshotRequested())return;
        auto Capture=[](const TCHAR* File){
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/File),false,false);
        };
        const FVector Eye=Data->Feet+FVector(0,0,1.61);
        const FIntVector Wall(FMath::FloorToInt(Fort.X)+3,FMath::FloorToInt(Fort.Y),FMath::FloorToInt(Fort.Z)+1);
        if(!TestPhase){
            Data->Look=FRotator::ZeroRotator;
            for(int J=-3;J<=3;J++)for(int K=-1;K<2;K++)SetCell(Wall+FIntVector(0,J,K),J==1 && !K?Spikes:Brick);
            for(int J=-3;J<=3;J++)RefreshColumn(Wall+FIntVector(0,J,0));
            Change(Wall+FIntVector(3,0,0),Lantern);
            Elapsed=0;TestPhase++;
        }else if(TestPhase==1 && Elapsed>2){
            Capture(TEXT("SightSolid.png"));TestPhase++;
        }else if(TestPhase==2){
            for(int J=-3;J<=3;J++)for(int K=-1;K<2;K++){
                auto Q=Wall+FIntVector(0,J,K);SetCell(Q,At(Q),true);
            }
            for(int J=-3;J<=3;J++)RefreshColumn(Wall+FIntVector(0,J,0));
            Elapsed=0;TestPhase++;
        }else if(TestPhase==3 && Elapsed>2){
            Capture(TEXT("SightFade.png"));TestPhase++;
        }else if(TestPhase==4){
            Equipped=true;Gear=Bow;WaveNo=1;RoundTime=8;Elapsed=0;TestPhase++;
        }else if(TestPhase==5 && Elapsed>.5f){
            Capture(TEXT("SightBow.png"));TestPhase++;
        }else if(TestPhase==6){
            FVector Touch;
            bool OK=FortSight && FortPieces.Contains(Wall) && !FortPieces.Contains(Wall+FIntVector(3,0,0)) &&
                Strike(Eye,Eye+FVector(7,0,0),0,Touch,0,true) && FMath::IsNearlyEqual(Touch.X,double(Wall.X),.01);
            Change(Wall,Air);
            UE_LOG(LogTemp,Display,TEXT("SIGHT pass=%d"),int(OK && !FortPieces.Contains(Wall)));
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeFort"))){
        if(SiegeId<0){StartRun(1);return;}
        auto Capture=[](FString File){FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/File),false,false);};
        if(FScreenshotRequest::IsScreenshotRequested())return;
        if(!TestPhase){
            // Test the same repair path as the keyboard and the server.
            HitHeart(40);MendHeart(Fort+FVector(5,0,0));bool Ok=HeartHP==60;
            MendHeart(Fort);MendHeart(Fort);Ok &= HeartHP==88 && Patches==1;
            RepairWait=0;MendHeart(Fort);Ok &= HeartHP==100 && !Patches;
            FIntVector Q(FMath::FloorToInt32(Fort.X)+3,FMath::FloorToInt32(Fort.Y),FMath::FloorToInt32(Fort.Z)+2);
            Change(Q,Spikes);WeakenWall(Q);Ok &= BrokenTraps.Contains(Q);Operate(Q);
            Ok &= !BrokenTraps.Contains(Q) && At(Q)==Spikes;Change(Q,Air);
            UE_LOG(LogTemp,Display,TEXT("FORT repair pass=%d"),int(Ok));
            Patches=2;RepairWait=0;MessageTime=0;Grace=0;
            Data->Feet=Fort+FVector(3,-1,1.1);Data->Look=(Fort-Data->Feet-FVector(0,0,.95)).Rotation();
            SetActorLocation(Data->Feet*100);
            TestPhase++;Elapsed=0;
        }else if(TestPhase==1 && Elapsed>1){
            Capture(TEXT("FortHeart.png"));TestPhase++;
        }else if(TestPhase==2 && !WaveNo){
            Data->Feet=Fort+FVector(-2,-3,4);SetActorLocation(Data->Feet*100);
            Data->Look=FRotator(-42,30,0);RoundTime=0;
        }else if(TestPhase==2 && WaveNo==1 && RoundTime<24){
            Capture(TEXT("FortRaid.png"));TestPhase++;
        }else if(TestPhase==3 && WaveNo==1){RoundTime=0;
        }else if(TestPhase==3 && WaveNo==2 && RallyTime<.8f){
            Capture(TEXT("FortFinal.png"));TestPhase++;
        }else if(TestPhase==4){
            HitHeart(100);UE_LOG(LogTemp,Display,TEXT("FORT defeat pass=%d"),int(Menu==13 && !Won && HeartHP==0));
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeTrail"))){
        if(Elapsed<1)return;
        Herd.SetNum(85);
        auto& TestHunter=Herd[53];
        TestHunter=Critter();TestHunter.Kind=19;TestHunter.Variant=200;TestHunter.Health=TestHunter.MaxHealth();
        TestHunter.Pos=FVector(.5,.5,Height-6);
        TestHunter.Bounds=FBox(TestHunter.Pos-FVector(.3,.3,0),TestHunter.Pos+FVector(.3,.3,2));
        TestHunter.Hull.Add(TestHunter.Bounds);
        Survival=true;Grace=0;ActiveVault=-1;PartyFlags[0]=1;
        auto Spot=[&](double X){
            Data->Feet=TestHunter.Pos+FVector(X,0,0);
            TestHunter.Notice=TestHunter.Alert=0;
            int Frames=0;
            for(int N=1;N<=24;N++)if(Hunt(53,.05f)){Frames=N;break;}
            UE_LOG(LogTemp,Display,TEXT("TRAIL approach=%.0f frames=%d"),X,Frames);
            return Frames;
        };
        bool Ok=Spot(15)==0 && Spot(-6)==0 && Spot(-4)>=18 && Spot(13)>=18;
        FIntVector Wall(3,0,Height-5);
        Change(Wall,Brick);Ok &= Spot(10)==0;Change(Wall,Air);
        TestHunter.Crowned=true;
        Ok &= Spot(19)==0 && Spot(-8)==0 && Spot(17)>=11;
        Data->Feet=TestHunter.Pos+FVector(43,0,0);TrailTick(.05f);Ok &= Tracks[0].Id==-1;
        Data->Feet=TestHunter.Pos+FVector(0,40,0);Data->Look.Yaw=0;TrailTick(.05f);
        Ok &= Tracks[0].Id==0 && Tracks[0].Pulse>0 && FMath::Abs(Tracks[0].Angle+90)<.01;
        UE_LOG(LogTemp,Display,TEXT("TRAIL detection, cover and bearing pass=%d"),int(Ok));
        FPlatformMisc::RequestExit(false);return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeBirth"))){
        int Frame=TestPhase++;
        if(!FParse::Param(FCommandLine::Get(),TEXT("SkipBirth")) && Frame%2==0 && !FScreenshotRequest::IsScreenshotRequested())
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Birth%03d.png"),Frame/2)),false,false);
        if(Frame==45 && FParse::Param(FCommandLine::Get(),TEXT("SkipBirth")))TickSeed(0,true);
        if(Frame==260){
            UE_LOG(LogTemp,Display,TEXT("BIRTH complete=%d clean=%d firstperson=%d clear=%d"),SeedTime<0,!SeedHeart && !SeedGround && SeedHidden.IsEmpty(),!Third && !Explorer->IsVisible(),!Overlap(Data->Feet));
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeTV"))){
        if(TestPhase==0){Open(15);LaunchTV(TEXT("scan"));TestPhase++;Elapsed=0;}
        else if(TestPhase==1 && (!TVBusy || Elapsed>40)){
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Television.png")),false,false);
            TestPhase++;Elapsed=0;
        }else if(TestPhase==2 && Elapsed>1)FPlatformMisc::RequestExit(false);
        return;
    }
    static int Samples=0,Intersections=0;
    if((Samples++%12)==0)
    {
        for(int I=0;I<Herd.Num();I++)if(Herd[I].Pos.Z>=0)
            for(const FBox& Part:Herd[I].Hull)
                if(Blocked(Part)||Touching(Part,I)>=0)Intersections++;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeTrays"))){
        if(Elapsed<(TestPhase?.17f:2.f))return;
        Elapsed=0;
        auto* PC=Cast<APlayerController>(GetController());
        const FKey Sequence[]={EKeys::Four,EKeys::Tab,EKeys::Zero,EKeys::F6,EKeys::Three,EKeys::Tab,EKeys::F6,EKeys::Four,EKeys::Tab,EKeys::F6,EKeys::Tab,EKeys::Tab,EKeys::F6,EKeys::Tab,EKeys::Tab,EKeys::Tab,EKeys::F6,EKeys::Four};
        const int Expected[]={0,0,1,1,101,1,2,162,2,0,10,101,162,2,0,1,2,162,42};
        int Step=TestPhase++;
        if(Step==16){Survival=true;Data->Made=0;Gear=Pick;}
        bool Ok=Menu*10+Tray()==Expected[Step] && (Step<1 || Data->Bar[Data->Slot]==Boards)
            && (Step!=3 || HeldBlock()==Spikes) && (Step<5 || Data->MachineSlot==2)
            && (Step<8 || Step>=16 || Gear==Blade) && (Step!=18 || Match()==WeaponPlan(Blade));
        UE_LOG(LogTemp,Display,TEXT("TRAYS step=%d menu=%d tray=%d pass=%d"),Step,Menu,Tray(),Ok);
        auto Send=[&](FKey Key,EInputEvent Ev){
            PC->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),Key,Ev,FPlatformTime::Cycles64()));
        };
        if(Step)Send(Sequence[Step-1],IE_Released);
        if(Step<int(UE_ARRAY_COUNT(Sequence)))Send(Sequence[Step],IE_Pressed);
        else FPlatformMisc::RequestExit(false);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValePad"))){
        if(Elapsed<(TestPhase? .35f:3.f) || FScreenshotRequest::IsScreenshotRequested())return;
        int N=TestPhase++;Elapsed=0;
        auto* PC=Cast<APlayerController>(GetController());
        auto Send=[&](FKey Key,EInputEvent Event){
            PC->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),Key,Event,FPlatformTime::Cycles64()));
        };
        auto Shot=[](const TCHAR* Title){FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString(Title))+TEXT(".png"),false,false);};
        auto A=EKeys::Gamepad_FaceButton_Right;
        if(N==0){Open(11);Send(A,IE_Pressed);}
        if(N==1){UE_LOG(LogTemp,Display,TEXT("PAD resume menu=%d active=%d"),Menu,PadActive);Send(A,IE_Released);Send(EKeys::Gamepad_FaceButton_Left,IE_Pressed);}
        if(N==2){Send(EKeys::Gamepad_FaceButton_Left,IE_Released);Send(EKeys::Gamepad_DPad_Left,IE_Pressed);return;}
        if(N==3){Send(EKeys::Gamepad_DPad_Left,IE_Released);UE_LOG(LogTemp,Display,TEXT("PAD machines=%d"),Menu);Shot(TEXT("PadMachines"));Send(EKeys::Gamepad_DPad_Down,IE_Pressed);}
        if(N==4){Send(EKeys::Gamepad_DPad_Down,IE_Released);Send(A,IE_Pressed);}
        if(N==5){Send(A,IE_Released);UE_LOG(LogTemp,Display,TEXT("PAD selected=%d menu=%d"),HeldBlock(),Menu);Open(0);Equipped=true;Gear=Blade;Send(EKeys::Gamepad_LeftTrigger,IE_Pressed);}
        if(N==6){UE_LOG(LogTemp,Display,TEXT("PAD shield=%d"),Blocking);Send(EKeys::Gamepad_LeftTrigger,IE_Released);Send(EKeys::Gamepad_Special_Left,IE_Pressed);}
        if(N==7){Shot(TEXT("PadGuide"));Send(EKeys::Gamepad_Special_Left,IE_Released);}
        if(N==8){
            Help=false;VisitTown(0);
            for(int J=0;J<4;J++){Data->Stages[J]=1;Data->Population[J]=6;Data->Trek[J]=11+J*3;Data->Tamed[J]=J+1;}
            Data->Season=640;Data->ShiftTime[0]=9.9f;Data->Supplies[0]=0;Monitor=true;
        }
        if(N==9){UE_LOG(LogTemp,Display,TEXT("PAD gathered=%d"),Data->Inputs[0]);Data->ShiftTime[0]=17.91f;Shot(TEXT("VillageMap"));}
        if(N==10){WatchTown=0;UE_LOG(LogTemp,Display,TEXT("PAD stock=%d"),Data->Supplies[0]);}
        if(N==11)Shot(TEXT("VillagePatrol"));
        if(N==12){
            Monitor=false;Data->Feet=FVector(Data->Towns[0])+FVector(-10,.5,.001);
            Data->Look=FRotator(-6,0,0);Equipped=false;
            auto Core=Data->Towns[0];SetCell(Core,EchoBox);SetCell(Core+FIntVector(0,1,0),EchoBox);
            SetCell(Core+FIntVector(0,-1,0),EchoBox);
            SetCell(Core+FIntVector(0,0,1),EchoBox);
            Data->Fuses.Add(Core,.01f);Data->Fuses.Add(Core+FIntVector(0,0,1),.01f);
            MachineTick(.12f);
            UE_LOG(LogTemp,Display,TEXT("PAD losses=%d pop=%d fuses=%d restore=%d"),Data->Departed,Data->Population[0],Data->Fuses.Num(),Data->Recover.Num());
        }
        if(N==13)Shot(TEXT("Shockwave"));
        if(N==14){
            for(int J=0;J<65;J++)MachineTick(.11f);
            TArray<uint8> Bytes;UGameplayStatics::SaveGameToMemory(Data,Bytes);
            auto* Back=Cast<UValeSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
            UE_LOG(LogTemp,Display,TEXT("PAD saved=%d pop=%d pending=%d active=%d"),Back?Back->Departed:-1,Back?Back->Population[0]:-1,Data->Recover.Num(),Residents[0].Active);
            Open(6);
        }
        if(N==15)Shot(TEXT("JobLedger"));
        if(N==16){
            Open(0);Data->Hour=18+47/60.f;Data->Flying=true;Data->Feet.Z=47;Quality(true);
            Data->Look=(-Sunlight->GetForwardVector()).Rotation();PadActive=false;
        }
        if(N==19)Shot(TEXT("SoftSun"));
        if(N==20){Data->Hour=12;Lighting();Data->Look=(-Sunlight->GetForwardVector()).Rotation();}
        if(N==23)Shot(TEXT("NoonSun"));
        if(N==24){
            Data->Made=0;Equipped=true;Gear=Volley;Data->Wear.Add(Volley,14);
            SwitchMode();SwitchMode();SwitchMode();
            UE_LOG(LogTemp,Display,TEXT("PAD carry=%d"),Survival && Equipped && Gear==Volley && !Locked(Blade) && !Locked(Volley) && Own(Shield) && Protection()>=55 && Data->Wear.FindRef(Volley)==14);
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeChatKeys")) && Elapsed>2){
        auto* PC=Cast<APlayerController>(GetController());
        if(!PC || !PC->PlayerInput){UE_LOG(LogTemp,Error,TEXT("CHATKEY missing player"));FPlatformMisc::RequestExit(false);return;}
        auto Send=[&](FKey Key,EInputEvent Event){
            PC->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),Key,Event,FPlatformTime::Cycles64()));
        };
        switch(TestPhase++){
        case 0:
            Neighbor=0;Open(7);
            Send(EKeys::Semicolon,IE_Pressed);break;
        case 1:
            Journal(PC);Send(EKeys::Semicolon,IE_Released);break;
        case 2:
            Send(EKeys::Apostrophe,IE_Pressed);break;
        case 3:
            Journal(PC);Send(EKeys::Apostrophe,IE_Released);break;
        case 4:
#if !UE_BUILD_SHIPPING
            UE_LOG(LogTemp,Display,TEXT("CHATKEY bound=%d camera=%d menu=%d text=%s"),
                PC->PlayerInput->GetExecBind(TEXT("ToggleDebugCamera")).Key.IsValid(),
                PC->GetViewTarget()==this && PC->IsLocalPlayerController(),Menu,*InputLine);
#endif
            FPlatformMisc::RequestExit(false);break;
        }
        return;
    }
    auto Shot=[](const TCHAR* Title){
        FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString(Title))+TEXT(".png"),false,false);
    };
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeScoutReport"))){
        if(Elapsed<(TestPhase?.45f:2.f) || FScreenshotRequest::IsScreenshotRequested())return;
        Elapsed=0;
        switch(TestPhase++){
        case 0:{
            Survival=true;Living[0]=Living[1]=true;Data->Favor[0]=Data->Favor[1]=0;
            Data->ScoutTown=-1;Data->Wood=4;Data->Supplies[0]=1;Neighbor=0;
            TrackScout(0);bool OK=Data->ScoutTown==-1;
            int Before=Data->Metal;
            Trade(0);OK &= Data->Wood==0 && Data->Metal==Before+1 && Data->ScoutTown==0;
            TrackScout(1);OK &= Data->ScoutTown==0;
            Data->Favor[1]=1;TrackScout(1);OK &= Data->ScoutTown==1;
            Living[1]=false;OK &= !CanScout(1);Living[1]=true;
            TrackScout(1);OK &= Data->ScoutTown==-1;
            TrackScout(0);
            TArray<uint8> Bytes;UGameplayStatics::SaveGameToMemory(Data,Bytes);
            auto* Back=Cast<UValeSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
            OK &= Back && Back->ScoutTown==0 && Back->Favor[0]==1;
            UE_LOG(LogTemp,Display,TEXT("SCOUT REPORT pass=%d"),int(OK));
            Data->Population[0]=6;Data->Stages[0]=1;Data->Tamed[0]=3;
            Realm(.1f);Open(6);break;
        }
        case 1:Shot(TEXT("ScoutLedger"));break;
        case 2:Open(0);break;
        case 3:Shot(TEXT("ScoutRoute"));break;
        case 4:Open(5);OptionsPage=true;Choice=10;break;
        case 5:Shot(TEXT("ScoutSettings"));break;
        default:FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeHunting"))){
        if(Elapsed<(TestPhase?.5f:2.f) || FScreenshotRequest::IsScreenshotRequested())return;
        Elapsed=0;
        switch(TestPhase++){
        case 0:{
            Open(15);Choice=0;TVNames={TEXT("Lantern Hall")};TVStatus=TEXT("Choose a screen for your world.");Data->Hour=10;
            if(Herd.Num()<85)Herd.SetNum(85);
            for(int I=0;I<Herd.Num();I++)Stow(I);
            Data->Feet=FVector(35,60,34);
            for(int X=33;X<=55;X++)for(int Y=53;Y<=73;Y++)for(int Z=33;Z<=39;Z++)Cells[Index(X,Y,Z)]=Z==33?Meadow:Air;
            bool OK=true;
            for(int Id:{0,53,54}){
                auto& A=Herd[Id];A=Critter();A.Kind=Id?19:0;A.Variant=200;A.Scale=1;A.KitTier=4;A.Health=A.MaxHealth();
                Species(A.Kind,200,Id);
                FVector P=Id==0?FVector(42.5,64.5,34):FVector(40.9,64.5+(Id-53)*2,34);
                OK &= Fit(Id,P,0,true);
            }
            auto& Sword=Herd[53];auto& Spear=Herd[54];auto& Fox=Herd[0];
            UE_LOG(LogTemp,Display,TEXT("HEAVY pass=%d"),int(OK && Spear.HeavyGrip && !Sword.HeavyGrip &&
                Spear.Absorb(100,Spear.Pos+FVector(2,0,0))>Sword.Absorb(100,Sword.Pos+FVector(2,0,0))));
            int Initial=Data->Tamed[0],Loot=Data->Shards;
            FVector Destination;
            Data->Season=0;
            for(int J=0;J<4;J++)Skirmish(53,.05f,Destination,true);
            OK &= Sword.ClashDraw>0 && Fox.Health==Fox.MaxHealth();
            Cells[Index(41,64,34)]=Brick;Cells[Index(41,64,35)]=Brick;
            for(int J=0;J<20;J++)Skirmish(53,.05f,Destination,true);
            OK &= Fox.Health==Fox.MaxHealth();
            Cells[Index(41,64,34)]=Air;Cells[Index(41,64,35)]=Air;
            int HuntHits=0;
            for(int J=0;J<400 && Fox.Pos.Z>=0;J++){
                int Before=Fox.Health;Sword.ClashWait-=.05f;
                Skirmish(53,.05f,Destination,true);
                if(Fox.Health<Before)HuntHits++;
                if(Fox.Health>0)OK &= Data->Tamed[0]==Initial;
            }
            UE_LOG(LogTemp,Display,TEXT("HUNT pass=%d hits=%d"),int(OK && HuntHits>1 && Fox.Pos.Z<0 && Data->Tamed[0]==Initial+1 && Data->Shards==Loot && Bursts.ContainsByPredicate([](const Scatter& Q){return Q.Centers.Num()==1152;})),HuntHits);
            break;
        }
        case 1:Shot(TEXT("ScreenDay"));break;
        case 2:Data->Hour=21;TVPaired=TEXT("Lantern Hall");TVNames.Reset();break;
        case 3:Shot(TEXT("ScreenNight"));break;
        case 4:TVEntering=true;TVBusy=true;TVPin=TEXT("0000");break;
        case 5:Shot(TEXT("ScreenCode"));break;
        case 6:TVEntering=TVBusy=false;Open(0);Survival=false;Equipped=true;Gear=Lance;Data->Look=FRotator(0,0,0);Data->Hour=11;Lighting();break;
        case 7:Shot(TEXT("SunSpear"));break;
        case 8:Gear=Hammer;break;
        case 9:Shot(TEXT("Maul"));break;
        default:FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeRebuild"))){
        if(Elapsed<2.f || TestPhase)return;
        TestPhase++;
        Open(5);
        auto& Plan=PlansByTown[0];
        Data->Population[0]=3;
        Data->Built[0]=Plan.Num();
        for(auto E:Plan)Cells[Index(E.Key.X,E.Key.Y,E.Key.Z)]=E.Value;
        auto Hole=Plan[0].Key,Other=Plan[1].Key,Reserved=Plan[2].Key;
        int Key=Index(Hole.X,Hole.Y,Hole.Z);
        Data->Rubble.Add(Key);SetCell(Hole,Air);SetCell(Other,Air);SetCell(Reserved,Marble);
        Data->Feet=FVector(Hole)+FVector(.5,.5,.01);
        RepairTime[0]=0;RepairTown(0,.1f);
        bool OK=!At(Hole) && At(Other)==Plan[1].Value;
        Data->Feet=FVector(32,56,34);
        RepairTown(0,.4f);OK &= !At(Hole);
        RepairTown(0,.6f);OK &= At(Hole)==Plan[0].Value && !Data->Rubble.Contains(Key) && !Data->Changes.Contains(Key) && At(Reserved)==Marble;
        Data->Population[0]=0;SetCell(Other,Air);RepairTown(0,2.f);
        UE_LOG(LogTemp,Display,TEXT("REPAIR pass=%d"),int(OK && !At(Other)));
        for(int I=0;I<Herd.Num();I++)Stow(I);
        for(int X=27;X<=59;X++)for(int Y=50;Y<=78;Y++)for(int Z=33;Z<40;Z++)
            Cells[Index(X,Y,Z)]=Z==33?Meadow:X==42 && Y>=59 && Y<=69 && Z<=36?Brick:Air;
        if(Herd.Num()<85)Herd.SetNum(85);
        for(int Id:{53,54}){
            auto& A=Herd[Id];A=Critter();A.Kind=19;A.Variant=200;A.Scale=1;A.KitTier=4;
            Species(19,200,Id);
            FVector P(38.5,64.5+(Id-53),34);
            OK=Fit(Id,P,0,true) && OK;
        }
        for(int J=0;J<300;J++){
            // Close the first two bypasses while the party is already en route.
            if(J==44)for(int Y:{58,70})for(int Z=34;Z<=36;Z++)Cells[Index(42,Y,Z)]=Brick;
            for(int Id:{53,54})PatrolStep(Id,FVector(48.5,64.5+Id-53,34),.12,.033f);
        }
        for(int Id:{53,54})UE_LOG(LogTemp,Display,TEXT("ROUTE id=%d pass=%d pos=%s"),Id,int(Herd[Id].Pos.X>48 && At({42,64,35})==Brick),*Herd[Id].Pos.ToString());
        FPlatformMisc::RequestExit(false);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeCoats"))){
        TakingPhoto=true;
        Held->SetVisibility(false,true);Forearm->SetVisibility(false,true);Guard->SetVisibility(false,true);
        if(Elapsed<(TestPhase?.55f:2.f) || FScreenshotRequest::IsScreenshotRequested())return;
        Elapsed=0;
        int Stage=TestPhase++;
        if(!Stage){
            Open(5);Data->Hour=10.5;Lighting();
            for(int I=0;I<44;I++){Stow(I);Herd[I].Wait=90;}
            for(int X=27;X<=59;X++)for(int Y=50;Y<=78;Y++)for(int Z=33;Z<49;Z++)Cells[Index(X,Y,Z)]=Z==33?Meadow:Air;
            for(int Y=3;Y<=4;Y++)for(int X=1;X<=3;X++)Rebuild(X+Origin/Chunk,Y+Origin/Chunk);
        }
        if(Stage>=44){FPlatformMisc::RequestExit(false);return;}
        int K=Stage/4==10?18:Stage/4;
        bool High=Stage%4>=2;
        if(Stage%2){Shot(*FString::Printf(TEXT("Coat%d%s"),K,High?TEXT("High"):TEXT("Base")));return;}
        Quality(High);
        auto& A=Herd[0];A.Kind=K;A.Variant=200;A.Scale=K>=4 && K<=8?1.8f:1.f;
        A.Pos=FVector(44,64,34);
        constexpr double Heights[]={.93,.98,.81,2.1,3.9,2.2,1.94,2.38,1.85,.78};
        double H=(K==18?3.2:Heights[K])*A.Scale;
        FVector Focus=A.Pos+FVector(K==0?-.08:0,0,H*.48);
        Data->Feet=Focus+FVector(-1,0,.22)*H*(K==7?2.7:2.35);
        Data->Look=(Focus-Data->Feet).Rotation();
        SetActorLocation(Data->Feet*100);
        Species(K,200,0);
        int Faces=0;
        for(int J=0;J<3;J++){
            auto* Part=Wildlife[J].Get();
            Part->SetWorldLocationAndRotation(A.Pos*100,FRotator(0,126,0));
            Part->SetVisibility(true);
            if(auto* Section=Part->GetProcMeshSection(0))Faces+=Section->ProcVertexBuffer.Num()/4;
        }
        UE_LOG(LogTemp,Display,TEXT("COAT kind=%d high=%d hull=%d faces=%d"),K,A.DetailedCoat,A.Parts.Num(),Faces);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeAwareness"))){
        if(Elapsed<(TestPhase?.4f:2.f) || FScreenshotRequest::IsScreenshotRequested())return;
        Elapsed=0;
        switch(TestPhase++){
        case 0:{
            Open(0);
            for(int I=0;I<44;I++){Stow(I);Herd[I].Wait=90;}
            Data->Feet=FVector(42.5,64.5,34.001);Data->Look=FRotator(-7,0,0);
            for(int X=27;X<=59;X++)for(int Y=50;Y<=78;Y++)for(int Z=33;Z<49;Z++)Cells[Index(X,Y,Z)]=Z==33?Meadow:Air;
            for(int Y=3;Y<=4;Y++)for(int X=1;X<=3;X++)Rebuild(X+Origin/Chunk,Y+Origin/Chunk);
            SetActorLocation(Data->Feet*100);Stream(true);
            FIntVector Q(45,64,33);
            SetCell(Q,Spikes);MachineTick(.2f);
            bool OK=NextTrapTick[0]>MachineClock && TrapRangeSq[0]<9;
            double NearSq=TrapRangeSq[0];
            SetCell({48,64,33},Snare);MachineTick(.2f);
            OK &= TrapRangeSq[0]==NearSq;
            BrokenTraps.Add(Q);MachineTick(.2f);
            OK &= TrapRangeSq[0]>NearSq && TrapRangeSq[0]<49;
            SetCell({48,64,34},Brick);MachineTick(.2f);OK &= TrapRangeSq[0]==81.;
            SetCell({46,62,34},LaserBlock);MachineTick(.2f);OK &= TrapRangeSq[0]==81.;
            SetCell({46,61,34},LiveLever);MachineTick(.2f);OK &= TrapRangeSq[0]<81.;
            UE_LOG(LogTemp,Display,TEXT("TRAP CHECK pass=%d"),int(OK));
            Data->Collection={2200};Data->Chosen=0;
            bool Sent=SendOut(2200,FVector(49.5,64.5,34));
            UE_LOG(LogTemp,Display,TEXT("PET spawn=%d mat=%d"),int(Sent),int(PetSight!=nullptr));
            break;
        }
        case 1:Shot(TEXT("PetClose"));break;
        case 2:{
            for(int I=0;I<180;I++)PartnerTick(.033f,false);
            FVector Gap=Herd[44].Pos-Data->Feet;
            UE_LOG(LogTemp,Display,TEXT("PET trail pass=%d delta=%s"),int(Partner==2200 && Gap.X<0 && FMath::Abs(Gap.Y)>1),*Gap.ToString());
            break;
        }
        case 3:Shot(TEXT("PetTrail"));break;
        case 4:Data->Look=(Herd[44].Pos-Data->Feet).Rotation();break;
        case 5:Shot(TEXT("PetTurn"));break;
        case 6:{
            if(Partner!=2200){UE_LOG(LogTemp,Error,TEXT("PET missing"));FPlatformMisc::RequestExit(false);break;}
            FVector Lane(40.5,71.5,34);
            if(!Fit(44,Lane,0,true)){UE_LOG(LogTemp,Error,TEXT("PET test lane blocked"));FPlatformMisc::RequestExit(false);break;}
            SetStance(Partner,Talents::Stay);
            const FVector Center=Herd[44].Pos;
            Data->Feet=Center-FVector(6,0,0);
            for(const auto& Part:Herd[44].Hull)if(Part.Min.Z<Center.Z+.25){Data->Feet.Y=Part.GetCenter().Y;break;}
            Data->Feet.Z+=.001;
            bool Crossed=false;
            for(int I=0;I<120;I++){
                Move(.02f,FVector(5,0,0),false);
                Crossed |= Touching(FBox(Data->Feet-FVector(.3,.3,0),Data->Feet+FVector(.3,.3,1.8)))==44;
            }
            bool Passed=Crossed && Data->Feet.X>Center.X+5 && Stance(Partner)==Talents::Stay;
            UE_LOG(LogTemp,Display,TEXT("PET walk through pass=%d crossed=%d delta=%s mode=%d"),int(Passed),int(Crossed),*(Data->Feet-Center).ToString(),Stance(Partner));
            Data->Hour=8.5f;
            auto* PC=Cast<APlayerController>(GetController());
            PC->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),EKeys::T,IE_Pressed,FPlatformTime::Cycles64()));
            break;
        }
        case 7:{
            auto* PC=Cast<APlayerController>(GetController());
            PC->InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),EKeys::T,IE_Released,FPlatformTime::Cycles64()));
            UE_LOG(LogTemp,Display,TEXT("PET cycle pass=%d mode=%d hour=%.2f pet=%d"),int(Stance(Partner)==Talents::Guardian && Data->Hour<9),Stance(Partner),Data->Hour,Partner);
            break;
        }
        case 8:Open(5);break;
        case 9:Shot(TEXT("PetPause"));break;
        case 10:{
            Open(0);Data->Feet=FVector(35.5,58.5,34.001);SetActorLocation(Data->Feet*100);
            for(int X=35;X<57;X++)for(int Y=66;Y<=76;Y++){
                for(int Z=30;Z<=33;Z++)Cells[Index(X,Y,Z)]=X>=40 && X<50?Water:Sand;
                Cells[Index(X,Y,34)]=X>=50?Meadow:Air;
            }
            for(int Id:{0,44}){
                Stow(Id);
                auto& A=Herd[Id];A.Kind=0;A.Scale=1.f;A.Variant=200;
                Species(0,200,Id);
                FVector Start(37.5,70.5,34);
                bool OK=Fit(Id,Start,0,true),SwamAcross=false;
                for(int J=0;J<150 && OK;J++){
                    OK=Advance(Id,A.Pos+FVector(.1,0,0),0);
                    if(A.Pos.X>43 && A.Pos.X<47)SwamAcross |= Submerged(A.Pos) && !Submerged(A.Bounds.Max);
                }
                bool Bank=A.Pos.X>52 && A.Pos.Z==35;
                for(int J=0;J<150 && OK;J++)OK=Advance(Id,A.Pos-FVector(.1,0,0),180);
                UE_LOG(LogTemp,Display,TEXT("SWIM id=%d pass=%d wet=%d bank=%d end=%s"),Id,int(OK && SwamAcross && Bank && A.Pos.Z==34),int(SwamAcross),int(Bank),*A.Pos.ToString());
                Stow(Id);
            }
            Partner=-1;
            // Force a full-size grazer to steer past a tree on a stepped bank.
            for(int X=27;X<=59;X++)for(int Y=50;Y<=78;Y++)for(int Z=33;Z<49;Z++)
                Cells[Index(X,Y,Z)]=Z==33 || (X>=46 && Z==34)?Meadow:X==42 && Y==65?Cedar:Air;
            for(int Id:{0,44}){
                auto& A=Herd[Id];A.Kind=4;A.Scale=2.12f;A.Variant=400;A.Detour=0;
                Species(4,400,Id);
                FVector Start(36.5,65.5,34),FarBank(53.5,65.5,35);
                bool OK=Fit(Id,Start,0,true);
                double Drift=0;
                for(int J=0;J<300 && OK && FVector::Dist2D(A.Pos,FarBank)>.25;J++){
                    FVector D=(FarBank-A.Pos).GetSafeNormal2D();
                    OK=SteerAnimal(Id,D,.1,FMath::FixedTurn(A.Turn,float(D.Rotation().Yaw),6.f),false);
                    Drift=FMath::Max(Drift,FMath::Abs(A.Pos.Y-Start.Y));
                }
                UE_LOG(LogTemp,Display,TEXT("GRAZER id=%d pass=%d drift=%.2f end=%s"),Id,int(OK && Drift>1 && FVector::Dist(A.Pos,FarBank)<.3 && At({42,65,36})==Cedar),Drift,*A.Pos.ToString());
                Stow(Id);
            }
            break;
        }
        default:FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeTeam"))){
        if(Elapsed<(TestPhase?.32f:2.f) || FScreenshotRequest::IsScreenshotRequested())return;
        Elapsed=0;
        static bool Passed=true;
        switch(TestPhase++){
        case 0:{
            Open(0);
            for(int I=0;I<44;I++){Stow(I);Herd[I].Wait=90;}
            Data->Feet=FVector(38.5,64.5,34.001);Data->Look=FRotator(-7,0,0);
            for(int X=30;X<=58;X++)for(int Y=50;Y<=78;Y++)for(int Z=33;Z<49;Z++)Cells[Index(X,Y,Z)]=Z==33?Meadow:Air;
            for(int Y=3;Y<=4;Y++)for(int X=1;X<=3;X++)Rebuild(X+Origin/Chunk,Y+Origin/Chunk);
            SetActorLocation(Data->Feet*100);Stream(true);
            Data->Collection={200};Data->Chosen=0;Data->Bond.Add(200,675);Data->TeamEnergy.Add(200,100);
            Passed=SendOut(200,FVector(43.5,64.5,34));
            if(!Survival)SwitchMode();
            SetStance(200,Talents::Support);
            Data->Training.Add(803,4);Health=30;AutoWait=0;PartnerTick(.02f,false);
            Passed &= Health>30 && Mastery(200,3)==1 && Remaining(200,3)>0;
            Requested=2;PartnerTick(.02f,false);
            Passed &= Remaining(200,2)>0 && Remaining(200,3)>0 && Remaining(200,1)==0;
            TArray<uint8> Bytes;UGameplayStatics::SaveGameToMemory(Data,Bytes);
            auto* Copy=Cast<UValeSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
            Passed &= Copy && Copy->Stances.FindRef(200)==Talents::Support && Copy->Training.FindRef(803)==5 && Copy->TeamEnergy.FindRef(200)==100;
            UE_LOG(LogTemp,Display,TEXT("TEAM setup pass=%d partner=%d"),int(Passed),Partner);
            CommandTick(true,Talents::Direction(1),true,.3f);break;}
        case 1:Shot(TEXT("TeamWheel"));break;
        case 2:{
            Passed &= CommandWheel && WheelSlot==1;
            CommandTick(false,{},true,.01f);
            auto& Rex=Herd[7];Rex.Kind=7;Rex.Variant=200;Rex.Scale=1.18f;Rex.Health=420;Rex.Alert=15;
            Species(7,200,7);FVector Spot(49,65.6,34);
            bool Ok=Fit(7,Spot,180,true);Rex.Goal=Data->Feet;Rex.Wait=50;
            for(int J=0;J<3;J++)Wildlife[21+J]->SetVisibility(Ok);
            Threat=7;PartnerTick(.01f,false);
            Passed &= Ok && Rex.Health<420 && Remaining(200,1)>0;
            UE_LOG(LogTemp,Display,TEXT("TEAM wheel pass=%d hp=%d"),int(Passed),Rex.Health);
            break;}
        case 3:Shot(TEXT("TeamHUD"));break;
        case 4:{
            SkillEnd.Remove(803);Health=23;
            CommandTick(true,{},false,.05f);CommandTick(false,{},false,.01f);
            Passed &= Requested==-2;
            PartnerTick(.01f,false);Passed &= Health>23;
            Threat=7;int Before=Herd[7].Health;
            CommandTick(true,Talents::Direction(4),true,.3f);CommandTick(false,{},true,.01f);
            PartnerTick(.01f,false);
            Passed &= Herd[7].Health<Before && Data->TeamEnergy.FindRef(200)==0 && FinaleTime>0;
            UE_LOG(LogTemp,Display,TEXT("TEAM ultimate pass=%d hit=%d"),int(Passed),Before-Herd[7].Health);
            break;}
        case 5:Shot(TEXT("TeamUltimate"));break;
        case 6:Open(9);break;
        case 7:Shot(TEXT("TeamRoster"));break;
        case 8:{
            Open(0);FinaleTick(10);
            for(int I=0;I<5;I++){
                CommandTick(true,Talents::Direction(I)*40,false,.25f);
                Passed &= WheelSlot==I;CancelCommands();
            }
            CommandTick(true,{},false,.25f);CommandTick(false,{},false,.01f);
            Passed &= Requested==-1;
            int Tested=0;
            for(int I=1;I<=10;I++){
                int Key=I==10?Talents::Crown:I*500+200;
                Stow(44);Partner=-1;
                Data->Collection.AddUnique(Key);
                if(!SendOut(Key,FVector(43.5,62.5,34)))continue;
                Data->TeamEnergy.Add(Key,100);Health=50;
                FVector TargetSpot(51,65.6,34);
                if(!Fit(7,TargetSpot,180,true))continue;
                Herd[7].Alert=10;Herd[7].Health=9999;Threat=7;
                if(!FinishMove(7))continue;
                if(I==5)Passed &= WallBlocks(Data->Feet,Herd[7].Pos);
                FinaleTick(.04f);FinaleTick(10);
                Tested++;
            }
            UE_LOG(LogTemp,Display,TEXT("TEAM additional ultimates=%d"),Tested);
            Passed &= Tested==10;
            Stow(44);Partner=-1;
            Data->Bond.Add(2200,1900);
            Passed &= SendOut(2200,FVector(43.5,62.5,34));
            break;}
        case 9:Shot(TEXT("TeamLongName"));break;
        case 10:{
            Passed &= Rank(2200)==20 && Celebration<=0;
            break;}
        default:
            UE_LOG(LogTemp,Display,TEXT("TEAM pass=%d"),int(Passed));
            FPlatformMisc::RequestExit(false);break;
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeRoster"))){
        if(Elapsed<(TestPhase?.27f:2.f) || FScreenshotRequest::IsScreenshotRequested())return;
        Elapsed=0;
        switch(TestPhase++){
        case 0:Open(9);break;
        case 1:Shot(TEXT("FirstFriend"));break;
        case 2:Data->Collection={21,1305,2300,3801,4001,3999,4630,707,200};Data->Chosen=8;
            Data->Bond.Add(200,675);Open(9);BookAction(BookHit(288,235));break;
        case 3:Shot(TEXT("CompanionBook"));break;
        case 4:Partner=200;Survival=true;PadActive=true;break;
        case 5:Shot(TEXT("CompanionActive"));break;
        case 6:PadActive=false;BookAction(BookHit(-302,251));break;
        case 7:Shot(TEXT("CompanionSwitch"));break;
        case 8:{
            bool Ok=Data->Lessons.FindRef(200)==1 && Data->Chosen==5 && BookHit(20,329)==22;
            BookAction(32);Ok &= Data->Chosen==8;
            BookAction(8);Ok &= BookPage==1 && Data->Chosen==3;
            BookAction(5);Ok &= FamilyFilter==0 && BookPage==0;
            BookAction(6);BookAction(1);Ok &= GuidePage && BookHit(0,329)<0;
            BookAction(1);BookAction(9);Ok &= Menu==0;
            Open(9);BookAction(31);Ok &= Menu==0 && CommandMove;CommandMove=false;
            Partner=-1;Open(9);BookAction(30);Ok &= Menu==0 && CubeMode==2;
            Open(9);BookAction(3);Ok &= Menu==0 && CubeMode==1;
            UE_LOG(LogTemp,Display,TEXT("ROSTER interactions pass=%d"),int(Ok));
            FPlatformMisc::RequestExit(false);break;
        }}
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeCountdown"))){
        if(Elapsed<3 || FScreenshotRequest::IsScreenshotRequested())return;
        int Frame=TestPhase++;
        if(!Frame){
            SiegeId=0;Fort=Data->Feet;Survival=true;WaveNo=0;
            RoundTime=10.4f;MessageTime=0;
        }
        if(Frame<=343)Shot(*FString::Printf(TEXT("Rush%03d"),Frame));
        else FPlatformMisc::RequestExit(false);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeSignals"))){
        if(Elapsed<3 || FScreenshotRequest::IsScreenshotRequested())return;
        int Frame=TestPhase++;
        if(Frame==0){
            SiegeId=0;Fort=Data->Feet;Survival=true;WaveNo=0;
            RoundTime=Trials[0].Build;MessageTime=0;
        }
        if(Frame==10)Shot(TEXT("BuildClock"));
        if(Frame==15)RoundTime=9.01f;
        if(Frame==25)Shot(TEXT("LastSeconds"));
        if(Frame==30)Open(14);
        if(Frame==40)Shot(TEXT("PausedClock"));
        if(Frame==50){
            UE_LOG(LogTemp,Display,TEXT("CLOCK paused=%d"),FMath::CeilToInt(RoundTime)==9);
            Open(0);RoundTime=0;
        }
        if(Frame==72)Shot(TEXT("WaveClock"));
        if(Frame==80){
            UE_LOG(LogTemp,Display,TEXT("CLOCK wave=%d reset=%d"),WaveNo,RoundTime>58 && RoundTime<=60);
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeJournal"))){
        if(!Test || !FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()).Contains(TEXT("/MilesAxlePreview/Saved/"))){
            FPlatformMisc::RequestExit(false);return;
        }
        if(Elapsed<(TestPhase?.6f:3.f) || FScreenshotRequest::IsScreenshotRequested())return;
        auto* PC=Cast<APlayerController>(GetController());
        int N=TestPhase++;Elapsed=0;
        if(N==0){
            Open(0);
            do SaveId=FMath::RandRange(1,99999999);while(UGameplayStatics::DoesSaveGameExist(SlotName(),0));
            WorldSeed=SaveId;
            Data->WorldTitle=TEXT("Pine Valley");
            Test=false;Open(5);Test=true;
        }else if(N==1){
            Test=false;
            Save();Save();Open(3);
            auto Key=[&](FKey K){PadPress={K};BrowseWorlds(PC);PadPress.Reset();};
            Key(EKeys::D);
            if(Library.IsValidIndex(Choice) && Library[Choice].Id<0 && SaveIssue==TEXT("Independent copy saved")){
                int CloneId=Library[Choice].Id;
                Key(EKeys::R);EditName=TEXT("Gold Harbor");Key(EKeys::Enter);
                auto* Record=Cast<UValeSave>(UGameplayStatics::LoadGameFromSlot(SaveKey(CloneId),0));
                Key(EKeys::Delete);bool Confirm=LibraryAction==2;Key(EKeys::Enter);
                UE_LOG(LogTemp,Display,TEXT("JOURNAL photo=%d backup=%d copy=%d renamed=%d confirm=%d archived=%d original=%d"),
                    Data->Postcard.Num(),SessionBackup,Record && Record->OriginalSeed==WorldSeed,Record && Record->WorldTitle==TEXT("Gold Harbor"),
                    Confirm,!UGameplayStatics::DoesSaveGameExist(SaveKey(CloneId),0),Data->WorldTitle==TEXT("Pine Valley"));
            }
            Test=true;
        }else if(N==2)Shot(TEXT("LanternSaves"));
        else FPlatformMisc::RequestExit(false);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeLantern"))){
        if(Elapsed<(TestPhase?.38f:3.f) || FScreenshotRequest::IsScreenshotRequested())return;
        int N=TestPhase++;Elapsed=0;
        switch(N){
        case 0:FirstVisit=true;Open(11);break;
        case 1:Shot(TEXT("LanternStart"));break;
        case 2:Open(5);break;
        case 3:Shot(TEXT("LanternPause"));break;
        case 4:Open(10);Choice=2;break;
        case 5:Shot(TEXT("LanternParts"));break;
        case 6:Open(3);break;
        case 7:Shot(TEXT("LanternLibrary"));break;
        case 8:NewSeedPage=true;break;
        case 9:Shot(TEXT("LanternNew"));break;
        case 10:Open(0);SetTray(0);TrayTime=0;Data->Slot=3;MessageTime=0;break;
        case 11:Shot(TEXT("LanternHUD"));break;
        case 12:Open(5);OptionsPage=true;break;
        case 13:Shot(TEXT("LanternOptions"));break;
        case 14:Open(4);break;
        case 15:Shot(TEXT("LanternCraft"));break;
        case 16:Open(1);break;
        case 17:Shot(TEXT("LanternBlocks"));break;
        case 18:Open(12);break;
        case 19:Shot(TEXT("LanternTrials"));break;
        case 20:Open(16);Choice=3;break;
        case 21:Shot(TEXT("LanternWeapons"));break;
        case 22:Open(0);Select(Rotor);break;
        case 23:Shot(TEXT("LanternMotor"));break;
        case 24:Open(0);SetTray(2);Gear=Blade;break;
        case 25:Shot(TEXT("LanternBlade"));break;
        case 26:SetTray(0);Data->ShowSteps=true;Data->StepsDone=0;TrayTime=0;MessageTime=0;break;
        case 27:Shot(TEXT("LanternGuide"));break;
        case 28:{
            CompleteStep(1);CompleteStep(1);CompleteStep(2|4|8|16);bool OK=Data->StepsDone==31;
            CompleteStep(32);OK &= !Data->ShowSteps && Data->StepsDone==63;
            TArray<uint8> Bytes;
            UGameplayStatics::SaveGameToMemory(Data,Bytes);
            auto* RoundTrip=Cast<UValeSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
            OK &= RoundTrip && RoundTrip->StepsDone==63;
            Neighbor=0;Open(7);Data->Season=600;
#if MILES_SOURCE_EDITION
            Data->Treaties=0;InputLine=TEXT("make peace");Ask();
            OK &= (Data->Treaties&1)!=0 && !Answer.IsEmpty();
#endif
            UE_LOG(LogTemp,Display,TEXT("ALPHA checks=%d"),int(OK));
            break;
        }
        case 29:Shot(TEXT("LanternCouncil"));break;
        default:FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeSky"))){
        if(Elapsed<(TestPhase?.7f:3.f) || FScreenshotRequest::IsScreenshotRequested())return;
        int N=TestPhase++;Elapsed=0;
        if(Data->Vaults.Num()!=4){UE_LOG(LogTemp,Error,TEXT("SKY no vaults"));FPlatformMisc::RequestExit(false);return;}
        auto Gate=Data->Vaults[0];FIntVector Altar(Gate.X+7,Gate.Y,5);
        if(N==0){
            Survival=false;Enter(Gate);
            // The chamber first stows the previous guards, then spawns the new patrol.
            for(int Step=0;Step<12;Step++)Realm(.05f);
            Enter(Altar);bool Locked=Data->Relics==0;
            for(int I=45;I<53;I++){
                auto& Warden=Herd[I];if(!Warden.Hull.Num())continue;
                auto Point=Warden.Hull[0].GetCenter();
                FVector Contact;
                Strike(Point-FVector(.01,0,0),Point+FVector(.01,0,0),0,Contact,10);
            }
            UE_LOG(LogTemp,Display,TEXT("SKY tag_remaining=%d"),RemainingGuards(0));
            Survival=true;Enter(Altar);bool Strict=Data->Relics==0;
            Survival=false;Enter(Altar);Enter(Altar);StormTick(.01f);
            UE_LOG(LogTemp,Display,TEXT("SKY locked=%d strict=%d once=%d"),Locked,Strict,Data->Relics==1 && Data->Discoveries.Num()==1);
        }else if(N==1)Shot(TEXT("SkyPlayer"));
        else if(N==2){
            Enter({Gate.X-8,Gate.Y,4});
            for(int J=0;J<4;J++)for(int K=0;K<500;K++)Construction(J,.2f);
            Data->Population[1]=8;Data->Tamed[1]=15;Data->Trek[1]=130;Data->Quarry[1]=12;
            Realm(.1f);Proclamation=0;StormTick(.02f);VisitTown(1);
            Data->Feet.Z+=13;Data->Flying=true;
            Data->Look=FRotator(10,42,0);MessageTime=0;
        }else if(N==3)Shot(TEXT("SkyTown"));
        else if(N==4){
            int Crowns=0;for(int J=61;J<65;J++)if(Herd[J].Crowned && Herd[J].Pos.Z>=0)Crowns++;
            TArray<uint8> Bytes;UGameplayStatics::SaveGameToMemory(Data,Bytes);
            auto* Back=Cast<UValeSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
            UE_LOG(LogTemp,Display,TEXT("SKY town=%d crowns=%d peaceful=%d saved=%d"),CrownedTown(1),Crowns,NearbyParty<0,Back && Back->Discoveries.Num()==2 && Back->Changes.Num()==Data->Changes.Num() && Back->StormLeft>0);
            Open(6);
        }else if(N==5)Shot(TEXT("SkyLedger"));
        else if(N==6){
            Open(0);VisitTown(1);Data->Flying=false;Data->Look=FRotator(-6,0,0);
            Survival=true;Grace=0;Proclamation=0;Realm(.01f);
            UE_LOG(LogTemp,Display,TEXT("SKY warning=%d"),NearbyParty);
        }else if(N==7)Shot(TEXT("SkyRaid"));
        else if(N==8){
            Data->Favor[1]=1;FightTick(.01f);Realm(.01f);
            UE_LOG(LogTemp,Display,TEXT("SKY friendly=%d"),NearbyParty!=1);
            int Before=Data->Metal;
            for(auto Pair:Data->Changes)if(Pair.Value==Copper && Data->MovedNatural.Contains(Pair.Key)){
                int K=Pair.Key;Harvest({K%Size-Origin,K/Size%Size-Origin,K/(Size*Size)},Copper);break;
            }
            UE_LOG(LogTemp,Display,TEXT("SKY copper=%d"),Data->Metal>Before);
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeWire"))){
        if(Elapsed<(TestPhase?.45f:3.f) || FScreenshotRequest::IsScreenshotRequested())return;
        int N=TestPhase++;Elapsed=0;
        const FIntVector Start(43,60,34),Y(0,1,0),X(1,0,0),Z(0,0,1);
        const auto Fork=Start+Y*3,End=Start+Y*6,Branch=Fork+X*2+Z,Other=Fork-X;
        if(!N){
            for(int I=0;I<44;I++){Stow(I);Herd[I].Wait=90;}
            for(int A=35;A<=50;A++)for(int B=57;B<=70;B++)for(int H=33;H<=42;H++)Cells[Index(A,B,H)]=H==33?Clay:Air;
            Data->Feet=FVector(38.5,63.5,37.5);Data->Look=FRotator(-41,0,0);
            for(int A=2;A<=3;A++)for(int B=3;B<=4;B++)Rebuild(A+Origin/Chunk,B+Origin/Chunk);
            Change(Start,Lever);Change(End,Rotor);Change(End+Z,Boards);
            for(int I=1;I<=5;I++)Change(Start+Y*I,Wire);
            Change(Fork+X,Wire);Change(Fork+X*2,Wire);Change(Branch,Beacon);
            Change(Other,Wire);Operate(Other);Operate(Start);MachineTick(.11f);
            bool Split=Lit.Contains(Branch)&&Lit.Contains(End)&&!Lit.Contains(Other);
            Operate(Other);MachineTick(.11f);
            bool Joined=Lit.Contains(Other);
            Change(Other,Air);Change(Fork,Air);MachineTick(.11f);
            bool Cut=!Lit.Contains(Branch)&&!Lit.Contains(End);
            Change(Fork,Wire);MachineTick(.11f);
            bool Restored=Lit.Contains(Branch)&&Lit.Contains(End);
            Operate(Start);MachineTick(.11f);
            UE_LOG(LogTemp,Display,TEXT("WIRE branch_and_isolation=%d joined=%d cut=%d reconnect=%d off=%d"),Split,Joined,Cut,Restored,!Lit.Contains(End)&&!Lit.Contains(Branch));
        }else if(N==1)Shot(TEXT("WireOff"));
        else if(N==2)Operate(Start);
        else if(N==3)Shot(TEXT("WireOn"));
        else FPlatformMisc::RequestExit(false);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeAxle"))){
        if(Elapsed<(TestPhase?.001f:3.f) || FScreenshotRequest::IsScreenshotRequested())return;
        int N=TestPhase++;Elapsed=0;
        const FIntVector Hub(44,64,FParse::Param(FCommandLine::Get(),TEXT("ValeThorns"))?38:37);
        if(!N){
            for(int I=0;I<44;I++){Stow(I);Herd[I].Wait=90;}
            for(int X=35;X<=50;X++)for(int Y=59;Y<=69;Y++)for(int Z=33;Z<=42;Z++)Cells[Index(X,Y,Z)]=Z==33?Clay:Air;
            Data->Feet=FVector(39.5,61.6,35.001);Data->Look=FRotator(-3,30,0);
            for(int Y=3;Y<=4;Y++)for(int X=2;X<=3;X++)Rebuild(X+Origin/Chunk,Y+Origin/Chunk);
            SetCell(Hub,Rotor);
            for(int J=0;J<6;J++){
                auto Axis=MachineAxes[J],Q=Hub+Axis,Power=Hub-Axis;
                auto Side=Q+MachineAxes[Axis.Z?1:0];
                SetCell(Q,Boards);SetCell(Power,LiveLever);CircuitTime=0;MachineTick(.01f);
                Operate(Hub);MachineTick(.4f);
                auto* Wheel=Rotors.FindRef(Q).Get();
                bool Ok=Wheel && Wheel->GetComponentLocation().Equals((FVector(Q)+FVector(.5))*100,.01)
                    && Wheel->GetComponentQuat().Equals(FQuat(FVector(Axis),PI/4),.001)
                    && Data->Machines.FindRef(Hub)==J;
                TArray<uint8> Bytes;
                UGameplayStatics::SaveGameToMemory(Data,Bytes);
                auto* Back=Cast<UValeSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
                bool Saved=Back && Back->Machines.FindRef(Hub)==J;
                SetCell(Side,Practice);MachineTick(.12f);bool Jam=!InFlight(Q);
                SetCell(Side,Air);MachineTick(.12f);bool Restart=InFlight(Q);
                Operate(Power);MachineTick(.12f);MachineTick(.02f);
                bool Stopped=!InFlight(Q) && At(Q)==Boards;
                UE_LOG(LogTemp,Display,TEXT("AXLE face=%d rotation=%d save=%d jam=%d restart=%d stop=%d"),J,Ok,Saved,Jam,Restart,Stopped);
                SetCell(Q,Air);SetCell(Power,Air);Operate(Hub);
            }
            // The arm crosses the chunk boundary at Y=64. A separate target in
            // its path must block the entire rotor, without becoming an attachment.
            for(int J=0;J<6;J++){
                auto Axis=MachineAxes[J],Q=Hub+Axis,Power=Hub-Axis;
                auto Arm=Axis.Z?MachineAxes[4]:MachineAxes[0];
                auto Tip=Q+Arm*2,Wall=Q-Arm;
                SetCell(Q,Boards);SetCell(Q+Arm,Cedar);SetCell(Tip,Gold);SetCell(Tip+Axis,Brick);
                SetCell(Power,LiveLever);CircuitTime=0;MachineTick(.01f);MachineTick(.4f);
                auto* Wheel=Rotors.FindRef(Q).Get();
                bool Joined=Wheel && RotorOwners.Num()==4 && InFlight(Tip+Axis) && !InFlight(Power);
                bool Spun=Joined && Wheel->GetComponentQuat().Equals(FQuat(FVector(Axis),PI/4),.001);
                SetCell(Wall,Practice);MachineTick(.12f);bool Jam=!Rotors.Num() && !RotorSpace.Num();
                SetCell(Wall,Air);MachineTick(.12f);bool Restart=RotorOwners.Num()==4;
                Operate(Power);MachineTick(.12f);MachineTick(.02f);
                bool Park=!RotorSpace.Num()&&!Rotors.Num()&&At(Tip)==Gold&&At(Tip+Axis)==Brick;
                UE_LOG(LogTemp,Display,TEXT("GROUP face=%d joined=%d spin=%d jam=%d restart=%d park=%d"),J,Joined,Spun,Jam,Restart,Park);
                for(auto Cell:{Q,Q+Arm,Tip,Tip+Axis,Power})SetCell(Cell,Air);
                Operate(Hub);
            }
            for(int J=0;J<6;J++){
                auto Axis=MachineAxes[J],Q=Hub+Axis,Power=Hub-Axis;
                auto Support=Q-MachineAxes[Axis.Z?1:0];
                SetCell(Q,Spikes);SetCell(Support,Slate);SetCell(Power,LiveLever);
                CircuitTime=0;MachineTick(.01f);MachineTick(.4f);
                auto* Head=Rotors.FindRef(Q).Get();
                bool Spun=Head && Head->GetComponentQuat().Equals(FQuat(FVector(Axis),PI/4),.001);
                bool Fixed=!InFlight(Support) && RotorOwners.Num()==1;
                Operate(Power);MachineTick(.12f);MachineTick(.02f);
                bool Park=!RotorSpace.Num()&&!Rotors.Num()&&At(Q)==Spikes;
                UE_LOG(LogTemp,Display,TEXT("SPIKES face=%d spin=%d fixed=%d park=%d"),J,Spun,Fixed,Park);
                for(auto Cell:{Q,Support,Power})SetCell(Cell,Air);
                Operate(Hub);
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("ValeThorns"))){
                Data->Feet=FVector(35.5,60.5,36.65);Data->Look=FRotator(0,26,0);
                for(int J=0;J<3;J++)Operate(Hub);
                auto Q=Hub+MachineAxes[3],Power=Hub+MachineAxes[1];
                Change(Q,Gold);
                for(auto Dir:{MachineAxes[0],MachineAxes[2],MachineAxes[4],MachineAxes[5]}){
                    Change(Q+Dir,Boards);Change(Q+Dir*2,Ocean);Change(Q+Dir*3,Spikes);
                }
                Change(Power,LiveLever);CircuitTime=0;MachineTick(.01f);
                bool Mounted=Assemblies.Contains(Q)&&Assemblies[Q].Tips.Num()==4;
                auto& A=Herd[38];A.Kind=10;A.Health=500;
                A.Pos=FVector(Q)+FVector(.5)+FQuat(FVector(-1,0,0),PI/4).RotateVector(FVector(0,3.2,0));
                A.Bounds=FBox(A.Pos-FVector(.14),A.Pos+FVector(.14));A.Hull={A.Bounds};
                bool Accessible=!Blocked(A.Bounds);
                MachineTick(.04f);bool Miss=A.Health==500;
                MachineTick(.72f);bool Hit=A.Health==470;
                Stow(38);Operate(Power);MachineTick(.12f);MachineTick(.02f);
                bool Park=ArmedSpace.IsEmpty()&&Rotors.IsEmpty();
                UE_LOG(LogTemp,Display,TEXT("THORNS mounted=%d accessible=%d miss=%d swept_hit=%d park=%d"),Mounted,Accessible,Miss,Hit,Park);
                Operate(Power);CircuitTime=0;MessageTime=0;return;
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("ValeSpindle"))){
                Data->Feet=FVector(39.5,61.5,35.9);Data->Look=FRotator(-1,35,0);
                for(int J=0;J<3;J++)Operate(Hub);
                Change(Hub+MachineAxes[1],LiveLever);
                Change(Hub+MachineAxes[3],Spikes);
                for(int Z=34;Z<37;Z++)Change({43,64,Z},Slate);
                CircuitTime=0;MessageTime=0;return;
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("ValeBlades"))){
                Data->Feet=FVector(36.5,60.5,35.65);Data->Look=FRotator(0,28,0);
                const FIntVector HighHub(44,64,37),Center=HighHub+MachineAxes[3];
                Change(Hub,Air);Change(HighHub,Rotor);
                for(int J=0;J<3;J++)Operate(HighHub);
                for(int Z=34;Z<37;Z++)Change({44,64,Z},Z==36?LiveLever:Brick);
                Change(Center,Gold);
                for(auto Dir:{MachineAxes[0],MachineAxes[2],MachineAxes[4],MachineAxes[5]}){
                    Change(Center+Dir,Boards);
                    Change(Center+Dir*2,Dir.Z?Coral:Ocean);
                }
                CircuitTime=0;MessageTime=0;return;
            }
            for(int J=0;J<3;J++)Operate(Hub);
            Change(Hub-FIntVector(0,0,2),Brick);
            Change(Hub-FIntVector(0,0,1),LiveLever);
            Change(Hub+MachineAxes[3],Boards);RefreshColumn(Hub);
            CircuitTime=0;MessageTime=0;
        }else if(N<=99){
            if(N>3)FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString::Printf(TEXT("%s%03d.png"),FParse::Param(FCommandLine::Get(),TEXT("ValeThorns"))?TEXT("Thorns"):FParse::Param(FCommandLine::Get(),TEXT("ValeSpindle"))?TEXT("Spindle"):FParse::Param(FCommandLine::Get(),TEXT("ValeBlades"))?TEXT("Blades"):TEXT("Wheel"),N-4)),false,false);
        }else if(N==100 && FParse::Param(FCommandLine::Get(),TEXT("ValeThorns")))Open(10);
        else if(N==101)Shot(TEXT("ThornMenu"));
        else FPlatformMisc::RequestExit(false);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeSpin"))){
        if(Elapsed<(TestPhase? .65f:3.f) || FScreenshotRequest::IsScreenshotRequested())return;
        int N=TestPhase++;Elapsed=0;
        if(!N){
            for(int I=0;I<44;I++){Stow(I);Herd[I].Wait=90;}
            for(int X=35;X<=50;X++)for(int Y=59;Y<=69;Y++)for(int Z=33;Z<=42;Z++)Cells[Index(X,Y,Z)]=Z==33?Clay:Air;
            Data->Feet=FVector(39.8,64.5,34.001);Data->Look=FRotator(-5,0,0);
            for(int Y=3;Y<=4;Y++)for(int X=2;X<=3;X++)Rebuild(X+Origin/Chunk,Y+Origin/Chunk);
            Change({44,63,34},Rotor);Change({44,63,35},Boards);Change({44,62,34},LiveLever);
            Change({44,66,34},Ram);Change({44,67,34},LiveLever);
            CircuitTime=0;MachineClock=0;
        }else if(N<=6){
            auto* Wheel=Rotors.FindRef({44,63,35}).Get();
            if(Wheel)UE_LOG(LogTemp,Display,TEXT("SPIN yaw=%.2f z=%.2f piston=%d"),Wheel->GetComponentRotation().Yaw,Wheel->GetComponentLocation().Z,At({44,66,35})==Shaft);
            FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Spin%d.png"),N)),false,false);
            if(N==3)Operate({44,67,34});
        }else FPlatformMisc::RequestExit(false);
        return;
    }
    const bool CaptureHalo=FParse::Param(FCommandLine::Get(),TEXT("ValeHalo"));
    if(CaptureHalo && TestPhase>0){
        if(FScreenshotRequest::IsScreenshotRequested())return;
        if(TestPhase<=125)Shot(*FString::Printf(TEXT("Rank%03d"),TestPhase++-1));
        else FPlatformMisc::RequestExit(false);
        return;
    }
    if(Elapsed<(TestPhase==0?4.5f:1.4f) || FScreenshotRequest::IsScreenshotRequested())return;
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeSiege"))){
        int N=TestPhase++;
        Elapsed=0;
        if(SiegeId>=0){
            if(N==0){UE_LOG(LogTemp,Display,TEXT("SIEGE travel id=%d remaining=%.1f survival=%d"),SiegeId,RoundTime,Survival);RoundTime=55;Open(14);}
            if(N==1){UE_LOG(LogTemp,Display,TEXT("SIEGE paused=%.2f"),RoundTime);Open(0);RoundTime=0;}
            if(N==2){Grace=30;Shot(TEXT("FirstWave"));}
            if(N==3){
                int Found=0;for(int I=38;I<44;I++)Found+=Herd[I].Pos.Z>=0;
                UE_LOG(LogTemp,Display,TEXT("SIEGE attackers=%d wave=%d"),Found,WaveNo);
                for(int I=0;I<Trials[SiegeId].Waves;I++)SiegeTick(61);
            }
            if(N==4){Shot(TEXT("FortWon"));UE_LOG(LogTemp,Display,TEXT("SIEGE victory=%d"),Won);}
            if(N==5){Open(0);Data->Feet.X+=35;SiegeTick(.1f);UE_LOG(LogTemp,Display,TEXT("SIEGE lost=%d"),!Won && Menu==13);FPlatformMisc::RequestExit(false);}
            return;
        }
        if(N==0){
            Data->Feet=FVector(-127.2043,293.701,15.9999);Data->Look=FRotator(19.16,-95.086,0);
            SetActorLocation(Data->Feet*100);Equipped=true;Gear=Bow;Data->Hour=13.75;
        }
        if(N==1){
            for(USceneComponent* Layer:GetRootComponent()->GetAttachChildren())if(Layer->ComponentHasTag(TEXT("Skyline")))
                Layer->SetWorldLocation(Layer->GetComponentLocation()+Data->Feet*100);
            Shot(TEXT("OldRidge"));
        }
        if(N==2){
            for(USceneComponent* Layer:GetRootComponent()->GetAttachChildren())if(Layer->ComponentHasTag(TEXT("Skyline"))){
                FVector V=Layer->GetComponentLocation();V.Z-=Data->Feet.Z*100;Layer->SetWorldLocation(V);
            }
        }
        if(N==3)Shot(TEXT("ClearRidge"));
        if(N==4)Open(11);
        if(N==5)Shot(TEXT("TitleScreen"));
        if(N==6)Open(12);
        if(N==7)Shot(TEXT("Challenges"));
        if(N==8)Open(10);
        if(N==9)Shot(TEXT("WorkshopTraps"));
        if(N==10){
            Open(0);Equipped=false;
            for(int I=0;I<44;I++){Stow(I);Herd[I].Wait=90;}
            for(int X=35;X<=54;X++)for(int Y=59;Y<=73;Y++)for(int Z=33;Z<=42;Z++)Cells[Index(X,Y,Z)]=Z==33?Clay:Air;
            Data->Feet=FVector(40,64.5,34.001);SetActorLocation(Data->Feet*100);Data->Look=FRotator(-7,0,0);
            FIntVector P(45,61,34);
            SetCell(P,LaserBlock);Operate(P);SetCell({45,60,34},LiveLever);SetCell({45,68,34},Granite);
            SetCell({44,63,33},Spikes);SetCell({44,65,33},Snare);MachineTick(.2f);
            auto& A=Herd[38];A.Health=500;A.Kind=10;A.Pos=FVector(45.5,64.5,34);A.Bounds=FBox(A.Pos-FVector(.2),A.Pos+FVector(.8));A.Hull={A.Bounds};
            Mesh M;FIntVector Dir(0,1,0);
            Defense(M,P,LaserBlock,Dir,false,.1f);int Off=A.Health;
            Defense(M,P,LaserBlock,Dir,true,.1f);int Hit=A.Health;
            SetCell({45,62,34},Brick);Defense(M,P,LaserBlock,Dir,true,.1f);int Wall=A.Health;SetCell({45,62,34},Air);
            Defense(M,{45,64,33},Spikes,Dir,false,.1f);Defense(M,{45,64,33},Snare,Dir,false,.1f);
            UE_LOG(LogTemp,Display,TEXT("SIEGE off=%d hit=%d wall=%d spikes=%d caught=%d"),Off,Hit,Wall,A.Health,CaughtUntil.Contains(38));Stow(38);
        }
        if(N==11)Shot(TEXT("LaserLine"));
        if(N==12)StartRun(0);
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeLift"))){
        int N=TestPhase++;
        FIntVector Motor(44,64,34),Toggle(44,63,34),Load(44,64,35);
        if(N==0){
            for(int I=0;I<44;I++){Stow(I);Herd[I].Wait=90;}
            for(int X=35;X<=50;X++)for(int Y=59;Y<=68;Y++)for(int Z=33;Z<=42;Z++)Cells[Index(X,Y,Z)]=Z==33?Clay:Air;
            Data->Feet=FVector(44.5,64.5,36.001);Data->Flying=false;Speed=FVector::ZeroVector;
            SetCell(Motor,Rotor);SetCell(Toggle,Lever);SetCell(Load,Boards);
            Operate(Toggle);MachineClock=0;
            Data->Feet.X+=.3;
            for(int I=0;I<48;I++)MachineTick(1.f/60);
            auto* Wheel=Rotors.FindRef(Load).Get();
            bool Turning=Wheel && FMath::IsNearlyEqual(Wheel->GetComponentRotation().Yaw,88.125,0.1)
                && Wheel->GetComponentLocation().Equals(FVector(4450,6450,3550),.01);
            bool Rider=FMath::Abs(Data->Feet.Z-36.001)<.001 && Data->Feet.Y>64.79;
            Operate(Toggle);
            for(int I=0;I<10;I++)MachineTick(1.f/60);
            bool Park=!InFlight(Load) && At(Load)==Boards;
            auto Side=Load+FIntVector(1,0,0);
            SetCell(Side,Practice);Operate(Toggle);MachineTick(.11f);
            bool Jam=!InFlight(Load);
            SetCell(Side,Air);MachineTick(.11f);
            bool Restart=InFlight(Load) && !InFlight(Load+FIntVector(0,0,1));
            UE_LOG(LogTemp,Display,TEXT("ROTOR centered_turn=%d rider=%d park=%d side_blocked=%d restart=%d"),Turning,Rider,Park,Jam,Restart);
            Data->Feet=FVector(39.7,65,34.001);Data->Look=FRotator(0,-14,0);
            MessageTime=0;
            Data->Made=0;Data->Wear.Add(Blade,999);
            int Available=0;for(int J=0;J<GearCount;J++)Available+=!Locked(J);
            bool Full=Spend(Blade,1) && Data->Wear.FindRef(Blade)==999 && Own(Shield);
            SwitchMode();bool Restricted=Locked(Blade)&&!Own(Shield);SwitchMode();
            UE_LOG(LogTemp,Display,TEXT("LIFT slots=%d full=%d restricted=%d"),Available,Full,Restricted);
            Equipped=true;Gear=Blade;MessageTime=0;
        }
        if(N==1)Shot(TEXT("PoweredRotor"));
        if(N==2){
            Equipped=false;Enter(Data->Vaults[0]);Health=100;Grace=0;
        }
        if(N==3){
            Herd[45].Goal=Herd[45].Pos;
            Shot(TEXT("CryptPatrol"));
        }
        if(N==4){
            int Total=0;
            for(int J=45;J<53;J++)Total+=Herd[J].Pos.Z>=0;
            auto Gate=Data->Vaults[0];
            Enter(FIntVector(Gate.X+7,Gate.Y,5));
            UE_LOG(LogTemp,Display,TEXT("LIFT guards=%d distance=%.2f explore=%.1f relics=%d"),Total,FVector::Dist(Herd[45].Goal,Herd[45].Pos),Health,Data->Relics);
            SwitchMode();Grace=0;
        }
        if(N==5){
            UE_LOG(LogTemp,Display,TEXT("LIFT threat=%d survival=%.1f"),Threat,Health);
        }
        if(N==6){
            UE_LOG(LogTemp,Display,TEXT("LIFT combat=%.1f"),Health);
            FPlatformMisc::RequestExit(false);
        }
        Elapsed=0;return;
    }
    if(CaptureHalo || FParse::Param(FCommandLine::Get(),TEXT("ValeField"))){
        int Phase=TestPhase++;
        FIntVector Base(46,62,34),Up(0,0,1),Y(0,1,0);
        if(Phase==0){
            for(int I=0;I<44;I++){Stow(I);Herd[I].Wait=150;}
            for(int X=30;X<=57;X++)for(int K=53;K<=75;K++)for(int Z=33;Z<48;Z++)Cells[Index(X,K,Z)]=Z==33?Meadow:Air;
            Data->Feet=FVector(38.5,64.5,34.001);Data->Look=FRotator(4,0,0);
            for(int J=3;J<=4;J++)for(int I=1;I<=3;I++)Rebuild(I+Origin/Chunk,J+Origin/Chunk);
            Data->Collection={200};Data->Bond.Add(200,99.8f);
            bool Ok=SendOut(200,FVector(44,64.5,34));
            Data->Look=FRotator(CaptureHalo?-12:-6,0,0);
            UE_LOG(LogTemp,Display,TEXT("FIELD summon=%d vaults=%d"),Ok,Data->Vaults.Num());
        }
        if(Phase==1)Shot(TEXT("CompanionRise"));
        if(Phase==2){
            int RankNow=Rank(200);
            Data->Lessons.Add(200,3);Health=26;PartnerTick(.01f,true);
            UE_LOG(LogTemp,Display,TEXT("FIELD level=%d heal=%.1f xp=%.1f"),RankNow,Health,Data->Bond.FindRef(200));
            Open(9);
        }
        if(Phase==3)Shot(TEXT("BondBook"));
        if(Phase==4){Open(10);}
        if(Phase==5)Shot(TEXT("PowerBook"));
        if(Phase==6){
            Open(0);Stow(44);Partner=-1;
            SetCell(Base,Lever);SetCell(Base+Y,Wire);SetCell(Base+Y*2,Wire);
            SetCell(Base+Y*3,Ram);SetCell(Base+Y*3+Up,Brick);SetCell(Base+Y*4,Beacon);
            SetCell(Base+Y*2+Up,Wire);SetCell(Base+Y*3+FIntVector(1,0,0),Wire);
            Operate(Base);MachineTick(.11f);
            UE_LOG(LogTemp,Display,TEXT("FIELD pushed=%d head=%d"),At(Base+Y*3+Up*2)==Brick,At(Base+Y*3+Up)==Shaft);
            Operate(Base);MachineTick(.11f);
            UE_LOG(LogTemp,Display,TEXT("FIELD retract=%d"),At(Base+Y*3+Up)==Air);
            SetCell(Base+Y*2,Rotor);SetCell(Base+Y+Up,Beacon);
            Operate(Base);Data->Look=FRotator(-5,0,0);
            Data->Feet.X=40.5;
        }
        if(Phase==7)Shot(TEXT("PowerWorks"));
        if(Phase==8){
            FIntVector Center(51,64,34);
            SetCell(Center,EchoBox);SetCell(Center+Y,Brick);SetCell(Center-Y,Boards);
            Operate(Center);
            for(int I=0;I<31;I++)MachineTick(.11f);
            bool Crater=At(Center+Y)==Air && At(Center)==Air;
            SetCell(Center-Y,Gold);
            TArray<uint8> Bytes;UGameplayStatics::SaveGameToMemory(Data,Bytes);
            auto* Loaded=Cast<UValeSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
            for(int I=0;I<65;I++)MachineTick(.11f);
            UE_LOG(LogTemp,Display,TEXT("FIELD crater=%d restored=%d preserved=%d save=%d"),Crater,At(Center+Y)==Brick,At(Center-Y)==Gold,Loaded && Loaded->Recover.Num()>0 && Loaded->Bond.FindRef(200)>110);
            Data->Feet=FVector(47.5,64.5,34.001);Health=100;Survival=true;Grace=0;
            FVector VictimSite(52.5,64.5,34);
            bool Placed=Fit(1,VictimSite,180,true);
            Herd[1].Health=145;SetCell(Center,EchoBox);Blast(Center,true);
            for(int J=0;J<65;J++)MachineTick(.11f);
            bool Lasting=Placed && Herd[1].Pos.Z<0 && Health<100 && At(Center+Y)==Brick;
            SetCell(Center,ChargeBox);Blast(Center,false);
            for(int J=0;J<65;J++)MachineTick(.11f);
            UE_LOG(LogTemp,Display,TEXT("FIELD lasting=%d permanent=%d"),Lasting,At(Center+Y)==Air);
            Survival=false;Health=100;
            if(Data->Vaults.Num()!=4){FPlatformMisc::RequestExit(false);return;}
            Enter(Data->Vaults[0]);
        }
        if(Phase==9)Shot(TEXT("QuietCrypt"));
        if(Phase==10){
            auto Gate=Data->Vaults[0];
            FIntVector Altar(Gate.X+7,Gate.Y,5);
            int Guards=0;
            for(int J=45;J<53;J++)if(Herd[J].Pos.Z>=0)Guards++;
            Enter(Altar);bool LockedPrize=!Data->Relics;TaggedGuardians=255;
            Enter(Altar);Enter(Altar);
            UE_LOG(LogTemp,Display,TEXT("FIELD guards=%d locked=%d prizes=%d"),Guards,LockedPrize,Data->Relics);
            Enter({Gate.X-8,Gate.Y,4});
            for(int J=0;J<4;J++)for(int N=0;N<500;N++)Construction(J,.2f);
            VisitTown(0);Data->Population[0]=3;Data->Growth[0]=74.99f;
            Data->Population[1]=8;Data->Tamed[1]=15;Data->Trek[1]=130;Data->Quarry[1]=12;
            Realm(.1f);
        }
        if(Phase==11){
            UE_LOG(LogTemp,Display,TEXT("FIELD population=%d claimed=%d power=%d hunter=%d peaceful=%d"),Data->Population[0],Data->Owners[1],Might(1),Herd[53].Pos.Z>=0,Threat<0);
            Open(6);
        }
        if(Phase==12)Shot(TEXT("VillageLedger"));
        if(Phase==13){
            Open(0);SwitchMode();Grace=0;
            Data->Feet=FVector(Data->Towns[0])+FVector(-8.5,.5,.001);
            Herd[53].Alert=6;Threat=-1;Realm(.01f);
            bool Hostile=Threat>=53;
            Threat=-1;Data->Favor[0]=1;Realm(.01f);
            UE_LOG(LogTemp,Display,TEXT("FIELD hostile=%d friendly=%d"),Hostile,Threat<0);
            SwitchMode();VisitTown(1);
            Data->Look=FRotator(22,41,0);MessageTime=0;
        }
        if(Phase==14)Shot(TEXT("TidePrize"));
        if(Phase==15){
            Survival=true;Data->Hour=22;
            for(int I=1;I<4;I++){
                Enter(Data->Vaults[I]);
                Realm(.5f);
                int CountAlive=0;
                for(int N=45;N<53;N++)CountAlive+=Herd[N].Pos.Z>=0;
                auto Gate=Data->Vaults[I];
                FIntVector Prize(Gate.X+7,Gate.Y,5);
                int StrengthBefore=Might(I);
                Data->Slain[I]=255;Enter(Prize);Enter(Prize);
                UE_LOG(LogTemp,Display,TEXT("FIELD room=%d guards=%d prizes=%d power_kept=%d"),ActiveVault,CountAlive,Data->Relics,StrengthBefore==Might(I));
            }
            FPlatformMisc::RequestExit(false);
        }
        Elapsed=0;return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeHound"))){
        int StepId=TestPhase++;
        auto& Dog=Herd[43];
        if(StepId==0){
            for(int I=0;I<44;I++){Stow(I);Herd[I].Wait=90;}
            for(int X=30;X<=59;X++)for(int Y=50;Y<=80;Y++)
                for(int Z=33;Z<=49;Z++)Cells[Index(X,Y,Z)]=Z==33?Meadow:Air;
            for(int Y=3;Y<=5;Y++)for(int X=1;X<=3;X++)Rebuild(X+Origin/Chunk,Y+Origin/Chunk);
            Data->Feet=FVector(38.5,64.5,34.001);Data->Look=FRotator(10,0,0);
            Data->Hour=19;SunTimer=0;Survival=false;Dog.Wait=0;
        }
        if(StepId==1){
            UE_LOG(LogTemp,Display,TEXT("HOUND natural=%d kind=%d hp=%d"),Dog.Pos.Z>=0,Dog.Kind,Dog.Health);
            Stow(43);Dog.Kind=18;Dog.Variant=200;Dog.Scale=2;Dog.Health=Dog.MaxHealth();
            Species(18,200,43);FVector Spot(46.7,64.5,34);
            bool Set=Fit(43,Spot,-119,true);Dog.Rising=0;Dog.Goal=Dog.Pos;Dog.Wait=50;
            for(int J=129;J<132;J++)Wildlife[J]->SetVisibility(Set);
            UE_LOG(LogTemp,Display,TEXT("HOUND placed=%d height=%.2f"),Set,Dog.Bounds.GetSize().Z);
            auto& Little=Herd[0];Little.Wait=90;Little.Goal=FVector(45,67.5,34);
            Fit(0,Little.Goal,-145,true);
            for(int J=0;J<3;J++)Wildlife[J]->SetVisibility(true);
            MessageTime=0;
            // Temporarily light the model for a coat inspection.
            Data->Hour=9;Lighting();Data->Hour=19;SunTimer=5;
            Data->Feet.X-=1.4;
        }
        if(StepId==2)Shot(TEXT("MoonstepStudy"));
        if(StepId==3){Data->Hour=22;SunTimer=0;Third=true;Data->Look=FRotator(6,13,0);}
        if(StepId==4)Shot(TEXT("MoonstepNight"));
        if(StepId==5){
            UE_LOG(LogTemp,Display,TEXT("HOUND explore=%.1f"),Health);
            Third=false;Stow(0);Herd[0].Wait=90;SwitchMode();Grace=0;Data->Look=FRotator(26,0,0);
        }
        if(StepId==6)Shot(TEXT("MoonstepFight"));
        if(StepId==7){
            UE_LOG(LogTemp,Display,TEXT("HOUND survive=%.1f hp=%d"),Health,Dog.Health);
            Shatter(43);Stow(43);Dog.Wait=0;
        }
        if(StepId==8){
            UE_LOG(LogTemp,Display,TEXT("HOUND defeated=%d absent=%d"),Data->HoundDefeated,Dog.Pos.Z<0);
            Data->Hour=7;
        }
        if(StepId==9){
            UE_LOG(LogTemp,Display,TEXT("HOUND dawn_reset=%d"),!Data->HoundDefeated);
            FPlatformMisc::RequestExit(false);
        }
        Elapsed=0;return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeDusk"))){
        int Stage=TestPhase++;
        auto ClearHerd=[&](){for(int I=0;I<44;I++){Stow(I);Herd[I].Wait=90;}};
        auto Place=[&](int I,int K,double X,double Y,float Rise){
            auto& Beast=Herd[I];Beast.Kind=K;Beast.Variant=200;
            Beast.Scale=K==11?1.52f:K==12?.8f:K==14?.68f:1.f;
            Beast.Health=Beast.MaxHealth();Beast.Bite=Beast.Windup=Beast.Alert=0;
            Species(K,200,I);
            FVector Spot(X,Y,34);
            bool Ok=Fit(I,Spot,180,true);
            Beast.Rising=Rise;Beast.Goal=Beast.Pos;Beast.Wait=50;
            for(int J=0;J<3;J++)Wildlife[3*I+J]->SetVisibility(Ok);
            UE_LOG(LogTemp,Display,TEXT("DUSK kind=%d placed=%d"),K,Ok);
        };
        if(Stage==0){
            ClearHerd();
            for(int X=31;X<=55;X++)for(int Y=55;Y<=74;Y++){
                for(int Z=33;Z<=42;Z++)Cells[Index(X,Y,Z)]=Z==33?Meadow:Air;
                if(X<39){Cells[Index(X,Y,33)]=Air;Cells[Index(X,Y,32)]=Water;Cells[Index(X,Y,31)]=Water;}
            }
            Data->Flying=false;
            for(int FPS:{30,60,120}){
                Data->Feet=FVector(38.4,64.5,31.9);Speed=FVector::ZeroVector;Ground=WasJump=false;
                for(int Step=0;Step<FPS;Step++)Move(1.f/FPS,FVector(4.9,0,0),Step<FPS/2);
                UE_LOG(LogTemp,Display,TEXT("DUSK shore fps=%d x=%.2f z=%.2f clear=%d"),FPS,Data->Feet.X,Data->Feet.Z,!Overlap(Data->Feet));
            }
            for(int X=31;X<39;X++)for(int Y=55;Y<=74;Y++)Cells[Index(X,Y,33)]=Meadow;
            for(int Y=3;Y<=4;Y++)for(int X=1;X<=3;X++)Rebuild(X+Origin/Chunk,Y+Origin/Chunk);
            Data->Feet=FVector(38.5,64.5,34.001);Data->Look=FRotator(-8,0,0);
            Data->Hour=21;SunTimer=0;Survival=false;
            for(int I=38;I<44;I++)Herd[I].Wait=0;
        }
        if(Stage==1){
            UE_LOG(LogTemp,Display,TEXT("DUSK natural=%d"),Herd.FilterByPredicate([](auto& A){return A.Kind>=10&&A.Pos.Z>=0;}).Num());
            ClearHerd();
            Place(38,10,42.5,63,1.65f);Place(39,11,44,65.6,1.65f);Place(40,13,44,68,1.65f);
            Elapsed=.66f;return;
        }
        if(Stage==2)Shot(TEXT("RiseNight"));
        if(Stage==3)Shot(TEXT("QuietNight"));
        if(Stage==4){
            UE_LOG(LogTemp,Display,TEXT("DUSK peaceful=%.1f threat=%d"),Health,Threat);
            ClearHerd();SwitchMode();Grace=0;Place(38,10,42,64.5,0);
            Elapsed=.83f;return;
        }
        if(Stage==5)Shot(TEXT("ZombieAttack"));
        if(Stage==6){
            UE_LOG(LogTemp,Display,TEXT("DUSK zombie_hp_left=%.1f"),Health);
            ClearHerd();Health=100;Grace=0;Threat=-1;Place(38,12,42,64.5,0);
            Elapsed=.65f;return;
        }
        if(Stage==7)Shot(TEXT("BlastWarning"));
        if(Stage==8){
            UE_LOG(LogTemp,Display,TEXT("DUSK explosion_hp_left=%.1f gone=%d"),Health,Herd[38].Pos.Z<0);
            ClearHerd();SwitchMode();Equipped=false;MessageTime=0;Data->Hour=8.6f;SunTimer=0;
            Data->Feet=FVector(42,66,24);Data->Look=FRotator(-9,-24,0);Stream(true);
        }
        if(Stage==9)Shot(TEXT("NewLodge"));
        if(Stage==10){Data->Feet=FVector(49,57,16.1);Data->Look=FRotator(7,-6,0);}
        if(Stage==11)Shot(TEXT("NewWater"));
        if(Stage==12){
            Data->Hour=22;SunTimer=0;Data->Feet=FVector(38.5,64.5,34.001);Data->Look=FRotator(-7,0,0);ClearHerd();
            for(int I=0;I<5;I++)Place(38+I,13+I,45,59.5+I*2.5,0);
        }
        if(Stage==13)Shot(TEXT("NightPack"));
        if(Stage==14){
            Data->Hour=6;SunTimer=0;
            Ground=true;WasJump=false;Move(.02f,FVector::ZeroVector,false);
            Ground=false;Move(.06f,FVector::ZeroVector,true);
            bool Late=Speed.Z>0;
            Data->Feet=FVector(38.5,64.5,34.03);Speed=FVector(0,0,-2);WasJump=false;Ground=false;LedgeGrace=0;
            Move(.02f,FVector::ZeroVector,true);Move(.02f,FVector::ZeroVector,false);
            UE_LOG(LogTemp,Display,TEXT("DUSK ledge=%d buffer=%d"),Late,Speed.Z>0);
        }
        if(Stage==15){
            UE_LOG(LogTemp,Display,TEXT("DUSK dawn=%d"),Herd.FilterByPredicate([](auto& A){return A.Kind>=10&&A.Pos.Z>=0;}).Num());
            FPlatformMisc::RequestExit(false);
        }
        Elapsed=0;return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeDesign")))
    {
        int Phase=TestPhase++;
        if(Phase==0){
            for(int I=0;I<38;I++){Stow(I);Herd[I].Wait=200;}
            Data->Feet=FVector(42,66,24);Data->Look=FRotator(-9,-24,0);
            for(int I=0;I<4;I++){
                auto& Plan=PlansByTown[I];
                uint32 Signature=0;
                for(auto E:Plan){
                    auto L=E.Key-Data->Towns[I];
                    Signature=Signature*16777619u+Index(L.X,L.Y,L.Z)*39u+E.Value;
                }
                for(int J=0;J<500;J++)Construction(I,.2f);
                UE_LOG(LogTemp,Display,TEXT("DESIGN town=%d seed=%d total=%d built=%d homes=%d signature=%u"),I,WorldSeed,Plan.Num(),Data->Built[I],Data->Stages[I],Signature);
            }
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("ValeSeedCheck"))){FPlatformMisc::RequestExit(false);return;}
        if(Phase==1)Shot(TEXT("WildVale"));
        if(Phase>=2 && Phase<18){
            int Town=(Phase-2)/4,ShotId=(Phase-2)%4;
            if(ShotId==0){
                Data->Feet=FVector(Data->Towns[Town])+FVector(-6.8,.5,4.5);
                Data->Look=FRotator(-8,0,0);Stream(true);
            }
            if(ShotId==1)Shot(*FString::Printf(TEXT("Village%d"),Town));
            if(ShotId==2){Data->Feet=FVector(Data->Towns[Town])+FVector(4.55,.5,.55);Data->Look=FRotator(-7,0,0);}
            if(ShotId==3)Shot(*FString::Printf(TEXT("Inside%d"),Town));
        }
        if(Phase==18)Open(9);
        if(Phase==19)Shot(TEXT("FirstCube"));
        if(Phase==20){
            Data->Collection={21,1305,2300,3801,4001,199,4630,707};
            Data->Chosen=0;Open(9);BookAction(BookHit(-440,364));BookAction(BookHit(-250,88));BookAction(BookHit(0,329));
            UE_LOG(LogTemp,Display,TEXT("DESIGN selected=%d learned=%d"),Data->Chosen,Data->Lessons.FindRef(707));}
        if(Phase==21)Shot(TEXT("AnimalBook"));
        if(Phase==22){BookAction(30);UE_LOG(LogTemp,Display,TEXT("DESIGN release=%d"),CubeMode);}
        if(Phase==23){Open(9);BookAction(3);UE_LOG(LogTemp,Display,TEXT("DESIGN catch=%d"),CubeMode);Open(5);}
        if(Phase==24)Shot(TEXT("NewCamp"));
        if(Phase==25)FPlatformMisc::RequestExit(false);
        Elapsed=0;return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeHall")))
    {
        auto O=Data->Towns[0];
        switch(TestPhase++){
        case 0:{
            VisitTown(0);
            for(int I=0;I<38;I++){Stow(I);Herd[I].Wait=120;}
            Data->Look=FRotator(8,0,0);
            UE_LOG(LogTemp,Display,TEXT("HALL start=%d count=%d"),Data->Built[0],PlansByTown[0].Num());
            break;}
        case 1:Shot(TEXT("Groundwork"));break;
        case 2:{
            auto Edits=Detail;
            Detail.Init(0,Detail.Num());
            auto Protected=PlansByTown[0][60].Key;
            SetCell(Protected,Marble);
            for(int J=0;J<240;J++)Construction(0,.2f);
            Detail=Edits;
            for(int X=-11;X<=11;X+=11)for(int Y=-11;Y<=11;Y+=11)RefreshColumn(O+FIntVector(X,Y,0));
            Data->Feet=FVector(O)+FVector(-8.5,.5,6.501);Data->Look=FRotator(-7,0,0);
            UE_LOG(LogTemp,Display,TEXT("HALL built=%d phase=%d protected=%d"),Data->Built[0],Data->Stages[0],At(Protected)==Marble);
            break;}
        case 3:Shot(TEXT("GreatHall"));break;
        case 4:{
            Data->Feet=FVector(O)+FVector(-5.5,.5,.001);Data->Look=FRotator(-18,0,0);
            Equipped=false;Aiming=true;Adjacent=O+FIntVector(-3,0,0);Data->Bar[0]=Bed;Data->Slot=0;
            bool Placed=Use(true);
            UE_LOG(LogTemp,Display,TEXT("HALL bed=%d paired=%d"),Placed,At(Adjacent+FIntVector(1,0,0))==BedEnd);
            Walk=1.42f;Speed=FVector(8,0,0);Third=true;break;}
        case 5:UE_LOG(LogTemp,Display,TEXT("HALL leg=%.2f arm=%.2f"),Limbs[0]->GetRelativeRotation().Pitch,Limbs[2]->GetRelativeRotation().Pitch);Shot(TEXT("Walking"));break;
        case 6:Third=false;Speed=FVector::ZeroVector;Open(5);break;
        case 7:Shot(TEXT("MilesMenu"));break;
        case 8:{
            Open(0);
            for(int I=1;I<4;I++)for(int J=0;J<240;J++)Construction(I,.2f);
            Data->Season=724;SwitchMode();Grace=100;Relations(.1f);Relations(3);
            bool Peace=Accord(1,TEXT("Can we make peace?"));
            TArray<uint8> Bytes;
            UGameplayStatics::SaveGameToMemory(Data,Bytes);
            auto* Loaded=Cast<UValeSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
            UE_LOG(LogTemp,Display,TEXT("HALL save=%d accord=%d"),Loaded && Loaded->Built==Data->Built && Loaded->Treaties==2 && Loaded->Rubble.Num()==Data->Rubble.Num(),Peace);
            break;}
        case 9:FPlatformMisc::RequestExit(false);break;
        }
        Elapsed=0;return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeFriends")))
    {
        switch(TestPhase++){
        case 0:{
            for(int I=0;I<38;I++){Stow(I);Herd[I].Wait=90;}
            Data->Feet=FVector(38.5,64.5,34.001);Data->Look=FRotator(-14,0,0);
            for(int X=31;X<=56;X++)for(int Y=55;Y<=74;Y++)SetCell({X,Y,33},Meadow);
            for(int Y=3;Y<=4;Y++)for(int X=1;X<=3;X++)Rebuild(X+Origin/Chunk,Y+Origin/Chunk);
            FVector Spot(43.5,64.5,34);
            Fit(0,Spot,180,true);Herd[0].Goal=Spot;Herd[0].Wait=30;
            ThrowCube(false);break;}
        case 1:UE_LOG(LogTemp,Display,TEXT("FRIEND catch=%d"),Data->Collection.Num());Open(9);break;
        case 2:Shot(TEXT("Roster"));break;
        case 3:Open(0);ThrowCube(true);break;
        case 4:UE_LOG(LogTemp,Display,TEXT("FRIEND summoned=%d"),Partner);break;
        case 5:Shot(TEXT("ScoutFox"));break;
        case 6:{
            if(Partner>=0){
                SwitchMode();Health=35;
                Data->Lessons.Add(Partner,3);PartnerTick(.02f,true);
                int Healed=Health;
                SkillEnd.Reset();Grace=0;Data->Lessons.Add(Partner,2);PartnerTick(.02f,true);
                FVector Spot=Herd[44].Pos+FVector(3,0,0);
                if(Fit(1,Spot,180,true)){
                    int HP=Herd[1].Health;
                    SkillEnd.Reset();Threat=1;Data->Lessons.Add(Partner,1);PartnerTick(.02f,true);
                    UE_LOG(LogTemp,Display,TEXT("FRIEND mend=%d guard=%.1f attack=%d"),Healed,Grace,HP-Herd[1].Health);
                }
                ThrowCube(true);
            }
            int Num=0;
            for(int I=0;I<10;I++){
                int Key=I*500+200;
                Data->Collection.AddUnique(Key);
                if(SendOut(Key,FVector(48,64,34)))Num++;
            }
            UE_LOG(LogTemp,Display,TEXT("FRIEND families=%d"),Num);
            Open(5);break;}
        case 7:
            if(FParse::Param(FCommandLine::Get(),TEXT("ValeSkills"))){
                int Errors=0;
                for(int Key=0;Key<5000;Key++){
                    Talents::Profile Kit(Key);
                    if(Key%500>=100 && Kit.Power<=Talents::Profile(Key-100).Power)Errors++;
                    for(int J=0;J<4;J++)if(Kit.Info(J).IsEmpty() || Kit.Cool(J)<=0)Errors++;
                    if(Kit.Hit(0,Kit.Type,999)==999 && Key!=Talents::Crown)Errors++;
                    Vale::Critter Victim;Victim.Kind=Key/500;
                    if(Talents::Profile(Talents::Crown).Hit(0,Kit.Type,Victim.MaxHealth())!=Victim.MaxHealth())Errors++;
                    if(Kit.Hit(-1,(Kit.Type+1)%4,999)<=Kit.Hit(-1,(Kit.Type+3)%4,999))Errors++;
                }
                UE_LOG(LogTemp,Display,TEXT("SKILLS checked=5000 errors=%d"),Errors);
                Data->Collection.AddUnique(Talents::Crown);
                Data->Chosen=Data->Collection.Find(4700);Data->Lessons.Add(4700,1);Open(9);TestPhase=13;break;
            }
            Shot(TEXT("CampGold"));break;
        case 13:Shot(TEXT("OwlSkills"));break;
        case 14:Data->Chosen=Data->Collection.Find(Talents::Crown);Open(9);break;
        case 15:Shot(TEXT("StarSkills"));break;
        case 16:{
            Open(0);Stow(44);Partner=-1;
            for(int I=0;I<44;I++){Stow(I);Herd[I].Wait=90;}
            bool Sent=SendOut(Talents::Crown,FVector(48,64,34));
            bool Placed=false;
            for(int X=4;X<=11 && !Placed;X++){
                FVector Spot=Herd[44].Pos+FVector(-X,0,0);
                Placed=Fit(7,Spot,0,true);
            }
            Herd[7].Health=420;Threat=7;SkillEnd.Reset();Data->Lessons.Add(Talents::Crown,0);
            if(Sent && Placed)PartnerTick(.01f,true);
            UE_LOG(LogTemp,Display,TEXT("SKILLS summoned=%d placed=%d rexHP=%d cooldown=%.1f"),Sent,Placed,Herd[7].Health,Remaining(Partner,0));
            break;}
        case 17:FPlatformMisc::RequestExit(false);break;
        case 8:Open(0);VisitTown(0);Data->Feet=FVector(Data->Towns[0])+FVector(-1.5,.5,.001);Grace=90;break;
        case 9:if(Neighbor>=0){Open(7);InputLine=TEXT("My fox is named Pepper. What do you think of my fox?");Ask();}break;
        case 10:if(Waiting){TestPhase--;break;}if(Menu==7){InputLine=TEXT("What did I name it?");Ask();}break;
        case 11:if(Waiting){TestPhase--;break;}UE_LOG(LogTemp,Display,TEXT("FRIEND memory=%s"),*Answer);Shot(TEXT("Memory"));break;
        case 12:FPlatformMisc::RequestExit(false);break;
        }
        Elapsed=0;return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeStream")))
    {
        const FIntVector BedCell(45,64,32),Spring=BedCell+FIntVector(0,0,5);
        auto Channel=[&](int X){return BedCell+FIntVector(X,0,0);};
        auto Run=[&](int N){while(N-->0)FlowTick(.13f);};
        switch(TestPhase++){
        case 0:{
            Data->Feet=FVector(51,58,34.5);Data->Look=FRotator(-17,120,0);
            for(int X=-3;X<=10;X++)for(int Y=-3;Y<=3;Y++){
                SetCell(BedCell+FIntVector(X,Y,-1),Moss);
                if(Y!=0||X<0)SetCell(BedCell+FIntVector(X,Y,0),FMath::Abs(Y)==1?Brick:Meadow);
                if(X==-1 && FMath::Abs(Y)<=1)for(int H=1;H<=5;H++)SetCell(BedCell+FIntVector(X,Y,H),H==5 && Y?Lantern:Slate);
            }
            for(int Y=3;Y<=4;Y++)for(int X=2;X<=3;X++)Rebuild(X+Origin/Chunk,Y+Origin/Chunk);
            Change(Spring,Water);
            Run(1);
            UE_LOG(LogTemp,Display,TEXT("RIVER first=%d delayed=%d"),WaterLevel(Spring-FIntVector(0,0,1)),At(BedCell)==Air);
            break;}
        case 1:Run(20);
            UE_LOG(LogTemp,Display,TEXT("RIVER base=%d across=%d end=%d limit=%d shore=%d push=%.1f transient=%d pending=%d"),WaterLevel(BedCell),WaterLevel(Channel(3)),WaterLevel(Channel(7)),WaterLevel(Channel(8)),At(Channel(4)+FIntVector(0,1,0))==Brick,CurrentAt(Channel(3)).X,!Data->Changes.Contains(Index(48,64,32)),WaterPending.Num());
            break;
        case 2:Shot(TEXT("Cascade"));break;
        case 3:Change(Channel(2),Granite);Run(30);
            UE_LOG(LogTemp,Display,TEXT("RIVER dam upstream=%d downstream=%d"),WaterLevel(Channel(1)),WaterLevel(Channel(3)));break;
        case 4:Shot(TEXT("Dam"));break;
        case 5:{
            SwitchMode();Change(Channel(2),Air);Run(25);
            int Refill=WaterLevel(Channel(6));
            Change(Spring,Air);Run(35);
            UE_LOG(LogTemp,Display,TEXT("RIVER survive=%d drain=%d"),Refill,WaterLevel(Channel(1)));
            for(int X=36;X<=41;X++)SetCell({X,66,-5},Air);
            SetCell({36,66,-5},Water);Run(16);
            UE_LOG(LogTemp,Display,TEXT("RIVER tunnel=%d rock=%d"),WaterLevel({41,66,-5}),At({41,67,-5})!=Water);
            SetCell({36,66,-5},Air);Run(20);
            UE_LOG(LogTemp,Display,TEXT("RIVER restored=%d pending=%d"),At({41,66,-5})==Air,WaterPending.Num());break;}
        case 6:Open(5);break;
        case 7:Shot(TEXT("CampNew"));break;
        case 8:Open(0);Data->Feet=FVector(51,64,16.01);Data->Look=FRotator(-5,-25,0);Data->Hour=8.1f;SunTimer=0;break;
        case 9:Shot(TEXT("Shore"));break;
        case 10:FPlatformMisc::RequestExit(false);break;
        }
        Elapsed=0;return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeLife")))
    {
        switch(TestPhase++)
        {
        case 0:{
            for(int I=0;I<Herd.Num();I++){Stow(I);Herd[I].Wait=60;}
            for(int X=30;X<=57;X++)for(int Y=58;Y<=70;Y++){
                SetCell({X,Y,47},Meadow);
                if(X>=43)SetCell({X,Y,48},Meadow);
            }
            for(int Id:{1,7}){
                FVector Start(37.5,64.5,48);
                auto& Animal=Herd[Id];
                bool Up=Fit(Id,Start,0,true);
                for(int J=0;J<150 && Up;J++)Up=Advance(Id,Animal.Pos+FVector(.07,0,0),0);
                Up=Up && Animal.Pos.Z==49;
                bool Down=Up;
                for(int J=0;J<150 && Down;J++)Down=Advance(Id,Animal.Pos-FVector(.07,0,0),0);
                UE_LOG(LogTemp,Display,TEXT("LIFE step id=%d up=%d down=%d x=%.2f"),Id,Up,Down && Animal.Pos.Z==48,Animal.Pos.X);
                Stow(Id);Animal.Wait=60;
            }
            for(int X=30;X<=57;X++)for(int Y=58;Y<=70;Y++)for(int Z=47;Z<=48;Z++)SetCell({X,Y,Z},Air);
            FIntVector Hole(39,63,41);
            SetCell(Hole-FIntVector(0,0,1),Granite);
            for(int N=1;N<=9;N++)SetCell(Hole+FIntVector(0,0,N),Boards);
            QueueDrop(Hole);
            bool Peace=Data->PendingDrops.IsEmpty();
            SwitchMode();QueueDrop(Hole);Gravity(.03f);
            UE_LOG(LogTemp,Display,TEXT("LIFE water=%d towns=%d peaceful=%d drop=%d"),Ripples!=nullptr,Data->Towns.Num(),Peace,At(Hole)==Boards && !At(Hole+FIntVector(0,0,9)));
            VisitTown(0);Grace=100;break;}
        case 1:Shot(TEXT("Forge"));break;
        case 2:Data->Feet=FVector(Data->Towns[0])+FVector(-1.5,.5,.001);break;
        case 3:if(Neighbor>=0){Open(7);InputLine=TEXT("What do you make here?");Ask();}else UE_LOG(LogTemp,Warning,TEXT("LIFE no resident"));break;
        case 4:if(Waiting){TestPhase--;break;}Shot(TEXT("Chat"));break;
        case 5:Open(0);Data->Hour=21;SunTimer=0;Grace=100;
            for(int I=38;I<44;I++)Herd[I].Wait=0;
            break;
        case 6:{
            FVector Where=Data->Feet+FVector(3,0,0);
            Stow(38);Herd[38].Wait=0;
            Species(10,200,38);
            if(Fit(38,Where,180,true)){
                for(int J=0;J<3;J++)Wildlife[3*38+J]->SetVisibility(true);
                Herd[38].Goal=Where;Herd[38].Rising=0;}
            UE_LOG(LogTemp,Display,TEXT("LIFE night=%d undead=%d"),Night(),Herd.FilterByPredicate([](auto& A){return A.Kind>=10&&A.Pos.Z>=0;}).Num());
            break;}
        case 7:Shot(TEXT("Night"));Grace=0;break;
        case 8:if(Health==100 && Elapsed<3){TestPhase--;return;}UE_LOG(LogTemp,Display,TEXT("LIFE battle HP=%f"),Health);TestPhase++;break;
        case 10:{
            SwitchMode();
            Target=Data->Towns[0]+FIntVector(1,1,0);Change(Target,Chest);Data->Wood=17;Furnish(false);Furnish(true);
            Target=Data->Towns[0]+FIntVector(1,0,0);Change(Target,Bed);Furnish(false);
            for(int I=0;I<3;I++)Change(Target+FIntVector(0,I-3,0),Table+I);
            UE_LOG(LogTemp,Display,TEXT("LIFE sleep=%d storage=%d"),!Night() && Data->Rest==Target,Data->Wood==17);
            Data->Feet=FVector(Data->Towns[0])+FVector(-2.5,-.5,.001);Data->Look=FRotator(-14,0,0);
            break;}
        case 11:Shot(TEXT("Cabin"));break;
        case 12:Data->Feet=FVector(63,55,19);Data->Look=FRotator(-23,100,0);Stream(true);break;
        case 13:Shot(TEXT("Water"));break;
        case 14:UE_LOG(LogTemp,Display,TEXT("LIFE end intersections=%d"),Intersections);FPlatformMisc::RequestExit(false);break;
        }
        Elapsed=0;return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeStone")))
    {
        switch(TestPhase++)
        {
        case 0:
            Data->Feet=FVector(43,63,22);
            Data->Look=FRotator(-11,-12,0);
            Data->Flying=false; MessageTime=0;
            UE_LOG(LogTemp,Display,TEXT("STONE default=%d"),Rich);
            break;
        case 1:Shot(TEXT("SummitHigh"));break;
        case 2:Quality(false);MessageTime=0;break;
        case 3:Shot(TEXT("SummitStandard"));break;
        case 4:
            Data->Feet=FVector(62,55,17);
            Data->Look=FRotator(6,0,0);
            Quality(true);MessageTime=0;
            break;
        case 5:Shot(TEXT("LodgeHigh"));break;
        case 6:
        {
            Equipped=true;Gear=Pick;
            Data->Feet=Home;Data->Look=FRotator(-8,0,0);
            FIntVector P(41,64,21);
            Change(P,Granite);
            Mine(P,Pick);Mine(P,Pick);
            MessageTime=0;
            break;
        }
        case 7:Shot(TEXT("MineHigh"));break;
        case 8:
        {
            FIntVector P(41,64,21);
            int Key=Index(P.X,P.Y,P.Z);
            bool Wear=Data->Wear.FindRef(Pick)==4 && Data->Fracture.FindRef(Key)==24;
            TArray<uint8> Bytes;
            UGameplayStatics::SaveGameToMemory(Data,Bytes);
            auto* Copy=Cast<UValeSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
            bool Saved=Copy && Copy->Wear.FindRef(Pick)==4 && Copy->Fracture.FindRef(Key)==24;
            Mine(P,Pick);
            bool Four=At(P)==Granite && Mine(P,Pick) && !At(P);
            bool Soft=true;
            for(int I=0;I<GearCount;I++){Change(P,Meadow);Soft&=Mine(P,I) && !At(P);}
            Change(P,Coal);
            bool Weak=!Mine(P,Pick) && !Data->Fracture.Contains(Key);
            Data->Metal=3;Data->Gems=9;Data->Shards=4;
            Service(true);Service(true);
            int Equal=0;
            while(At(P) && Equal<20){Mine(P,Pick);Equal++;}
            Change(P,Coal);Service(true);
            int Strong=0;
            while(At(P) && Strong<20){Mine(P,Pick);Strong++;}
            Data->Wear.Add(Pick,Capacity(Pick));Change(P,Meadow);
            bool Broke=!Mine(P,Pick) && At(P)==Meadow;
            Data->Wood=1;Service(false);
            bool Fixed=Mine(P,Pick) && !At(P) && !Data->Wood;
            UE_LOG(LogTemp,Display,TEXT("STONE wear=%d saved=%d granite=%d soft=%d gate=%d equal=%d strong=%d broken=%d fixed=%d lights=%d"),Wear,Saved,Four,Soft,Weak,Equal,Strong,Broke,Fixed,Glow.Num());
            Open(5);break;
        }
        case 9:Shot(TEXT("QualityMenu"));break;
        case 10:FPlatformMisc::RequestExit(false);break;
        }
        Elapsed=0;return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeAtlas")))
    {
        if(WorldSeed==27039)
        {
            UE_LOG(LogTemp,Display,TEXT("ATLAS travel=1 music=%d"),Measure);
            FPlatformMisc::RequestExit(false);return;
        }
        switch(TestPhase++)
        {
        case 0:Open(5);break;
        case 1:Shot(TEXT("Camp"));break;
        case 2:Open(3);SeedEntry=TEXT("27039");break;
        case 3:Shot(TEXT("WorldBook"));break;
        case 4:
        {
            Open(0);
            bool StartLocked=Locked(Blade)&&Locked(Volley)&&Locked(Hammer);
            SwitchMode();
            bool Raw=Locked(Blade) && Gear==Axe;
            Data->Wood=30;Data->Stone=30;Data->Fiber=30;Data->Shards=30;
            SetGrid(MaulPlan);Craft(MaulPlan);
            bool NeedsOre=Locked(Hammer);
            for(int Z=-40;Z>-90;Z--)for(int X=42;X<68;X++)
            {
                FIntVector P(X,65,Z);
                int B=At(P);
                if((B==Copper && Data->Metal<16)||(B==Ruby && Data->Gems<12))Harvest(P,B);
            }
            for(int I:{int(SwordPlan),int(BowPlan),int(Shield),int(MaulPlan),int(Forge),int(Bulwark),int(VolleyPlan)}){SetGrid(I);Craft(I);}
            Charge=1;Shoot();
            UE_LOG(LogTemp,Display,TEXT("ATLAS locked=%d tools=%d ore=%d unlocks=%d shots=%d"),StartLocked,Raw,NeedsOre,Own(Forge)&&Own(MaulPlan)&&Own(Bulwark)&&Own(VolleyPlan),Arrows.Num());
            Open(4);SetGrid(MaulPlan);break;
        }
        case 5:Shot(TEXT("ForgePage"));break;
        case 6:
        {
            Open(0);
            Gear=Pick;Target={38,64,0};Adjacent={38,64,1};Aiming=true;Data->PickTier=3;for(int I=0;I<2 && At(Target);I++)ToolAction();
            bool Through=!At({38,64,-2})&&!At({38,64,0});
            Target={38,64,Bottom};bool Foundation=!Use(false);
            for(int Z=-193;Z<=-187;Z++)for(int X=35;X<45;X++)for(int Y=61;Y<68;Y++)
            {
                int Key=Index(X,Y,Z);
                Data->Changes.Add(Key,Air);NoteDepth(Key);
            }
            Data->Feet=FVector(37.5,64.5,-193);
            Data->Look=FRotator(-3,0,0);
            Gear=Hammer;
            Adjacent={43,64,-193};Data->Bar[Data->Slot]=Lantern;Equipped=false;
            bool Built=Use(true)&&At(Adjacent)==Lantern;
            Equipped=true;
            TArray<uint8> Bytes;
            UGameplayStatics::SaveGameToMemory(Data,Bytes);
            auto* Copy=Cast<UValeSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
            UE_LOG(LogTemp,Display,TEXT("ATLAS depth=%d bedrock=%d place=%d walk=%d saved=%d"),Through,Foundation,Built,!Overlap(Data->Feet),Copy && Copy->Changes.FindRef(Index(43,64,-193))==Lantern && Copy->Feet.Z==-193 && Copy->Made==Data->Made);
            MessageTime=0;break;
        }
        case 7:Shot(TEXT("Cavern"));break;
        case 8:
            if(Measure<2){ComposeBar();ComposeBar();}
            UE_LOG(LogTemp,Display,TEXT("ATLAS music=%d loop=%d"),Measure,LakeSong && LakeSong->bLooping);
            SeedEntry=TEXT("27039");VisitSeed();break;
        }
        Elapsed=0;return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeWild")))
    {
        auto& Rex=Herd[7];
        switch(TestPhase++)
        {
        case 0:
            SwitchMode(); Invite();Data->Look.Pitch=6;Data->Look.Yaw-=16;
            Data->Wood=14;Data->Stone=23;Data->Fiber=11;
            SetGrid(SwordPlan);Craft(SwordPlan);
            break;
        case 1:
        {
            FVector Eye=Data->Feet+FVector(0,0,1.61),End=Rex.Bounds.GetCenter(),Impact;
            for(int I=0;I<12;I++)Strike(Eye,End,.1,Impact,35);
            UE_LOG(LogTemp,Display,TEXT("WILD defeated=%d shards=%d"),Rex.Pos.Z<0,Data->Shards);
            Elapsed=1.02f;return;
        }
        case 2:Shot(TEXT("Fragments"));break;
        case 3:Open(4);SetGrid(Fang);break;
        case 4:Shot(TEXT("WildGrid"));break;
        case 5:
        {
            Grid[0]=0;Craft(Fang);bool Reject=!Own(Fang);
            SetGrid(Fang);Craft(Fang);Craft(Fang);
            bool Upgrade=Own(Fang) && Data->Shards==2;
            SetGrid(Shell);Craft(Shell);
            bool Short=!Own(Shell);
            Open(0);
            for(int I=0;I<Herd.Num();I++){Stow(I);Herd[I].Wait=60;}
            for(int X=30;X<55;X++)for(int Y=57;Y<73;Y++)Cells[Index(X,Y,47)]=Meadow;
            Data->Feet=FVector(37.5,64.5,48);
            FVector Point(45,64.5,48),Impact;
            Fit(7,Point,180,true);Rex.Health=420;
            Trees.Add(FIntPoint(42,64),FIntPoint(48,6));
            for(int Z=48;Z<=52;Z++)Cells[Index(42,64,Z)]=Cedar;
            Cells[Index(42,64,53)]=Needles;
            Change({42,65,53},Cedar);
            Rex.RamIn=0;
            Survival=false;
            bool Peace=!Topple(7,FVector(43,64.5,48),180);
            Survival=true;
            bool Felled=Topple(7,FVector(43,64.5,48),180);
            bool Protected=At({42,65,53})==Cedar && At({42,64,48})==Air;
            Strike(Data->Feet+FVector(0,0,1.61),Rex.Bounds.GetCenter(),.1,Impact,35);
            bool Bonus=Rex.Health==376;
            for(int I=0;I<9;I++)Strike(Data->Feet+FVector(0,0,1.61),Rex.Bounds.GetCenter(),.1,Impact,35);
            SetGrid(Shell);Craft(Shell);
            TArray<uint8> Bytes;
            UGameplayStatics::SaveGameToMemory(Data,Bytes);
            auto* Copy=Cast<UValeSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
            UE_LOG(LogTemp,Display,TEXT("WILD invalid=%d upgrade=%d short=%d peace=%d tree=%d protected=%d bonus=%d armor=%d saved=%d collisions=%d"),Reject,Upgrade,Short,Peace,Felled,Protected,Bonus,Protection(),Copy && Copy->Shards==2 && Copy->Made==385,Intersections);
            FPlatformMisc::RequestExit(false);
            break;
        }
        }
        Elapsed=0;return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeCraft")))
    {
        switch(TestPhase++)
        {
        case 0:
        {
            SwitchMode();
            SetGrid(Shield); Craft(Shield);SetGrid(-1);
            bool LockedBefore=Locked(Blade) && !Own(Shield);
            FIntVector Tree(38,64,9);
            Cells[Index(38,64,9)]=Cedar;
            Aiming=true;Target=Tree;Adjacent=Tree+FIntVector(0,0,1);
            ToolAction();
            UE_LOG(LogTemp,Display,TEXT("FORGE harvest=%d"),Data->Wood>0 && !At(Tree));
            Data->Wood=0;
            for(int I=0;I<16;I++)
            {
                Harvest({I,0,3},Cedar); Harvest({I,1,3},Granite); Harvest({I,2,3},Needles);
            }
            Craft(Shield);
            bool Wrong=!Own(Shield);
            SetGrid(Shield);Craft(Shield);Craft(Shield);SetGrid(SwordPlan);Craft(SwordPlan);
            UE_LOG(LogTemp,Display,TEXT("FORGE invalid=%d"),Wrong);
            UE_LOG(LogTemp,Display,TEXT("FORGE locked=%d duplicate=%d"),LockedBefore,Data->Wood==10 && Data->Fiber==15 && Data->Stone==13);
            Open(4);
            break;
        }
        case 1:Shot(TEXT("Workshop"));break;
        case 2:
        {
            for(int I=0;I<Plans;I++){SetGrid(I);Craft(I);}
            TArray<uint8> Bytes;
            UGameplayStatics::SaveGameToMemory(Data,Bytes);
            auto* Copy=Cast<UValeSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
            UE_LOG(LogTemp,Display,TEXT("FORGE armor=%d saved=%d"),Protection(),Copy && Copy->Made==127 && Copy->Wood==4 && Copy->Stone==1 && Copy->Fiber==7);
            Open(0);Gear=Blade;Blocking=true;Grace=3; Invite();Data->Look.Pitch=6;Data->Look.Yaw-=19;MessageTime=0;
            break;
        }
        case 3:Shot(TEXT("Guard"));break;
        case 4:Blocking=false;Gear=Bow;Charge=.9f;Drawing=true;break;
        case 5:Shot(TEXT("Draw"));break;
        case 6:Drawing=false;Charge=0;Equipped=false;Data->Look.Pitch=-15;break;
        case 7:Shot(TEXT("Build"));break;
        case 8:
        {
            for(int I=0;I<Herd.Num();I++){Stow(I);Herd[I].Wait=60;}
            for(int X=30;X<55;X++)for(int Y=57;Y<73;Y++)Cells[Index(X,Y,47)]=Meadow;
            Data->Feet=FVector(37.5,64.5,48);
            FVector Point(41,64.5,48);
            auto& Rex=Herd[7];
            bool Ready=false;
            for(Point.X=43;Point.X>37.9;Point.X-=.05)
            {
                if(!Fit(7,Point,180,true))break;
                Ready=true;
            }
            Health=100;Recoil=0;Blocking=true;Raise=1;Grace=0;Rex.Windup=.01f;Rex.Bite=0;
            Data->Look=FRotator::ZeroRotator;
            Hunt(7,.04f);
            bool Front=Recoil==1 && Health==100;
            Data->Look.Yaw=180;
            Grace=0;Rex.Windup=.01f;Rex.Bite=0;
            Hunt(7,.04f);
            UE_LOG(LogTemp,Display,TEXT("FORGE ready=%d front=%d rear=%d HP=%.1f"),Ready,Front,Health==80,Health);
            FPlatformMisc::RequestExit(false);break;
        }
        }
        Elapsed=0;
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("ValeCombat")))
    {
        auto& Rex=Herd[7];
        switch(TestPhase++)
        {
        case 0:
            SwitchMode(); Invite(); Data->Look.Pitch=7; MessageTime=0;
            break;
        case 1:Shot(TEXT("Survive"));break;
        case 2:
        {
            for(int I=0;I<Herd.Num();I++){Stow(I);Herd[I].Wait=60;}
            for(int X=30;X<55;X++)for(int Y=57;Y<73;Y++)Cells[Index(X,Y,47)]=Meadow;
            Data->Feet=FVector(37.5,64.5,48);
            FVector AtStart(46,64.5,48);
            Grace=0;
            bool Ready=Fit(7,AtStart,180,true);
            UE_LOG(LogTemp,Display,TEXT("COMBAT ready=%d"),Ready);
            break;
        }
        case 3:
            UE_LOG(LogTemp,Display,TEXT("COMBAT chase=%d x=%.2f"),Rex.Pos.X<45,Rex.Pos.X);
            break;
        case 4:Open(1);UE_LOG(LogTemp,Display,TEXT("COMBAT bitten=%.1f"),Health);break;
        case 5:
        {
            UE_LOG(LogTemp,Display,TEXT("COMBAT paused=%.1f"),Health);
            Open(0);
            Health=1; Grace=0;Rex.Windup=.01f;Rex.Bite=0;
            Hunt(7,.04f);
            UE_LOG(LogTemp,Display,TEXT("COMBAT respawn=%d"),Health==100 && Grace==8);
            Data->Feet=FVector(37.5,64.5,48);
            FVector Point(42,64.5,48),Impact;
            Fit(7,Point,180,true);
            FVector Eye=Data->Feet+FVector(0,0,1.61),End=Rex.Bounds.GetCenter();
            Grace=0;
            for(int Z=48;Z<56;Z++)Cells[Index(38,64,Z)]=Brick;
            Strike(Eye,End,0,Impact,60);
            Rex.Windup=.01f;Rex.Bite=0;Hunt(7,.04f);
            bool Wall=Rex.Health==420 && Health==100;
            for(int Z=48;Z<56;Z++)Cells[Index(38,64,Z)]=Air;
            Strike(Eye,End,.32,Impact,35);
            bool Sword=Rex.Health==385;
            Strike(Eye,End,.09,Impact,25);
            bool Spear=Rex.Health==360;
            Data->Look=(End-Eye).Rotation(); Charge=1; Shoot();
            for(int I=0;I<10;I++)FlyArrows(.025f);
            bool ArrowHit=Rex.Health==300;
            Strike(Eye,End,.32,Impact,35);
            for(int I=0;I<8;I++)Strike(Eye,End,.32,Impact,35);
            bool Down=Rex.Pos.Z<0 && Data->Shards==6;
            SwitchMode();
            Fit(7,Point,180,true);
            Strike(Eye,End,.32,Impact,35);
            bool HurtWild=!Survival && Rex.Health>0 && Rex.Health<420 && TargetTime>0 && Rex.Alert<=0;
            FightTick(3.f);
            bool Expired=TargetTime<=0;
            for(int I=0;I<12 && Rex.Pos.Z>=0;I++)Strike(Eye,End,.32,Impact,35);
            UE_LOG(LogTemp,Display,TEXT("COMBAT wall=%d sword=%d spear=%d bow=%d down=%d peaceful=%d exploreHit=%d exploreDown=%d"),Wall,Sword,Spear,ArrowHit,Down,!Survival && Health==100,HurtWild && Expired,Rex.Pos.Z<0);
            FPlatformMisc::RequestExit(false);
            break;
        }
        }
        Elapsed=0;
        return;
    }
    if(WorldSeed)
    {
        if(TestPhase==0)
        {
            UE_LOG(LogTemp,Display,TEXT("VALE TRIP seed=%d spawn=%.1f"),WorldSeed,Data->Feet.Z);
            uint32 Original=FCrc::MemCrc32(Cells.GetData(),Cells.Num());
            Cells.Reset();
            Cells.SetNumZeroed(Size*Size*Height);
            Wilderness();
            UE_LOG(LogTemp,Display,TEXT("VALE REPLAY identical=%d"),Original==FCrc::MemCrc32(Cells.GetData(),Cells.Num()));
            Data->Feet.Z+=14;
            Data->Look.Pitch=-25;
            Data->Flying=true;
            TestPhase++;
            Elapsed=0;
        }
        else if(TestPhase==1)
        {
            Shot(TEXT("NewWorld"));
            Elapsed=0; TestPhase++;
        }
        else FPlatformMisc::RequestExit(false);
        return;
    }
    switch(TestPhase++)
    {
    case 0: Shot(TEXT("Valley"));break;
    case 1:
    {
        Data->Look.Pitch=-89;
        Aim();
        auto P=Target;
        auto Orig=At(P);
        bool Broken=Use(false) && !At(P);
        Aim();
        bool Placed=Use(true) && At(P)==Data->Bar[Data->Slot];
        Change(P,Orig);
        FVector Start=Data->Feet;
        Move(.03f,FVector(4,0,0),true);
        bool Moved=Data->Feet.X>Start.X && Data->Feet.Z>Start.Z;
        Data->Feet=Start; Speed=FVector::ZeroVector;
        TArray<uint8> Bytes;
        UGameplayStatics::SaveGameToMemory(Data,Bytes);
        auto* Copy=Cast<UValeSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
        bool Loaded=Copy && Copy->Changes.Num()==Data->Changes.Num() && Copy->Bar==Data->Bar;
        UE_LOG(LogTemp,Display,TEXT("VALE TEST break=%d place=%d jumpMove=%d save=%d"),Broken,Placed,Moved,Loaded);
        Data->Look.Pitch=-12;
        Open(1);break;
    }
    case 2:Shot(TEXT("Library"));break;
    case 3:Open(2);Prompt=TEXT("blue space pilot");Generate(Prompt);break;
    case 4:Shot(TEXT("Scout"));break;
    case 5:Open(0);Mood=1;Lighting();Data->Flying=true;Data->Feet=FVector(41,59,23);Data->Look=FRotator(-15,8,0);break;
    case 6:Shot(TEXT("Dusk"));break;
    case 7:Data->Look=FRotator(-23,-9,0);Data->Feet=FVector(24,70,36);Mood=0;Lighting();break;
    case 8:Shot(TEXT("Overlook"));break;
    case 9:
        Data->Feet=Home+FVector(0,0,3);
        Data->Look=FRotator(-10,30,0);
        Invite();
        break;
    case 10:Shot(TEXT("Guest"));break;
    case 11:
        // Report the voice assets for the active families.
        for(int I=0;I<10;I++)
        {
            if(!Voices[I] || Herd[I].Pos.Z<0)continue;
            UE_LOG(LogTemp,Display,TEXT("VALE FAMILY kind=%d variant=%d duration=%.2f"),I,Herd[I].Variant,Voices[I]->Duration);
        }
        Data->Feet=FVector(-530,-530,44);
        Data->Look=FRotator(-24,43,0);
        SetActorLocation(Data->Feet*100);
        break;
    case 12:
        UE_LOG(LogTemp,Display,TEXT("VALE EDGE cell=%d,%d, pending=%d"),LastCell.X,LastCell.Y,Work.Num());
        Shot(TEXT("Frontier"));break;
    case 13:Open(3);SeedEntry=TEXT("72465");break;
    case 14:Shot(TEXT("Seeds"));break;
    case 15:
    {
        Open(0);
        Data->Feet=Home; Data->Look=FRotator::ZeroRotator;
        Data->Flying=false;
        SetActorLocation(Home*100);
        Equipped=true;Gear=Pick;
        FIntVector TestCell(38,64,9);
        Target=TestCell;Adjacent=Target-FIntVector(1,0,0); Aiming=true;
        for(int I=0;I<3;I++)Change(Target+FIntVector(I,0,0),Granite);
        for(int I=0;I<4;I++)ToolAction();
        bool Mined=!At(Target)&&!At(Target+FIntVector(1,0,0))&&!At(Target+FIntVector(2,0,0));
        Gear=Axe;
        for(int I=0;I<4;I++)Change(Target+FIntVector(0,0,I),Cedar);
        ToolAction();
        bool Chopped=!At(Target)&&!At(Target+FIntVector(0,0,3));
        Gear=Spade;
        for(int I=-1;I<=1;I++)Change(Target+FIntVector(0,I,0),Sand);
        ToolAction();
        bool Dug=!At(Target)&&!At(Target+FIntVector(0,-1,0))&&!At(Target+FIntVector(0,1,0));
        UE_LOG(LogTemp,Display,TEXT("TOOL TEST pick=%d axe=%d shovel=%d"),Mined,Chopped,Dug);
        Select(Practice);
        Adjacent={43,64,21};
        Change({43,64,20},Cedar);
        Change({43,64,19},Cedar);
        Change({43,64,18},Cedar);
        bool Placed=Use(true)&&At(Adjacent)==Practice;
        FVector Impact;
        Change({40,64,21},Brick);
        bool Shield=Strike(Home+FVector(0,0,1.5),Home+FVector(9,0,1.5),0,Impact)&&Hits==0 && Impact.X<=40;
        Change({40,64,21},Air);
        UE_LOG(LogTemp,Display,TEXT("RANGE TEST target=%d blocked=%d"),Placed,Shield);
        Gear=Bow;SetTray(2);Charge=1.f;Drawing=true;MessageTime=0;
        break;
    }
    case 16:Shot(TEXT("Archery"));break;
    case 17:Shoot();break;
    case 18:
        UE_LOG(LogTemp,Display,TEXT("ARROW TEST score=%d attached=%d collision failures=%d frames=%d"),Hits,Arrows.Num()>0 && Arrows[0].Stuck,Intersections,Samples);
        Gear=Pick;MessageTime=0;Data->Look.Pitch=-14;
        break;
    case 19:Shot(TEXT("Tools"));break;
    case 20:
        if(FParse::Param(FCommandLine::Get(),TEXT("ValeTrip")))LoadWorld(72465);
        else FPlatformMisc::RequestExit(false);
        break;
    }
    Elapsed=0;
}

