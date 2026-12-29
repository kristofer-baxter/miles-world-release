#include "Vale.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

// Keep the original cuboid colors, moving each limb around its anatomical pivot.
void AValePawn::Rig(int Id,UProceduralMeshComponent* Body,const Vale::Mesh& M)
{
    Vale::Mesh Pieces[5];
    if(Limbs.Num()<Id*4+4)Limbs.SetNum(Id*4+4);
    for(int I=0;I<M.Vertices.Num();I+=24){
        FBox Box(ForceInit);
        for(int V=0;V<24;V++)Box+=M.Vertices[I+V];
        FVector P=Box.GetCenter();
        bool Leg=P.Z<47 && FMath::Abs(P.Y)>=10 && FMath::Abs(P.Y)<19;
        bool Arm=P.Z>=47 && P.Z<=112 && FMath::Abs(P.Y)>=(Id?28:33) && P.X>=-3;
        int Slot=Leg?(P.Y>0?1:0):Arm?(P.Y>0?3:2):4;
        if(Slot!=4)P.Z-=Leg?46:100;
        Pieces[Slot].Box(P,Box.GetExtent(),M.Colors[I]);
    }
    Pieces[4].Finish(Body,0,Land);
    for(int J=0;J<4;J++){
        auto& Part=Limbs[Id*4+J];
        if(!Part){
            Part=NewObject<UProceduralMeshComponent>(this);
            Part->SetupAttachment(Body);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->RegisterComponent();
        }
        Pieces[J].Finish(Part,0,Land);
    }
    PoseWalker(Id,0,0,0);
}

void AValePawn::PoseWalker(int Id,float Cycle,float WeightValue,float Reach)
{
    if(!Limbs.IsValidIndex(Id*4+3))return;
    for(int J=0;J<4;J++){
        auto* Part=Limbs[Id*4+J].Get();
        if(!Part)continue;
        if(J>=2)Part->SetRelativeScale3D(FVector::OneVector);
        bool Arm=J>=2;
        float Side=(J%2?1.f:-1.f);
        float Stride=FMath::Sin(Cycle)*Side*WeightValue;
        float Pitch=Stride*(Arm?-40:45);
        if(J==3)Pitch+=Reach*72;
        float Lift=Arm?0:7*FMath::Max(0.f,FMath::Cos(Cycle)*Side)*WeightValue;
        Part->SetRelativeLocationAndRotation(FVector(0,0,Arm?100:46+Lift),FRotator(Pitch,0,Arm?Side*-4:0));
        Part->SetVisibility(Part->GetAttachParent()->IsVisible());
    }
}
