#include "Vale.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Camera/CameraComponent.h"

void AValePawn::WaterTick(float Dt)
{

    FlowTick(Dt);
    bool InLake=Submerged(Data->Feet+FVector(0,0,.12));
    WakeAge+=Dt;
    if(InLake!=Wet || (InLake && Speed.Size2D()>.3 && WakeAge>.72f))
    {
        WakeOrigin=Data->Feet; WakeAge=0;
        if(InLake!=Wet)Sound(true,Vale::Water);
        Wet=InLake;
    }
    if(Ripples)Ripples->SetVectorParameterValue(TEXT("Wake"),FLinearColor(WakeOrigin.X,WakeOrigin.Y,WakeAge,0));
    auto& Post=Cam->PostProcessSettings;
    Post.bOverride_SceneColorTint=Menu!=2 && !Third && Submerged(Data->Feet+FVector(0,0,1.61));
    Post.SceneColorTint=FLinearColor(.3f,.83f,.95f);
}

bool AValePawn::InFlight(FIntVector P) const
{
    if(RotorSpace.Contains(P))return true;
    for(auto& F:Falls)
    {
        auto B=F.BottomCell;
        if(B.X==P.X && B.Y==P.Y && P.Z>=B.Z && P.Z<B.Z+F.Height+F.Distance)return true;
    }
    return false;
}

void AValePawn::QueueDrop(FIntVector P)
{
    if(!Survival)return;
    int B=At(P+FIntVector(0,0,1));
    if(B && B!=Vale::Water)Data->PendingDrops.AddUnique(P);
}

// Commit the resolved cells as one edit so quitting mid-fall is safe. A single
// transient mesh animates the stack, leaving the swept column reserved.
void AValePawn::Gravity(float Dt)
{
    using namespace Vale;
    for(int I=Falls.Num()-1;I>=0;I--)
    {
        auto& F=Falls[I];
        F.Time+=Dt;
        double Drop=FMath::Min(double(F.Distance),12.*F.Time*F.Time);
        FallingMeshes[I]->SetWorldLocation(FVector(0,0,-100*Drop));
        if(Drop>=F.Distance || !Survival)
        {
            auto P=F.BottomCell;
            FallingMeshes[I]->DestroyComponent();
            FallingMeshes.RemoveAtSwap(I);Falls.RemoveAtSwap(I);
            RefreshColumn(P);
            Sound(false,At(P));
        }
    }
    if(!Survival || Dt<=0)return;
    const FIntVector Up(0,0,1);
    auto Solid=[this](FIntVector Q){int B=At(Q);return B && B!=Water;};
    auto& Queue=Data->PendingDrops;
    Queue.Sort([](FIntVector A,FIntVector B){return A.Z<B.Z;});
    int Budget=4;
    for(int I=Queue.Num()-1;I>=0 && Budget>0;I--)
    {
        FIntVector Hole=Queue[I],Start=Hole+Up;
        if(InFlight(Hole)||InFlight(Start))continue;
        if(Solid(Hole) || !Solid(Start)){Queue.RemoveAt(I);Dirty=true;continue;}
        int N=1;
        while(Start.Z+N<Height && Solid(Start+Up*N))N++;
        // A bed bridges two supports. If both are gone the two halves move together.
        bool Halt=false;
        for(int J=0;J<N;J++){
            auto Cell=Start+Up*J;
            int Kind=At(Cell);
            if(Kind>=Lever || InFlight(Cell)){Halt=true;break;}
            if(Kind==Bed || Kind==BedEnd){
                auto Mate=Cell+FIntVector(Kind==Bed?1:-1,0,0);
                if(Solid(Mate-Up)){Halt=true;break;}
            }
        }
        if(Halt){Queue.RemoveAt(I);continue;}
        FIntVector Landing=Hole;
        while(Landing.Z>Bottom+1 && !Solid(Landing-Up))Landing-=Up;
        if(InFlight(Landing))continue;
        int Gap=Start.Z-Landing.Z;
        FBox Zone(FVector(Landing)+FVector(.001),FVector(Start)+FVector(.999,.999,N-.001));
        FBox Player(Data->Feet-FVector(.30,.30,0),Data->Feet+FVector(.30,.30,1.8));
        if(Zone.Intersect(Player)||Touching(Zone)>=0||Occupied(Zone))continue;
        Queue.RemoveAt(I);Budget--;
        Mesh M;
        int Fluid=0;
        for(int J=0;J<Gap;J++)Fluid+=WaterLevel(Landing+Up*J)==9;
        for(int J=0;J<N;J++)
        {
            auto From=Start+Up*J,To=Landing+Up*J;
            int Old=Index(From.X,From.Y,From.Z),New=Index(To.X,To.Y,To.Z);
            if(auto* HeldStock=Data->Stash.Find(Old)){auto Stock=*HeldStock;Data->Stash.Remove(Old);Data->Stash.Add(New,Stock);}
            if(Data->Rest==From)Data->Rest=To;
            int Wear=Data->Fracture.FindRef(Old);
            bool Natural=!Data->Changes.Contains(Old)||Data->MovedNatural.Contains(Old);
            int Block=At(From);
            SetCell(To,Block,FortPieces.Contains(From));
            if(Wear)Data->Fracture.Add(New,Wear);
            if(Natural)Data->MovedNatural.Add(New);
            for(int Side=0;Side<6;Side++)
                if(Side<4 || (Side==4 && J==N-1) || (Side==5 && J==0))
                    M.Face(FVector(From)*100+FVector(50),FVector(50),Side,Tile(Block,Side==4?1:Side==5?-1:0),FColor(255,255,255,Block==Lantern?255:18));
        }
        for(int J=0;J<Gap;J++)SetCell(Landing+Up*(N+J),J<Fluid?Water:Air);
        auto* Part=NewObject<UProceduralMeshComponent>(this);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->RegisterComponent();
        M.Finish(Part,0,Rich?Surface.Get():Land.Get());
        FallingMeshes.Add(Part);
        Falls.Add(Fall{Landing,N,Gap});
        RefreshColumn(Landing);
        if(Test)UE_LOG(LogTemp,Display,TEXT("STACK count=%d drop=%d"),N,Gap);
    }
}
