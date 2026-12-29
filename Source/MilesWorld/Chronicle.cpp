#include "Vale.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

// Progress belongs to the world. Only settlement-owned masonry is eligible.
bool AValePawn::Accord(int Town,const FString& Words)
{
    FString S=Words.ToLower();
    if(S.Contains(TEXT("no peace"))||S.Contains(TEXT("never"))||S.Contains(TEXT("reject"))||S.Contains(TEXT("against peace")))return false;
    bool OfferPeace=S.Contains(TEXT("make peace"))||S.Contains(TEXT("stop fighting"))||S.Contains(TEXT("stop the war"))||
        S.Contains(TEXT("end the war"))||S.Contains(TEXT("truce"))||S.Contains(TEXT("peace treaty"))||
        S.Contains(TEXT("be friends"))||S.Contains(TEXT("choose peace"))||S.Contains(TEXT("keep peace"))||
        S.Contains(TEXT("please peace"))||S.Contains(TEXT("peace please"))||S.Contains(TEXT("peace between"))||
        S.Contains(TEXT("live in peace"))||S.Contains(TEXT("peaceful"))||S.TrimStartAndEnd()==TEXT("peace");
    if(!OfferPeace)return false;
    Data->Treaties|=1<<Town;
    Dirty=true;
    SaveIssue=FString(TownName(Town))+TEXT(" has pledged peace.");
    return true;
}

void AValePawn::Relations(float Dt)
{
    using namespace Vale;
    if(Data->Towns.Num()!=4 || Dt<=0)return;
    Data->Season+=Dt;
    if(Data->Season<FirstRaid)return;
    auto Quiet=[&](int Town){return (Data->Treaties&(1<<Town))!=0;};
    if(RaidTarget>=0){
        VolleyTime+=Dt;
        int From=(Data->Round-1)%4;
        if(!Survival || Quiet(From) || Quiet(RaidTarget)){
            RaidTarget=-1;Comet->SetVisibility(false);return;
        }
        double T=FMath::Min(1.,VolleyTime/2.8);
        FVector Pos=FMath::Lerp(RaidFrom,RaidTo,T)+FVector(0,0,30*T*(1-T));
        Comet->SetWorldLocationAndRotation(Pos*100,FRotator(T*370,T*600,0));
        if(T<1)return;
        Comet->SetVisibility(false);
        int Struck=0;
        auto& Plan=PlansByTown[RaidTarget];
        for(int J=0;J<Data->Built[RaidTarget];J++){
            auto Entry=Plan[J];
            auto P=Entry.Key;
            if(FVector(P-RaidCell).SizeSquared()>3+FMath::Clamp((Might(From)-Might(RaidTarget))/4,-2,6) || P.Z<Data->Towns[RaidTarget].Z+2)continue;
            int Key=Index(P.X,P.Y,P.Z);
            if(Data->Changes.Contains(Key)||At(P)!=Entry.Value || InFlight(P))continue;
            Data->Rubble.Add(Key);Cells[Key]=Air;Lamps.Remove(P);Disturb(P);
            if(FVector::Dist(Data->Feet,FVector(P))<38)Burst(P,Entry.Value,false);
            Struck++;
        }
        RefreshColumn(RaidCell);
        if(FVector::Dist(Data->Feet,RaidTo)<42)Sound(false,Brick);
        if(Test)UE_LOG(LogTemp,Display,TEXT("CHRONICLE impact=%d"),Struck);
        RaidTarget=-1;
    }
    if(!Survival || Data->Season<FirstRaid+Data->Round*RaidSpacing)return;
    // Each society takes a turn. Signed settlements abstain and are protected.
    int Source=Data->Round%4;
    Data->Round++;Dirty=true;
    if(!Eligible(Source))return;
    int Town=-1;
    for(int J=1;J<4;J++){
        int Candidate=(Source+J)%4;
        if(Eligible(Candidate)){Town=Candidate;break;}
    }
    if(Town<0)return;
    auto& Plan=PlansByTown[Town];
    FRandomStream RNG(WorldSeed+Data->Round*127);
    int N=Data->Built[Town];
    for(int J=0;J<64;J++){
        auto Entry=Plan[RNG.RandRange(0,N-1)];
        auto P=Entry.Key;
        if(P.Z<Data->Towns[Town].Z+2 || Data->Changes.Contains(Index(P.X,P.Y,P.Z)) || At(P)!=Entry.Value)continue;
        RaidTarget=Town;RaidCell=P;
        RaidTo=FVector(P)+FVector(.5);
        FVector Direction=(FVector(Data->Towns[Source])-RaidTo).GetSafeNormal2D();
        RaidFrom=RaidTo+Direction*38+FVector(0,0,14);
        VolleyTime=0;
        if(!Comet){
            Comet=NewObject<UProceduralMeshComponent>(this);
            Comet->SetCollisionEnabled(ECollisionEnabled::NoCollision);Comet->RegisterComponent();
        }
        Mesh M;
        FColor Hue[]={FColor(255,50,3,255),FColor(9,82,255,255),FColor(28,202,49,255),FColor(171,78,251,255)};
        M.Box(FVector::ZeroVector,FVector(31),Hue[Source]);
        for(int D:{-1,1})M.Box(FVector(0,D*42,0),FVector(9),FColor(255,195,50,255));
        M.Finish(Comet,0,Land);Comet->SetWorldLocation(RaidFrom*100);Comet->SetVisibility(true);
        break;
    }
}
