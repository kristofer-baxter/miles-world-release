#include "Vale.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

void AValePawn::Shatter(int Id,bool RewardPlayer)
{
    auto& C=Herd[Id];
    if(Id>=53 && Id<85)LoseResident((Id-53)/8);
    if(C.Kind==18)Data->HoundDefeated=true;
    if(Id>=45 && Id<53 && ActiveVault>=0)Data->Slain[ActiveVault]|=1<<(Id-45);

    int Reward=C.Kind==18?18:C.Kind==7?6:C.Kind>=4 && C.Kind<=8?4:C.Kind==1 || C.Kind==3?2:1;
    if(RewardPlayer){Data->Shards+=Reward;if(Survival)ShardHeal();}
    Dirty=true;
    if(RewardPlayer)Tell(FString::Printf(TEXT("%s   /   +%d wild shard%s    C   Upgrade"),Family(C.Kind),Reward,Reward>1?TEXT("s"):TEXT("")),2.2f);
    // A single dynamic mesh per defeat instead of thousands of actors.
    int N=Bursts.IndexOfByPredicate([](const Vale::Scatter& S){return S.Time<=0;});
    if(N<0)
    {
        N=Bursts.AddDefaulted();
        auto* Cloud=NewObject<UProceduralMeshComponent>(this);
        Cloud->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Cloud->SetCastShadow(false);
        Cloud->RegisterComponent();
        CloudsOfCubes.Add(Cloud);
    }
    auto& S=Bursts[N];
    S.Debris=!RewardPlayer;S.Centers.Reset();S.Velocity.Reset();S.Time=1.45f;
    FRandomStream R(77+Id+C.Variant);
    Vale::Mesh M;
    FVector Center=C.Bounds.GetCenter()*100;
    double Radius=FMath::Clamp(C.Bounds.GetSize().GetMax()*.6,1.2,4.);
    TArray<double> Volumes;
    double Total=0;
    for(auto& Part:C.Hull){Total+=Part.GetVolume();Volumes.Add(Total);}
    for(int I=0;I<1152;I++)
    {
        int J=0;
        double Pick=R.FRand()*Total;
        while(J+1<Volumes.Num() && Volumes[J]<Pick)J++;
        auto& Box=C.Hull[J];
        FVector Pos=(Box.Min+Box.GetSize()*FVector(R.FRand(),R.FRand(),R.FRand()))*100;
        S.Centers.Add(Pos);
        S.Velocity.Add((Pos-Center).GetSafeNormal()*R.FRandRange(40,140)+R.VRand()*145+FVector(0,0,R.FRandRange(90,280)));
        FColor Tint=I%7==0?FColor(255,179,35,190):I%3?FColor(28,186,169,96):FColor(107,53,208,118);
        if(C.Kind==18)Tint=I%5?FColor(6,7,9,65):FColor(232,237,255,110);
        M.Box(Pos,FVector(Radius*R.FRandRange(.65,1.2)),Tint);
    }
    M.Finish(CloudsOfCubes[N],0,Land);
    S.Vertices=MoveTemp(M.Vertices);
    if(Test)UE_LOG(LogTemp,Display,TEXT("SHATTER cubes=%d reward=%d"),S.Vertices.Num()/24,Reward);
}

void AValePawn::ScatterTick(float Dt)
{
    if(!Dt)return;
    for(int N=0;N<Bursts.Num();N++)
    {
        auto& S=Bursts[N];
        if(S.Time<=0)continue;
        S.Time-=Dt;
        if(S.Time<=0){CloudsOfCubes[N]->ClearAllMeshSections();continue;}
        FVector Goal=Data->Feet*100+FVector(0,0,95);
        for(int I=0;I<S.Centers.Num();I++)
        {
            FVector Old=S.Centers[I];
            auto& V=S.Velocity[I];
            V.Z-=780*Dt;
            FVector P=Old+V*Dt;
            if(!S.Debris && S.Time<.78)P=FMath::Lerp(P,Goal,FMath::Min(1.,Dt*2./(S.Time+.03)));
            else if(At({FMath::FloorToInt32(P.X/100),FMath::FloorToInt32(P.Y/100),FMath::FloorToInt32(P.Z/100)}))
            {P=Old;if(S.Debris){V.X*=.72;V.Y*=.72;V.Z=FMath::Abs(V.Z)*.4;}else V*=-.32;}
            S.Centers[I]=P;
            double Scale=S.Time<.4?S.Time/(S.Time+Dt):1.;
            FQuat Spin=S.Debris?FQuat(FVector(1,I%2?1:-1,.5).GetSafeNormal(),Dt*FMath::Min(8.,V.Size()*.009)):FQuat::Identity;
            for(int J=I*24;J<I*24+24;J++)S.Vertices[J]=P+Spin.RotateVector(S.Vertices[J]-Old)*Scale;
        }
        CloudsOfCubes[N]->UpdateMeshSection(0,S.Vertices,{},{},{},{});
    }
}
