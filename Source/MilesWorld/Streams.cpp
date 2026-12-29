#include "Vale.h"

namespace
{
    const FIntVector Upstream(0,0,1);
    const FIntVector Banks[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0}};
}

// 9 = generated lake or placed spring. 8 = falling water, 7..1 = stream.
int AValePawn::WaterLevel(FIntVector P) const
{
    if(At(P)!=Vale::Water)return 0;
    auto* Level=Currents.Find(Vale::Index(P.X,P.Y,P.Z));
    return Level?*Level:9;
}

double AValePawn::WaterTop(FIntVector P) const
{
    int Level=WaterLevel(P);
    if(!Level)return 0;
    if(At(P+Upstream))return 1;
    return FMath::Min(.88,.08+Level*.10);
}

bool AValePawn::Submerged(FVector Point) const
{
    FIntVector P(FMath::FloorToInt32(Point.X),FMath::FloorToInt32(Point.Y),FMath::FloorToInt32(Point.Z));
    return Point.Z-P.Z<WaterTop(P);
}

FVector AValePawn::CurrentAt(FIntVector P) const
{
    int Level=WaterLevel(P);
    if(!Level || Level>=8)return FVector::ZeroVector;
    FVector Dir=FVector::ZeroVector;
    for(auto D:Banks){
        int Other=WaterLevel(P+D);
        if(Other>Level)Dir-=FVector(D)*(Other-Level);
    }
    return Dir.GetSafeNormal2D();
}

void AValePawn::LiquidCell(Vale::Mesh& Liquid,FIntVector P) const
{
    using namespace Vale;
    double Top=WaterTop(P);
    FVector Dir=CurrentAt(P);
    bool FallSheet=WaterLevel(P)==8;
    // The material reads signed horizontal velocity and a waterfall mask.
    FColor Tint(128+int(Dir.X*127),128+int(Dir.Y*127),FallSheet?255:0,18);
    FVector Base=FVector(P)*100+FVector(50,50,0);
    for(int I=0;I<6;I++){
        FIntVector Q=P+(I<4?Banks[I]:I==4?Upstream:FIntVector(0,0,-1));
        int Other=At(Q);
        double Low=0;
        if(Other==Water){
            if(I>=4)continue;
            Low=WaterTop(Q);
            if(Low>=Top)continue;
        }else if(Other && Other<Bed)continue;
        Liquid.Face(Base+FVector(0,0,50*(Top+Low)),FVector(50,50,50*(Top-Low)),I,Water,Tint);
    }
}

void AValePawn::Disturb(FIntVector P)
{
    using namespace Vale;
    auto Wake=[&](FIntVector Q){
        if(!In(Q) || Q.Z<=Bottom)return;
        int B=At(Q);
        if(!B || (B==Water && WaterLevel(Q)!=9))WaterPending.Add(Q);
    };
    Wake(P);Wake(P-Upstream);Wake(P+Upstream);
    for(auto D:Banks){
        Wake(P+D);
        // A new floor also changes whether the water above can spill sideways.
        if(At(P+Upstream)==Water)Wake(P+D+Upstream);
    }
}

void AValePawn::FlowTick(float Dt)
{
    using namespace Vale;
    if(Dt<=0)return;
    WaterTime-=Dt;
    if(WaterTime<=0 && WaterPending.Num()){
        WaterTime=.115f;
        // Read one wave before committing any levels. This keeps the simulation
        // independent of the order of the four banks and prevents instant floods.
        TArray<TPair<FIntVector,int>> Wave;
        int Budget=512;
        for(auto It=WaterPending.CreateIterator();It && Budget>0;++It,--Budget){
            FIntVector P=*It;
            It.RemoveCurrent();
            if(At(P) && At(P)!=Water)continue;
            int Old=WaterLevel(P);
            if(Old==9)continue;
            int Next=0;
            if(At(P+Upstream)==Water)Next=8;
            else for(auto D:Banks){
                FIntVector From=P+D;
                int Level=WaterLevel(From);
                if(Level<=1)continue;
                auto Below=From-Upstream;
                int Floor=At(Below);
                if(Floor && (Floor!=Water || WaterLevel(Below)==9))
                    Next=FMath::Max(Next,FMath::Min(8,Level)-1);
            }
            if(Old!=Next)Wave.Emplace(P,Next);
        }
        for(auto Pair:Wave){
            FIntVector P=Pair.Key;
            int Key=Index(P.X,P.Y,P.Z);
            if(Pair.Value)Currents.Add(Key,uint8(Pair.Value));
            else Currents.Remove(Key);
            if(Key>=0)Cells[Key]=Pair.Value?Water:Air;
            for(int Y=(P.Y+Origin-1)/Chunk;Y<=FMath::Min(Across-1,(P.Y+Origin+1)/Chunk);Y++)
            for(int X=(P.X+Origin-1)/Chunk;X<=FMath::Min(Across-1,(P.X+Origin+1)/Chunk);X++){
                int Id=X+Y*Across;
                if(Detail[Id]==2)WaterMeshes.AddUnique(Id);
            }
        }
        for(auto Pair:Wave)Disturb(Pair.Key);
    }
    // Leave the terrain buffers alone. Distant chunks pick up current levels
    // when the streamer brings them back into detailed view.
    for(int N=0;N<2 && WaterMeshes.Num();N++){
        int Id=WaterMeshes[0];WaterMeshes.RemoveAt(0);
        if(Detail[Id]==2)Rebuild(Id%Across,Id/Across,true);
    }
}
