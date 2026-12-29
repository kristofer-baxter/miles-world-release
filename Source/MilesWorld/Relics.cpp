#include "Vale.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace {
void SkyReport(AValePawn* Pawn,int Seed)
{
    // One synthetic impact, a falling pressure wave, then two distant reflections.
    auto* Report=NewObject<USoundWaveProcedural>(Pawn);
    constexpr int Rate=24000;
    Report->SetSampleRate(Rate);Report->NumChannels=1;Report->Duration=3.f;
    TArray<int16> PCM;PCM.Reserve(Rate*3);
    FRandomStream Rand(Seed);
    float Low=0,Slow=0;
    for(int I=0;I<Rate*3;I++){
        float T=I/float(Rate);
        float Noise=Rand.FRandRange(-1,1);
        Low+=.14f*(Noise-Low);Slow+=.045f*(Low-Slow);
        float Wave=Noise*.44f*FMath::Exp(-T*38)+Low*1.65f*FMath::Exp(-T*7)
            +Slow*2.6f*FMath::Exp(-T*1.7f)
            +.43f*FMath::Sin(2*PI*((46+Seed%14)*T+6*(1-FMath::Exp(-T*18))))*FMath::Exp(-T*4);
        if(I>7920)Wave+=PCM[I-7920]*.26f/24000;
        if(I>13920)Wave+=PCM[I-13920]*.15f/24000;
        PCM.Add(int16(24000*FMath::Clamp(Wave,-1.f,1.f)*FMath::Min(1.f,T*500)));
    }
    if(Pawn->Test){
        FFileHelper::SaveArrayToFile(TArrayView<const uint8>(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*2),
            *(FPaths::ProjectSavedDir()/TEXT("SkyReport.pcm")));
        return;
    }
    Report->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*2);
    UGameplayStatics::PlaySound2D(Pawn,Report,.78f);
}
}

FString AValePawn::StormName(int Seed)
{
    const TCHAR* SkyWords[]={TEXT("Amber"),TEXT("Sapphire"),TEXT("Jade"),TEXT("Violet"),TEXT("Crimson"),TEXT("Silver")};
    const TCHAR* Events[]={TEXT("Aurora"),TEXT("Starfall"),TEXT("Tide"),TEXT("Crown"),TEXT("Tempest"),TEXT("Veil")};
    return FString(SkyWords[Seed%6])+TEXT(" ")+Events[Seed/6%6];
}
FLinearColor AValePawn::StormColor(int Seed)
{
    static const FLinearColor Colors[]={{1,.49f,.08f},{.15f,.52f,1},{.1f,1,.58f},{.68f,.32f,1},{1,.17f,.14f},{.65f,.9f,1}};
    return Colors[Seed%6];
}

void AValePawn::Discover(int V,int Town)
{
    using namespace Vale;
    // A village and the player each have a separate one-time claim.
    for(auto Prior:Data->Discoveries)if(Prior.X==V && Prior.Y==Town)return;
    uint32 Mix=HashCombineFast(WorldSeed,uint32(Data->Season*10));
    Mix=HashCombineFast(Mix,uint32(31*V+7*(Town+1)+Data->Discoveries.Num()*379));
    int Seed=int(Mix&0x7fffffff);
    Data->Discoveries.Add(FIntVector(V,Town,Seed));Dirty=true;
    FRandomStream Rand(Seed);
    const auto Gate=Data->Vaults[V];
    const int Rays=Rand.RandRange(6,10);
    const float Start=Rand.FRand()*2*PI;
    int Total=0;
    // Preserve the silhouette and every edited cell. Only replace wild, exposed
    // solid ground, writing the same save layer as normal mining.
    TSet<int> Repaint;
    for(int Ray=0;Ray<Rays;Ray++){
        double Angle=Start+Ray*2*PI/Rays;
        const FVector2D Along(FMath::Cos(Angle),FMath::Sin(Angle)),Side(-Along.Y,Along.X);
        const int Length=Rand.RandRange(270,650);
        double Bend=Rand.FRandRange(.017,.045),Phase=Rand.FRandRange(0,6.28);
        for(int Step=15;Step<Length;Step++){
            FVector2D Point=Along*Step+Side*(FMath::Sin(Bend*Step+Phase)*12+FMath::Sin(.092*Step)*3);
            int X=Gate.X+FMath::RoundToInt(Point.X),Y=Gate.Y+FMath::RoundToInt(Point.Y);
            if(!In({X,Y,0}))continue;
            bool Protected=false;
            for(auto HomeCell:Data->Towns)if(FMath::Abs(X-HomeCell.X)<26 && FMath::Abs(Y-HomeCell.Y)<26)Protected=true;
            for(auto Door:Data->Vaults)if(FMath::Abs(X-Door.X)<13 && FMath::Abs(Y-Door.Y)<13)Protected=true;
            if(Protected)continue;
            int Z=Height-1;
            while(Z>Sea && !At({X,Y,Z}))--Z;
            FIntVector P(X,Y,Z);
            int K=Index(X,Y,Z),B=At(P);
            if((B!=Meadow && B!=Snow && B!=Granite && B!=Sand && B!=Clay) ||
                Data->Changes.Contains(K)||Data->Fracture.Contains(K)||Data->Recover.Contains(P)||InFlight(P))continue;
            const int Rock[]={Coral,Ocean,Mint,Plum};
            int Roll=Rand.RandRange(0,99);
            uint8 Ore=Roll<3?Ruby:Roll<15?Copper:Roll<19?Gold:Rock[V];
            Cells[K]=Ore;Data->Changes.Add(K,Ore);Data->MovedNatural.Add(K);Total++;
            for(int DX:{-1,1})for(int DY:{-1,1}){
                int Id=(X+Origin+DX)/Chunk+Across*((Y+Origin+DY)/Chunk);
                if(Detail.IsValidIndex(Id) && Detail[Id]==2)Repaint.Add(Id);
            }
        }
    }
    ++BlockRevision;
    for(int Id:Repaint)OreRefresh.AddUnique(Id);
    if(Test)UE_LOG(LogTemp,Display,TEXT("SKY claim=%d town=%d seed=%d rays=%d changed=%d"),V,Town,Seed,Rays,Total);
}

void AValePawn::StormTick(float Dt)
{
    using namespace Vale;
    if(OreRefresh.Num()){
        int Id=OreRefresh.Pop();
        if(Detail[Id]==2)Rebuild(Id%Across,Id/Across);
    }
    Proclamation=FMath::Max(0.f,Proclamation-Dt);
    if(Data->StormLeft>0){
        Data->StormLeft=FMath::Max(0.f,Data->StormLeft-Dt);
        if(!Data->StormLeft){SunTimer=0;Dirty=true;}
    }
    if(Proclamation<=0 && Data->Discoveries.IsValidIndex(Data->Announced)){
        Data->StormIndex=Data->Announced++;
        int Seed=Data->Discoveries[Data->StormIndex].Z;
        Data->StormLeft=90+Seed%91;
        Proclamation=8;SunTimer=0;Dirty=true;
        if(!Test || FParse::Param(FCommandLine::Get(),TEXT("ValeSky")))SkyReport(this,Seed);
    }
    if(Data->StormLeft<=0 || !Data->Discoveries.IsValidIndex(Data->StormIndex)){
        if(Aurora)Aurora->SetVisibility(false);
        return;
    }
    if(PaintedStorm!=Data->StormIndex){
        PaintedStorm=Data->StormIndex;
        auto Event=Data->Discoveries[PaintedStorm];
        FRandomStream Rand(Event.Z);
        const int Waves=Rand.RandRange(3,7);
        const FLinearColor Color=StormColor(Event.Z);
        Mesh M;
        for(int J=0;J<3;J++){
            float Phase=Rand.FRandRange(0,2*PI),Radius=7200+J*2650;
            for(int I=0;I<150;I++){
                float A=I*2*PI/150;
                float H=FMath::Sin(Waves*A+Phase)*900+FMath::Cos(A*11)*310;
                FVector Site(FMath::Cos(A)*Radius,FMath::Sin(A)*Radius,4200+H+J*420);
                auto Tint=FMath::Lerp(Color,FLinearColor::White,Rand.FRandRange(0,.42f)).ToFColor(false);
                Tint.A=128;
                M.Box(Site,FVector(165,165,Rand.RandRange(90,370)),Tint);
                if(Rand.FRand()<.35f)M.Box(Site-FVector(0,0,Rand.RandRange(580,1480)),FVector(52),Tint);
            }
        }
        if(!Aurora){
            Aurora=NewObject<UProceduralMeshComponent>(this);
            Aurora->SetCollisionEnabled(ECollisionEnabled::NoCollision);Aurora->SetCastShadow(false);Aurora->RegisterComponent();
        }
        M.Finish(Aurora,0,Land);Aurora->SetVisibility(true);
    }
    Aurora->SetWorldLocationAndRotation(Data->Feet*100+FVector(0,0,150),FRotator(0,Data->StormLeft*1.8,0));
}
