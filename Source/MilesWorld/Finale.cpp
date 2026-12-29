#include "Vale.h"
#include "Talents.h"
#include "Components/PointLightComponent.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

bool AValePawn::WallBlocks(FVector From,FVector To) const
{
    if(WallTime<=0)return false;
    double A=FVector::DotProduct(From-WallPoint,WallNormal),B=FVector::DotProduct(To-WallPoint,WallNormal);
    if(A*B>0 || FMath::Abs(A-B)<.001)return false;
    auto Crossing=FMath::Lerp(From,To,A/(A-B));
    return FVector::Dist2D(Crossing,WallPoint)<3.5 && FMath::Abs(Crossing.Z-WallPoint.Z)<2.5;
}

bool AValePawn::FinishMove(int Enemy)
{
    if(!Survival){Tell(TEXT("Ultimates need Survive mode"));return false;}
    if(Data->TeamEnergy.FindRef(Partner)<100){Tell(TEXT("Fight together to fill the bond meter"));return false;}
    if(FinaleTime>0)return false;
    auto& Pet=Herd[44];
    const int Kind=Pet.Kind;
    bool Meteor=Partner==Talents::Crown;
    FVector Center=Enemy>=0?Herd[Enemy].Pos:Pet.Pos;
    const int Radius[]={7,6,6,7,9,6,8,11,9,14};
    const int Damage[]={163,148,100,0,98,90,202,244,165,152};
    TArray<int> Targets;
    for(int Id=0;Id<Herd.Num();Id++){
        if(!Rival(Id))continue;
        FVector Impact;
        auto Point=Herd[Id].Bounds.GetCenter();
        if(FVector::Dist(Center,Herd[Id].Pos)>Radius[Kind] || Strike(Pet.Bounds.GetCenter(),Point,0,Impact,0,true))continue;
        Targets.Add(Id);
    }
    if(Targets.IsEmpty() && Kind!=3 && Kind!=5){Tell(TEXT("No nearby enemies"));return false;}
    if(Kind==3 && Health>=100 && Pet.Health>=Pet.MaxHealth()){Tell(TEXT("Both at full health"));return false;}
    Data->TeamEnergy.Add(Partner,0);Dirty=true;
    if(Kind==3 || Kind==4){
        int Restore=Kind==3?999:42;
        Health=FMath::Min(100.f,Health+Restore);
        Pet.Health=FMath::Min(Pet.MaxHealth(),Pet.Health+Restore);
    }
    if(Kind==2)Grace=FMath::Max(Grace,5.f);
    if(Kind==5){
        WallNormal=FRotator(0,Data->Look.Yaw,0).Vector();
        if(Enemy>=0 && FVector::Dist2D(Center,Data->Feet)>.2)WallNormal=(Center-Data->Feet).GetSafeNormal2D();
        WallPoint=Data->Feet+WallNormal*FMath::Clamp(FVector::Dist2D(Center,Data->Feet)*.45,.35,2.5);
        WallTime=8;
        if(!Rampart){
            Rampart=NewObject<UProceduralMeshComponent>(this);
            Rampart->SetCollisionEnabled(ECollisionEnabled::NoCollision);Rampart->RegisterComponent();
            Vale::Mesh Wall;
            for(int J=-8;J<=8;J++){
                Wall.Box(FVector(0,J*40,50),FVector(13,19,50),FColor(51,106,155,70));
                Wall.Box(FVector(0,J*40,101),FVector(14,19,3),FColor(73,242,255,255));
                if(J%2==0)Wall.Box(FVector(0,J*40,130),FVector(9,7,29),FColor(255,170,30,174));
            }
            Wall.Finish(Rampart,0,Land);
        }
        Rampart->SetVisibility(true);Rampart->SetWorldLocationAndRotation(WallPoint*100,WallNormal.Rotation());
    }
    for(int Id:Targets){
        auto& Foe=Herd[Id];
        if(Kind==8 || Kind==1 || Kind==9){
            float& Until=CaughtUntil.FindOrAdd(Id);
            Until=FMath::Max(Until,MachineClock+(Kind==8?4.f:2.f));
            Foe.Windup=0;
        }
        if(Kind==8 || Kind==2 || Kind==1 || Kind==4 || Kind==7 || Kind==5){
            FVector Dir=(Foe.Pos-Pet.Pos).GetSafeNormal2D();
            for(int J=0;J<10;J++)if(!Advance(Id,Foe.Pos+Dir*.28,Foe.Turn))break;
        }
        if(Kind==9 || Meteor)Burst(FIntVector(Foe.Pos),Meteor?Vale::Ruby:Vale::Frost,false);
        if(Damage[Kind])TrapHit(Id,Meteor?Foe.Health:Damage[Kind]+3*Rank(Partner));
    }
    FinaleEffects(Meteor?10:Kind,Center);
    Earn(22);Tell(Talents::Ultimate(Partner),2.1f);
    return true;
}

void AValePawn::FinaleEffects(int SpeciesId,FVector Where)
{
    if(!FinaleMesh){
        FinaleMesh=NewObject<UProceduralMeshComponent>(this);
        FinaleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);FinaleMesh->SetCastShadow(false);FinaleMesh->RegisterComponent();
        FinaleLight=NewObject<UPointLightComponent>(this);
        FinaleLight->SetCastShadows(false);FinaleLight->SetAttenuationRadius(1250);FinaleLight->RegisterComponent();
    }
    const FColor Colors[]={FColor(255,68,5),FColor(201,133,50),FColor(98,254,165),FColor(81,247,130),
        FColor(19,147,253),FColor(56,238,255),FColor(255,173,19),FColor(255,84,13),
        FColor(130,223,255),FColor(179,162,255),FColor(255,39,63)};
    auto Color=Colors[SpeciesId];
    FinaleTime=1.85f;
    FinaleLight->SetWorldLocation(Where*100+FVector(0,0,160));FinaleLight->SetLightColor(FLinearColor::FromSRGBColor(Color));
    FVector Path=Where-Data->Feet;
    float Heading=Path.Size2D()>1?Path.Rotation().Yaw:Data->Look.Yaw;
    FinaleMesh->SetWorldLocationAndRotation(Where*100,FRotator(0,Heading,0));
    Vale::Mesh Pieces;
    FinaleOffsets.Reset();
    FRandomStream R(Partner*19+31);
    auto Part=[&](FVector Start,FVector End,FVector Half,FColor Tint){
        if(SpeciesId==0){
            // Keep the fiery pack in front of the camera for point-blank fights.
            Start.X=FMath::Max(Start.X,140.-Path.Size2D()*100);
            End.X=FMath::Max(End.X,Start.X+240.);
        }
        Pieces.Box(Start,Half,Tint);FinaleOffsets.Add(End-Start);
    };
    for(int J=0;J<1200;J++){
        double A=J*2.399963;
        FVector Axis(FMath::Cos(A),FMath::Sin(A),0);
        double Radius=R.FRandRange(280,780);
        FVector Start=Axis*R.FRandRange(14,70)+FVector(0,0,24);
        FVector End=Axis*Radius+FVector(0,0,R.FRandRange(12,110));
        FVector Half(R.FRandRange(2,7));
        if(SpeciesId==9 || SpeciesId==10){
            double Angle=(J%7)*2*PI/7;
            End=FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*((J%7)*60.)+R.VRand()*30;
            Start=End+FVector(SpeciesId==10?490:0,0,1400+J%140*5);
            if(SpeciesId==9){Start.X+=60*FMath::Sin(J*.17);Half.Z=18;}
        }else if(SpeciesId==0){
            Start=FVector(-540,J%3*160-160,42)+R.VRand()*33;
            End=Start+FVector(720+(J%170)*3,0,R.FRandRange(-30,50));
        }else if(SpeciesId==3 || SpeciesId==2 || SpeciesId==4){
            Start=Axis*R.FRandRange(80,250);
            End=Start+FVector(-Start.Y,Start.X,R.FRandRange(100,480));
        }else if(SpeciesId==8 || SpeciesId==6 || SpeciesId==5){
            End.Z=R.FRandRange(30,180);Half.Z=R.FRandRange(8,32);
        }else if(SpeciesId==7){End.Z=R.FRandRange(8,39);Half*=1.45;}
        Part(Start,End,Half,J%5?Color:FColor(255,233,143));
    }
    if(SpeciesId==0)for(int J=-1;J<=1;J++){
        FVector O(-540,160*J,52);
        auto Fox=[&](FVector P,FVector E){Part(O+P,O+P+FVector(1180,0,0),E,Color);};
        Fox({0,0,0},{47,18,18});Fox({53,0,22},{24,22,24});Fox({-62,0,18},{30,12,12});
        for(int Side:{-1,1}){
            Fox({48,Side*15.,53},{7,7,11});
            for(int Leg:{-1,1})Fox({Leg*34.,Side*12.,-27},{9,7,14});
        }
    }
    Pieces.Finish(FinaleMesh,0,Land);FinaleVertices=MoveTemp(Pieces.Vertices);
    FinaleMesh->SetVisibility(true);
    auto* Wave=NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(24000);Wave->NumChannels=1;Wave->Duration=1.45f;
    TArray<int16> Samples;float Noise=0;
    for(int J=0;J<34800;J++){
        double T=J/24000.;
        Noise=.91f*Noise+R.FRandRange(-.09,.09);
        double Pulse=FMath::Sin((100+SpeciesId*12)*2*PI*T/(1+T*2.2));
        Samples.Add(int16((Pulse*12500+Noise*13800)*FMath::Min(1.,T*90)*FMath::Exp(-T*4)));
    }
    Wave->QueueAudio((const uint8*)Samples.GetData(),Samples.Num()*2);
    UGameplayStatics::PlaySound2D(this,Wave);
}

void AValePawn::FinaleTick(float Dt)
{
    if(WallTime>0 && (WallTime-=Dt)<=0)Rampart->SetVisibility(false);
    if(FinaleTime<=0)return;
    FinaleTime=FMath::Max(0.f,FinaleTime-Dt);
    FinaleLight->SetIntensity(8500*FMath::Min(1.f,FinaleTime)*FinaleTime/1.85f);
    if(!FinaleTime){FinaleMesh->SetVisibility(false);return;}
    auto Vertices=FinaleVertices;
    double T=1-FinaleTime/1.85;
    for(int J=0;J<FinaleOffsets.Num();J++){
        double F=FMath::Clamp((T-(J%17)*.011)*1.38,0.,1.);
        FVector Shift=FinaleOffsets[J]*(1-FMath::Square(1-F));
        Shift.Z+=F*(1-F)*230-FMath::Pow(F,6.)*180;
        for(int K=0;K<24;K++)Vertices[J*24+K]+=Shift;
    }
    FinaleMesh->UpdateMeshSection(0,Vertices,{},{},{},{});
}
