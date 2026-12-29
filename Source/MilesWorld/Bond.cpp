#include "Vale.h"
#include "Talents.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

void AValePawn::Earn(float Points)
{
    if(Partner<0 || Rank(Partner)>=20)return;
    int Before=Rank(Partner);
    float& XP=Data->Bond.FindOrAdd(Partner);
    XP=FMath::Min(1900.f,XP+Points);Dirty=true;
    if(Before==Rank(Partner))return;
    Congratulations=FString::Printf(TEXT("%s leveled up!"),Partner==Talents::Crown?TEXT("Starcrown Rex"):Family(Partner/500));
    Celebration=3.5f;
    StarPos=Herd[44].Pos+FVector(0,0,Herd[44].Bounds.GetSize().Z+.4);
    if(!Halo){
        Halo=NewObject<UProceduralMeshComponent>(this);
        Halo->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Halo->SetCastShadow(false);Halo->RegisterComponent();
        Vale::Mesh M;
        for(int I=0;I<64;I++){
            double A=I*2*PI/64;
            FVector U(FMath::Cos(A),FMath::Sin(A),0);
            M.Box(U*165,FVector(10,10,7),FColor(255,157,13,255));
            M.Box(U*144+FVector(0,0,16),FVector(8,8,4),FColor(255,246,153,255));
            if(I%4==0){
                M.Box(U*165+FVector(0,0,32),FVector(4,4,I%8?10:23),FColor(255,227,70,255));
                M.Box(U*157+FVector(0,0,550),FVector(1,1,540),FColor(255,227,117,147));
                M.Box(U*118+FVector(0,0,70+(I*19)%160),FVector(6),FColor(61,255,222,255));
            }
        }
        M.Finish(Halo,0,Land);
    }
    Halo->SetVisibility(true);
    Effect(Sfx::Level);
}

void AValePawn::Sparkle(float Dt)
{
    if(Celebration<=0)return;
    Celebration=FMath::Max(0.f,Celebration-Dt);
    if(Partner<0){Celebration=0;Halo->SetVisibility(false);return;}
    if(Partner>=0)StarPos=Herd[44].Pos+FVector(0,0,Herd[44].Bounds.GetSize().Z+.4);
    double Rise=9*FMath::Square(FMath::Max(0.,Celebration-2.5))+FMath::Sin(Celebration*5)*.14;
    Halo->SetWorldLocationAndRotation((StarPos+FVector(0,0,Rise))*100,FRotator(0,Celebration*60,0));
    double Width=Partner>=0?FMath::Clamp(Herd[44].Bounds.GetSize().Size2D()*.39,.58,1.48):.65;
    Width=FMath::Min(Width,FMath::Max(.18,FVector::Dist2D(StarPos,Data->Feet)*.16));
    Halo->SetWorldScale3D(FVector(Width,Width,1)*FMath::Min(1.f,Celebration*2));
    if(Celebration<=0)Halo->SetVisibility(false);
}