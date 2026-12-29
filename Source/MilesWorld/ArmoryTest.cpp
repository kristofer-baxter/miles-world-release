#include "StrikeMotion.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameViewportClient.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"

void AValePawn::PatrolTest()
{
    using namespace Vale;
    if(FScreenshotRequest::IsScreenshotRequested())return;
    static bool OK=true;
    static int Loot=0;
    const bool Film=FParse::Param(FCommandLine::Get(),TEXT("RecordArmory"));
    int N=TestPhase++;
    if(N==0){
        Open(0);Survival=false;Health=100;Loot=Data->Shards;
        for(int I=0;I<85;I++){Stow(I);Herd[I].Wait=I<53?120:0;}
        for(int X=25;X<=64;X++)for(int Y=45;Y<=85;Y++)for(int Z=33;Z<60;Z++)Cells[Index(X,Y,Z)]=Z==33?Meadow:Air;
        for(int Y=2;Y<=5;Y++)for(int X=1;X<=4;X++)Rebuild(X+Origin/Chunk,Y+Origin/Chunk);
        Data->Feet=FVector(37,64,36);Data->Flying=false;Data->Look=FRotator(-18,0,0);Stream(true);
        Data->Towns[0]=FIntVector(45,-26,34);Data->Towns[1]=FIntVector(45,154,34);
        Data->Season=FirstRaid+58;Data->Treaties=0;Data->Owners={1,2,0,0};
        for(int I=0;I<2;I++){
            Data->Population[I]=9;Data->Stages[I]=1;Data->Quarry[I]=6;Living[I]=true;
            Data->Built[I]=0;
        }
        Census=0;MessageTime=0;
        for(int I=0;I<int(Sfx::Total);I++)Effect(Sfx(I));
        Critter Sample;Sample.Kind=19;Sample.Variant=200;
        for(int Tier=0;Tier<=6;Tier++){
            Data->Quarry[0]=Tier;Sample.KitTier=PatrolTier(0);
            OK &= Sample.KitTier==Tier && Sample.MaxHealth()<100 && Sample.Armor()<45;
            for(int I=53;I<57;I++){
                PatrolGear Kit(Sample,I);
                OK &= Kit.Damage<(Kit.Weapon==Hammer?82:Kit.Weapon==Lance?25:Kit.Weapon==Bow?60:35);
            }
        }
        OK &= Sample.Absorb(100,FVector(3,0,0))<Sample.Absorb(100,FVector(-3,0,0));
        TArray<uint8> Bytes;UGameplayStatics::SaveGameToMemory(Data,Bytes);
        auto* Copy=Cast<UValeSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
        OK &= Copy && Copy->Quarry[0]==6;
    }
    if(N==105){
        FVector Goal;
        OK &= Skirmish(53,.001f,Goal);
        Data->Treaties=2;
        OK &= !Skirmish(53,.01f,Goal);
        Data->Treaties=0;
        UE_LOG(LogTemp,Display,TEXT("ARMORY setup=%d tier=%d"),int(OK),Herd[53].KitTier);
    }
    double T=FMath::Clamp((N-20)/360.,0.,1.);
    FVector Focus(45,64,35);
    double Angle=-.23+T*1.4;
    double Radius=14.-7.5*FMath::SmoothStep(0.,.37,T);
    FVector Eye=Focus+FVector(-Radius*FMath::Cos(Angle),Radius*FMath::Sin(Angle),1.0+5.*(1-FMath::SmoothStep(0.,.43,T))+2.*FMath::SmoothStep(.6,1.,T));
    Data->Feet=Eye-FVector(0,0,1.61);Data->Look=(Focus-Eye).Rotation();
    Forearm->SetVisibility(false);Held->SetVisibility(false);Guard->SetVisibility(false);Cord->SetVisibility(false);
    if(N%45==0)UE_LOG(LogTemp,Display,TEXT("ARMORY n=%d hp=%d,%d pos=%s rivals=%d pop=%d"),N,Herd[53].Health,Herd[61].Health,*Herd[53].Pos.ToString(),Herd[53].DuelTarget,Data->Population[0]+Data->Population[1]);
    if(N>=380){
        OK &= Health==100 && Threat<0 && Loot==Data->Shards && Data->Population[0]+Data->Population[1]<18;
        UE_LOG(LogTemp,Display,TEXT("ARMORY pass=%d hp=%.0f loot=%d"),int(OK),Health,Data->Shards-Loot);
        FPlatformMisc::RequestExit(false);return;
    }
    if(N<20)return;
    if(!Film){
        if(N==65 || N==134 || N==215)FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Armory%d.png"),N)),false,false);
        return;
    }
    static FString FramePath;
    if(N==20)UGameViewportClient::OnScreenshotCaptured().AddLambda([](int32 W,int32 H,const TArray<FColor>& Pixels){
        FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)Pixels.GetData(),Pixels.Num()*4),*FramePath);
    });
    FramePath=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Armory/%04d.raw"),N-20));
    FScreenshotRequest::RequestScreenshot(false);
}

void AValePawn::AnimationTest()
{
    using namespace Vale;
    if(FScreenshotRequest::IsScreenshotRequested())return;
    int N=TestPhase++;
    static int Seen[GearCount]={};
    static int HitCount=0;
    static double MaxRadius=0,Clearance=100;
    static int GripMask=0;
    static int WallStrikes=0;
    static double Travelled=0;
    static bool EdgeSafe=false;
    static double FaceDot=1.;
    if(N==1){
        for(int Beat=0;Beat<3;++Beat)for(bool Close:{false,true}){
            auto Rotation=[&](float Time){
                Blows::Pose P(Blows::Encode(Hammer,Beat,Time));
                return Close?P.FaceFirst(FRotator(-12+P.Pitch,P.Yaw,P.Roll)):
                    (FRotator(0,P.Twist,0).Quaternion()*P.WeaponRotation().Quaternion()).Rotator();
            };
            auto Shaft=[&](float T){return Rotation(T).RotateVector(FVector::UpVector);};
            FVector Travel=(Shaft(.01f)-Shaft(-.01f)).GetSafeNormal();
            FaceDot=FMath::Min(FaceDot,FVector::DotProduct(Travel,Rotation(0).Vector()));
        }
        UE_LOG(LogTemp,Display,TEXT("BLOW minimum maul face alignment %.4f"),FaceDot);
    }
    if(N>20 && !Third && N!=474){
        FMinimalViewInfo View;
        CalcCamera(0,View);
        if(auto* Section=Held->GetProcMeshSection(0)){
            for(const auto& Vertex:Section->ProcVertexBuffer){
                FVector World=Held->GetComponentTransform().TransformPosition(Vertex.Position);
                MaxRadius=FMath::Max(MaxRadius,(View.TransformWorldToFirstPerson(World,false)-View.Location).Size());
            }
        }
        // Measure the entire transformed glove and sleeve against the head
        // in tool space, including the maximum extension of the thrust.
        if(HeavyGrip() && Pending && StrikeLead>0 && Guard->IsVisible()){
            if(auto* Sleeve=Guard->GetProcMeshSection(0)){
                GripMask|=Gear==Hammer?1:2;
                for(const auto& V:Sleeve->ProcVertexBuffer){
                    FVector Point=Guard->GetComponentTransform().TransformPosition(V.Position);
                    double Along=Held->GetComponentTransform().InverseTransformPosition(Point).Z;
                    Clearance=FMath::Min(Clearance,(Gear==Hammer?34.:49.6)-Along);
                }
            }
        }
        if(N>485 && Pending && StrikeLead>0)WallStrikes|=1<<ChainIndex;
    }
    static int PreviousHP=0;
    if(!N){
        Open(0);Survival=true;Data->Made=(1<<Plans)-1;Equipped=true;Gear=Blade;
        for(int I=0;I<44;I++){Stow(I);Herd[I].Wait=120;}
        for(int X=27;X<=57;X++)for(int Y=51;Y<=77;Y++)for(int Z=33;Z<49;Z++)Cells[Index(X,Y,Z)]=Z==33?Meadow:Air;
        for(int Y=3;Y<=4;Y++)for(int X=1;X<=3;X++)Rebuild(X+Origin/Chunk,Y+Origin/Chunk);
        Data->Feet=FVector(38.5,64.5,34.001);Data->Look=FRotator(-9,0,0);
        Stream(true);MessageTime=0;
        Cells[Index(39,64,33)]=Air;
        Lunge(-1,FVector::ForwardVector,1.);
        EdgeSafe=Data->Feet.X<39 && Data->Feet.X>38.8;
        Data->Feet.X=38.5;
        Cells[Index(39,64,33)]=Meadow;
        auto& Dummy=Herd[1];Dummy.Kind=1;Dummy.Variant=200;Dummy.Scale=1.2f;Dummy.SiegeBoost=34;Dummy.Health=PreviousHP=Dummy.MaxHealth();
        Species(1,200,1);FVector Spot(40.43,64.5,34);
        bool Placed=Fit(1,Spot,180,true);Dummy.Goal=Spot;Dummy.Wait=90;
        for(int J=0;J<3;J++){
            Wildlife[3+J]->SetWorldLocationAndRotation(Spot*100,FRotator(0,180,0));
            Wildlife[3+J]->SetVisibility(Placed);
        }
        CaughtUntil.Add(1,MachineClock+60);
    }
    if(N==99)Data->Feet.X=37.0;
    if(N==177){Travelled=Data->Feet.X-37.;Data->Feet.X=38.5;}
    if(N==99 || N==177 || N==305 || N==373){
        Gear=N==99?Lance:N==177?Hammer:N==305?Bow:Blade;
        Third=N==373;Data->Look.Pitch=Gear==Bow?-24:Gear==Lance?-19:-9;
        Pending=false;Delay=0;CancelMelee();
    }
    if(Pending && StrikeLead>0)Seen[Gear]|=1<<ChainIndex;
    if(N<795 && Herd[1].Health<PreviousHP){
        HitCount++;PreviousHP=Herd[1].Health;
        UE_LOG(LogTemp,Display,TEXT("BLOW hit frame=%d gear=%d combo=%d hp=%d"),N,Gear,ChainIndex,PreviousHP);
    }
    // Back the player up against the collision margin and thrust into a solid wall.
    if(N==473){
        Third=false;Gear=Lance;Data->Look=FRotator::ZeroRotator;
        Data->Feet.X=38.699;
        for(int Y=62;Y<=66;Y++)for(int Z=34;Z<=37;Z++)Cells[Index(39,Y,Z)]=Granite;
        Rebuild((39+Origin)/Chunk,(64+Origin)/Chunk);
        Rebuild((39+Origin)/Chunk,(63+Origin)/Chunk);
        Delay=0;Pending=false;CancelMelee();
    }
    static double WallX=0;
    if(N==542){
        WallX=Data->Feet.X;
        Data->Feet=FVector(30.5,56.5,34.001);Data->Look=FRotator(4,82,0);
        Gear=Volley;Delay=0;Pending=false;CancelMelee();
    }
    if(N==595){
        Gear=Blade;Data->Feet=FVector(29.5,55.5,34.001);Data->Look=FRotator(-6,0,0);
        Delay=0;Pending=false;CancelMelee();
    }
    if(N==640)Third=true;
    if(N==677){
        Gear=Hammer;Data->Look.Yaw=62;Delay=0;Pending=false;CancelMelee();
    }
    static bool MagicOK=true;
    static int ShardsBefore=0;
    if(N==795){
        Third=false;Data->Feet=FVector(32.5,64.5,34.001);Data->Look=FRotator(-6,0,0);
        Data->Hour=22;Lighting();Health=66;Grace=10;Recovery=8;
        Delay=0;Pending=false;CancelMelee();
        Data->Made&=~(1<<StaffPlan);
        Data->Wood=3;Data->Gems=1;Data->Shards=3;
        SetGrid(StaffPlan);
        MagicOK=Locked(Staff) && Match()==StaffPlan;
        Craft(StaffPlan);
        MagicOK &= Gear==Staff && !Locked(Staff);
        ShardsBefore=Data->Shards;
        Herd[1].Health=65;
        Cells[Index(39,64,35)]=Air;
        Cells[Index(39,64,34)]=Air;
        Rebuild((39+Origin)/Chunk,(64+Origin)/Chunk);
        Rebuild((39+Origin)/Chunk,(63+Origin)/Chunk);
    }
    if(N==820 || N==841)ToolAction();
    if(N==829)MagicOK &= Herd[1].Health>0 && Herd[1].Health<65 && Health==66;
    if(N==850){
        UE_LOG(LogTemp,Display,TEXT("STAFF made=%d shards=%d hp=%.1f wear=%d"),int(MagicOK),Data->Shards-ShardsBefore,Health,Data->Wear.FindRef(Staff));
        MagicOK &= Data->Shards>ShardsBefore && Health==71 && Data->Wear.FindRef(Staff)==2;
        Health=99;ShardHeal();MagicOK &= Health==100;
        Health=55;Survival=false;ShardHeal();MagicOK &= Health==55;
        Select(Practice);MagicOK &= !Equipped && HeldBlock()==Practice;
    }
    if(N==852)Open(1);
    if(N==862)Open(16);
    if(N==872){Survival=true;Open(4);SetGrid(StaffPlan);}
    if(N>=882){
        UE_LOG(LogTemp,Display,TEXT("BLOW lunge=%.2f edge=%d wall=%.3f"),Travelled,int(EdgeSafe),WallX);
        UE_LOG(LogTemp,Display,TEXT("BLOW front grip clearance=%.2f mask=%d"),Clearance,GripMask);
        UE_LOG(LogTemp,Display,TEXT("BLOW radius=%.2f cm wall chain=%d"),MaxRadius,WallStrikes);
        UE_LOG(LogTemp,Display,TEXT("BLOW pass=%d hits=%d chains=%d/%d/%d"),int(FaceDot>.99 && MagicOK && GripMask==3 && Clearance>0 && EdgeSafe && Travelled>.75 && FMath::Abs(WallX-38.699)<.002 && Seen[Blade]==7 && Seen[Lance]==7 && Seen[Hammer]==7 && HitCount==13 && MaxRadius>0 && MaxRadius<29.9 && WallStrikes==7),HitCount,Seen[Blade],Seen[Lance],Seen[Hammer]);
        FPlatformMisc::RequestExit(false);return;
    }
    if(N>=473 && N<485)return;
    if(N<20 || !FParse::Param(FCommandLine::Get(),TEXT("RecordBlows")))return;
    static FString FramePath;
    if(N==20)UGameViewportClient::OnScreenshotCaptured().AddLambda([](int32 W,int32 H,const TArray<FColor>& Pixels){
        FFileHelper::SaveArrayToFile(TArrayView<const uint8>((const uint8*)Pixels.GetData(),Pixels.Num()*4),*FramePath);
    });
    FramePath=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Blows/%04d.raw"),N>=485?N-32:N-20));
    FScreenshotRequest::RequestScreenshot(false);
}
