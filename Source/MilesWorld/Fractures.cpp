#include "Vale.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

// Pool the active fracture overlay. Offscreen damage costs one saved map entry.
void AValePawn::ShowCracks()
{
    using namespace Vale;
    int Key=Index(Target.X,Target.Y,Target.Z);
    int Loss=Aiming && !Menu?Data->Fracture.FindRef(Key):0;
    if(!Loss)
    {
        if(Cracks)Cracks->SetVisibility(false);
        LastLoss=0;
        return;
    }
    FIntVector Side=Adjacent-Target;
    if(Key==LastChipKey && LastLoss==Loss && LastSide==Side)return;
    LastLoss=Loss;LastChipKey=Key;LastSide=Side;
    if(!Cracks)
    {
        Cracks=NewObject<UProceduralMeshComponent>(this);
        Cracks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Cracks->SetCastShadow(false);
        Cracks->RegisterComponent();
    }
    FVector N(Side),U=Side.Z?FVector::ForwardVector:FVector::UpVector;
    FVector V=FVector::CrossProduct(N,U);
    FVector Center=FVector(Target)*100+FVector(50)+N*50.14;
    Mesh M;
    double Fraction=double(Loss)/Strength(At(Target));
    for(int Branch=0;Branch<6;Branch++)
    {
        FRandomStream R(Key^((Branch+1)*79));
        double Angle=Branch*PI/3+R.FRandRange(-.24f,.24f);
        FVector Delta=U*FMath::Cos(Angle)+V*FMath::Sin(Angle);
        FVector A=Center;
        for(int J=1;J<=2+int(Fraction*6);J++)
        {
            FVector B=Center+Delta*(J*5)+FVector::CrossProduct(N,Delta)*R.FRandRange(-3,3);
            FVector Mid=(A+B)*.5;
            FVector Span=(B-A)*.5;
            FVector Half(Span.Size()+.75,1.1-J*.08,.09);
            int Start=M.Vertices.Num();
            M.Box(FVector::ZeroVector,Half,FColor(5,3,4,2));
            auto Q=FRotationMatrix::MakeFromXZ(Span,N).ToQuat();
            for(int K=Start;K<M.Vertices.Num();K++)
            {
                M.Vertices[K]=Mid+Q.RotateVector(M.Vertices[K]);
                M.Normals[K]=Q.RotateVector(M.Normals[K]);
            }
            A=B;
        }
    }
    M.Finish(Cracks,0,Land);Cracks->SetVisibility(true);
}
