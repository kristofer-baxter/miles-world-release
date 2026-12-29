#include "Vale.h"
#include "ProceduralMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Kismet/GameplayStatics.h"

namespace Bastion {
FIntVector Cell(FVector V){return {FMath::FloorToInt32(V.X),FMath::FloorToInt32(V.Y),FMath::FloorToInt32(V.Z)};}
FVector Axis(int Side){return FRotator(0,90*(Side%4),0).Vector();}
}

void AValePawn::WarHorn(){
    // A single distant brass call, with a breath attack and a short valley echo.
    constexpr int Rate=24000;
    TArray<int16> PCM;PCM.SetNumZeroed(Rate*2);
    FRandomStream Air(920+WaveNo);
    double Angle=0;
    for(int J=0;J<Rate*3/2;J++){
        double T=double(J)/Rate;
        Angle+=2*PI*(WaveNo==Vale::Trials[SiegeId].Waves?87.:106.)*(1-.09*FMath::Exp(-14*T)+.005*FMath::Sin(24*T))/Rate;
        double Gain=FMath::SmoothStep(0.,.14,T)*(1-FMath::SmoothStep(.81,1.5,T));
        double Buzz=FMath::Sin(Angle)+.62*FMath::Sin(2*Angle)+.38*FMath::Sin(3*Angle)+.15*FMath::Sin(5*Angle);
        int16 V=int16(6700*Gain*(Buzz+.045*Air.FRandRange(-1,1)));
        PCM[J]+=V;PCM[J+9360]+=V/4;
    }
    auto* Wave=NewObject<USoundWaveProcedural>();
    Wave->SetSampleRate(Rate);Wave->NumChannels=1;Wave->Duration=2;
    Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*2);
    if(auto* Clip=UGameplayStatics::SpawnSound2D(this,Wave))Clip->StopDelayed(2.05f);
}

void AValePawn::MendHeart(FVector Feet){
    if(SiegeId<0 || Menu || HeartHP<=0 || HeartHP>=100 || FVector::Dist(Feet,Fort)>3)return;
    if(Visiting){CampAction(Request::Mend,FIntVector::ZeroValue,0);return;}
    if(!Patches || RepairWait>0)return;
    HeartHP=FMath::Min(100,HeartHP+28);--Patches;RepairWait=8;++FortRepairs;
    Tell(FString::Printf(TEXT("Scout %d repaired the Heart"),ActingScout+1),1.2f);
    Sound(true,Vale::Copper);Burst(Bastion::Cell(Fort),Vale::Mint,true);
}
bool AValePawn::RepairTrap(FIntVector Q){
    if(!BrokenTraps.Remove(Q))return false;
    Burst(Q,Vale::Mint,true);Sound(true,Vale::Copper);return true;
}
void AValePawn::HitHeart(int Amount){
    if(HeartHP<=0 || Menu || Visiting)return;
    HeartHP=FMath::Max(0,HeartHP-Amount*(100+10*SiegeBoost())/100);HeartFlash=.65f;
    Burst(Bastion::Cell(Fort),Vale::Ruby,false);Sound(false,Vale::Granite);
    if(!HeartHP)FinishRun(false);
}

void AValePawn::WeakenWall(FIntVector Q){
    using namespace Vale;
    int B=At(Q);
    if(!B || B==Water || Q.Z<=Bottom || Q==Bastion::Cell(Fort)-FIntVector(0,0,1) ||
       B==Hatch || B==Reliquary || InFlight(Q) || RotorOwners.Contains(Q))return;
    if(B>=LaserBlock && !BrokenTraps.Contains(Q)){
        BrokenTraps.Add(Q);Burst(Q,Ruby,false);return;
    }
    if(B==Bed || B==BedEnd){
        FIntVector Pair=Q+FIntVector(B==Bed?1:-1,0,0);
        if(At(Pair)==(B==Bed?BedEnd:Bed))Change(Pair,Air);
    }
    Burst(Q,B,false);Change(Q,Air);
}

// The formation leader is a siege beast. The next ranks change with the wave.
int AValePawn::RaidRole(int I)const{
    if(I==43)return 0;
    if(I==38)return 1;
    if(I==39)return 2;
    if(I==40)return WaveNo>=2?3:0;
    if(I==41)return 4;
    return 5;
}
FVector AValePawn::RaidPoint(int I)const{
    FVector Out=Bastion::Axis(RaidSide);
    FVector Across(-Out.Y,Out.X,0);
    int Rank=I-38;
    if(Pincer() && Rank>=0 && Rank<5){
        // Ram and climber press the front while the blast and digger split the defense.
        constexpr int Lane[]={0,0,1,2,3};
        FVector Side=Bastion::Axis(RaidSide+Lane[Rank]);
        FVector Cross(-Side.Y,Side.X,0);
        return Fort+Side*(Rank==0?11.:Rank==1?14.:12.)+Cross*(Rank==0?-1.8:Rank==1?1.8:0.);
    }
    if(Rank==4 || Rank==5)Out=-Out;
    return Fort+Out*(14+Rank%2*2)+Across*((Rank%4-1.5)*2.7);
}

void AValePawn::RaidOrder(int I,float Dt,bool& Chasing){
    using namespace Vale;
    auto& C=Herd[I];
    auto& R=Raiders[I-38];
    int Duty=C.Kind==12?4:RaidRole(I);
    if(Duty==0 || C.Pos.Z<0 || Menu || CaughtUntil.FindRef(I)>MachineClock)return;
    FVector Gap=Fort-C.Pos;
    double Dist=Gap.Size2D();
    auto Core=Bastion::Cell(Fort);
    auto Here=Bastion::Cell(C.Pos+FVector(0,0,.1));
    auto Up=FIntVector(0,0,1);
    auto Warn=[&](int Code,FVector Point,float Remaining){
        if(BreachLeft<=0 || Remaining<=BreachLeft+.06f){
            BreachKind=Code;BreachAt=Point;BreachLeft=FMath::Max(.06f,Remaining);
        }
    };
    // Suppress the ordinary chase only for the ranks assigned to the fort.
    Chasing=true;C.Windup=0;C.Detour=0;C.Goal=Fort;
    if(R.HP>C.Health){
        // An arrow or a working trap buys a little time to patch the breach.
        if(Pincer()){
            // A hit can interrupt the approach, but chip damage cannot lock the attack forever.
            if(R.HP-C.Health>=25){
                R.Work=FMath::Max(0.f,R.Work-.25f);
                if(R.StrikeIn>.85f)R.StrikeIn=FMath::Min(1.25f,R.StrikeIn+.12f);
            }
        }else{
            R.Work=FMath::Max(0.f,R.Work-.55f);R.StrikeIn=FMath::Max(1.1f,R.StrikeIn);
        }
    }
    R.HP=C.Health;
    FVector Impact;
    bool Clear=!Strike(C.Pos+FVector(0,0,1.1),Fort+FVector(0,0,.65),0,Impact,0,true);
    if(Dist<2.35 && FMath::Abs(Gap.Z)<2.25 && Clear){
        C.Goal=C.Pos;
        R.StrikeIn-=Dt;
        // Give the team one readable threat at a time when several land together.
        if(Pincer() && HeartFlash>0)R.StrikeIn=FMath::Max(R.StrikeIn,HeartFlash+.2f);
        if(R.StrikeIn<=0){
            HitHeart(Duty==4?23:Duty==1?15:9);
            R.StrikeIn=Duty==1?2.9f:2.35f;
            if(Duty==4){Burst(Here,Ruby,false);Stow(I);C.Wait=4;return;}
        }
        Warn(6,C.Pos,R.StrikeIn);
        return;
    }
    R.StrikeIn=Pincer()?1.25f:1.6f;
    if(Duty==3 && Dist<=7 && Dist>1 && !R.Burrowed && FMath::Abs(Gap.Z)<3){
        // Cut a two-block-high gallery below the wall, then open the exit.
        C.Goal=C.Pos;R.Work+=Dt;
        Warn(3,C.Pos,2.8f-R.Work);
        if(R.Work<2.8f)return;
        R.Work=0;R.Burrowed=true;
        FIntVector Axis=FMath::Abs(Gap.X)>FMath::Abs(Gap.Y)?FIntVector(Gap.X>0?1:-1,0,0):FIntVector(0,Gap.Y>0?1:-1,0);
        int Length=FMath::Clamp(FMath::Abs((Core.X-Here.X)*Axis.X+(Core.Y-Here.Y)*Axis.Y)-1,1,6);
        for(int N=0;N<=Length;N++){
            auto Column=Here+Axis*N;
            for(int Z=Core.Z-3;Z<=(N==0 || N==Length?Core.Z+1:Core.Z-1);Z++)WeakenWall({Column.X,Column.Y,Z});
        }
        Sound(false,Granite);
        R.Wall=FIntVector(Here.X,Here.Y,Core.Z)+Axis*Length;
        FVector Below(Here.X+.5,Here.Y+.5,Core.Z-3.);
        if(!At({Here.X,Here.Y,Core.Z-4}))Change({Here.X,Here.Y,Core.Z-4},Loam);
        if(Fit(I,Below,float(FVector(Axis).Rotation().Yaw),true))R.Reroute=4;
        return;
    }
    if(Duty==3 && R.Reroute>0){
        R.Reroute-=Dt;
        FVector Exit=FVector(R.Wall)+FVector(.5,.5,0);
        C.Goal=Exit;
        if(FVector::Dist2D(C.Pos,Exit)<.45 || R.Reroute<=0){
            auto Plug=R.Wall-Up;
            if(!At(Plug) && FreeCell(Plug))Change(Plug,Loam);
            if(Fit(I,Exit,C.Turn,true)){
                Burst(Plug,Loam,false);C.Rising=1.1f;R.Reroute=0;C.Goal=C.Pos;
                if(Test)UE_LOG(LogTemp,Display,TEXT("FORT digger emerged"));
            }else if(R.Reroute<=0){Stow(I);C.Wait=2;}
        }else Warn(3,Exit,FMath::Max(.1f,float(FVector::Dist2D(C.Pos,Exit)/5)));
        return;
    }
    if(Duty==2 && Gap.Z< -1.9 && Dist<3.8){
        FVector Down=C.Pos+Gap.GetSafeNormal2D()*1.25;
        Down.Z=Fort.Z;
        if(Fit(I,Down,C.Turn,true)){Burst(Here,Granite,false);return;}
    }
    if(Dist>10 || (Clear && Dist<3 && FMath::Abs(Gap.Z)<2))return;
    // Test several lines through the wall. Prefer an opening or weaker material.
    FVector Forward=Gap.GetSafeNormal2D(),Side(-Forward.Y,Forward.X,0);
    FIntVector Obstacle(0,0,-999);double Best=1.e6;
    for(int Lane=-2;Lane<=2;Lane++){
        auto Q=Bastion::Cell(C.Pos+Forward*1.12+Side*Lane+FVector(0,0,.1));
        if(Q.X==Core.X && Q.Y==Core.Y && Q.Z<Core.Z)continue;
        int B=At(Q),Top=At(Q+Up);
        double Cost=FMath::Abs(Lane)*1.2+(B?Hardness(B):0)+(Top?Hardness(Top):0);
        if(Duty!=5 && Lane)continue;
        if(Cost<Best){
            Best=Cost;Obstacle=Top && !B?Q+Up:Q;
            if(Lane)C.Goal=FVector(Q)+FVector(.5,.5,0);
        }
    }
    if(Obstacle.Z<Bottom || !At(Obstacle) || At(Obstacle)==Water){
        if(!Clear && FVector::Dist2D(Impact,C.Pos)<2.25)Obstacle=Bastion::Cell(Impact+Forward*.02);
        else {R.Work=0;return;}
    }
    if(!At(Obstacle) || At(Obstacle)==Water || FVector::Dist2D(FVector(Obstacle)+FVector(.5),C.Pos)>2.4)return;
    if(Duty==2){
        FVector Ledge(Obstacle.X+.5,Obstacle.Y+.5,Here.Z+2.);
        for(int Z=2;Z<=4;Z++){
            Ledge.Z=Here.Z+Z;
            if(!Fit(I,Ledge,C.Turn,false))continue;
            C.Goal=C.Pos;R.Work+=Dt;Warn(2,Ledge,1.55f-R.Work);
            if(R.Work>=1.55f){
                Fit(I,Ledge,C.Turn,true);R.Work=0;Burst(Obstacle,Granite,false);C.Goal=C.Pos;
            }
            return;
        }
    }
    if(R.Wall!=Obstacle){R.Wall=Obstacle;R.Work=0;}
    C.Goal=C.Pos;
    float Time=Duty==4?2.6f:Duty==1?3.2f:4.6f;
    Time+=FMath::Clamp(Hardness(At(Obstacle))*.14f,0.f,1.5f);
    if(WaveNo==1)Time+=2;
    if(Pincer())Time*=.88f;
    R.Work+=Dt;Warn(Duty,FVector(Obstacle)+FVector(.5),Time-R.Work);
    if(R.Work<Time)return;
    R.Work=0;
    WeakenWall(Obstacle);
    if(Duty==1)WeakenWall(Obstacle+Up);
    if(Duty==4){
        for(auto Offset:MachineAxes)WeakenWall(Obstacle+Offset);
        Burst(Obstacle,Ruby,false);Stow(I);C.Wait=4;
    }
    Sound(false,Granite);
}

void AValePawn::FortVisuals(float Dt){
    using namespace Vale;
    HeartBeat+=Dt;
    if(!HeartArt){
        auto Part=[&](){
            auto* Piece=NewObject<UProceduralMeshComponent>(this);
            Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Piece->SetCastShadow(false);Piece->RegisterComponent();return Piece;
        };
        HeartArt=Part();SiegeMarks=Part();
        auto* Hearth=NewObject<UPointLightComponent>(this);
        Hearth->SetupAttachment(HeartArt);
        Hearth->SetCastShadows(false);
        Hearth->SetLightColor(FLinearColor(1.f,.48f,.19f));
        Hearth->SetAttenuationRadius(680);
        Hearth->SetIntensity(720);
        Hearth->RegisterComponent();
        Mesh Jewel,Marks;
        const int Width[]={3,4,4,4,3,2,1,0};
        for(int Y=0;Y<8;Y++)for(int X=-Width[Y];X<=Width[Y];X++){
            if(Y<2 && FMath::Abs(X)<2-Y)continue;
            auto Tint=Y==1 && X==-2?FColor(255,230,154,255):Y<3?FColor(255,62,30,230):
                FMath::Abs(X)<2?FColor(255,130,24,255):FColor(184,10,24,205);
            Jewel.Box(FVector(0,6*X,21-6*Y),FVector(8,2.96,2.96),Tint);
        }
        Jewel.Finish(HeartArt,0,Land);
        for(int S:{-1,1})for(int N=0;N<4;N++)
            Marks.Box(FVector(0,S*N*8,N*8),FVector(4),FColor(255,92,10,255));
        Marks.Finish(SiegeMarks,0,Land);
    }
    float Beat=FMath::Pow(FMath::Max(0.f,FMath::Sin(HeartBeat*(HeartHP<35?12:6))),4.f);
    HeartArt->SetWorldScale3D(FVector(.9f+.17f*Beat));
    HeartArt->SetWorldLocationAndRotation(Fort*100+FVector(0,0,66+4*Beat),FRotator(0,Data->Look.Yaw,0));
    HeartArt->SetVisibility(HeartHP>0 && (Third || FVector::Dist2D(Data->Feet,Fort)>.6));
    SiegeMarks->SetVisibility(BreachLeft>0 && WaveNo>0);
    if(BreachLeft>0)SiegeMarks->SetWorldLocationAndRotation(BreachAt*100+FVector(0,0,130+12*FMath::Sin(HeartBeat*9)),FRotator(0,Data->Look.Yaw,0));
}
