#include "Vale.h"
#include "ProceduralMeshComponent.h"

int AValePawn::Touching(const FBox& Box,int Skip) const
{
    for(int I=0;I<Herd.Num();I++)
    {
        const auto& C=Herd[I];
        if(I==Skip || C.Pos.Z<0 || !C.Bounds.IsValid || !C.Bounds.Intersect(Box))continue;
        for(const auto& Part:C.Hull)if(Part.Intersect(Box))return I;
    }
    return -1;
}

static bool TerrainBlocked(const AValePawn& World,const FBox& Box,bool AllowWater)
{
    using namespace Vale;
    auto Cell=[](FVector P){return FIntVector(FMath::FloorToInt32(P.X),FMath::FloorToInt32(P.Y),FMath::FloorToInt32(P.Z));};
    FIntVector A=Cell(Box.Min),B=Cell(Box.Max);
    if(!In(A) || B.X>=Limit || B.Y>=Limit)return true;
    for(int Z=A.Z;Z<=B.Z;Z++)for(int Y=A.Y;Y<=B.Y;Y++)for(int X=A.X;X<=B.X;X++)
    {
        FIntVector Q(X,Y,Z);
        if(World.ArmedSpace.Contains(Q))continue;
        int Block=World.At(Q);
        if((Block && !(AllowWater && Block==Water)) || World.InFlight(Q))return true;
    }
    return false;
}

bool AValePawn::Blocked(const FBox& Box) const
{
    return TerrainBlocked(*this,Box,false);
}

void AValePawn::Stow(int Id)
{
    CaughtUntil.Remove(Id);
    auto& C=Herd[Id];
    C.Pos.Z=-1;
    C.Wait=.4f;
    C.Bounds.Init();
    C.Hull.Reset();
    for(int J=0;J<3;J++)if(Wildlife.IsValidIndex(Id*3+J))Wildlife[Id*3+J]->SetVisibility(false,true);
}

// All positions here are in block units. Test the rotated parts, including the
// full possible leg swing, before moving anything on screen.
bool AValePawn::Fit(int Id,FVector& Pos,float Yaw,bool Commit,bool Step)
{
    auto& C=Herd[Id];
    if(!C.Parts.Num())return false;
    if(C.Kind>=10 && (Id<45 || Id>=53) && Pos.Z<11){
        for(auto Gate:Data->Vaults)
            if(FMath::Abs(Pos.X-Gate.X-.5)<10 && FMath::Abs(Pos.Y-Gate.Y-.5)<8 && Pos.Z>=3)return false;
    }
    FBox Player(Data->Feet-FVector(.30,.30,0),Data->Feet+FVector(.30,.30,1.8));
    TArray<FBox,TInlineAllocator<80>> Boxes;
    FBox Bounds(ForceInit);
    FTransform Pose(FRotator(0,Yaw,0),Pos);
    const bool CanSwim=Id<38 || Id==44;
    const int FootLevel=CanSwim?FMath::CeilToInt32(Pos.Z):FMath::RoundToInt32(Pos.Z);
    const FIntVector Below(FMath::FloorToInt32(Pos.X),FMath::FloorToInt32(Pos.Y),FootLevel-1);
    bool Supported=CanSwim && At(Below)==Vale::Water && !At(Below+FIntVector(0,0,1));
    for(int I=0;I<C.Parts.Num();I++)
    {
        FBox Part=C.Parts[I].TransformBy(Pose);
        if(TerrainBlocked(*this,Part,CanSwim)||Occupied(Part)||Player.Intersect(Part)||Touching(Part,Id)>=0)return false;
        if(!Supported && (I>=C.LegsStart || Part.Min.Z<Pos.Z+1.))
        {
            // A leading hoof or low chest can cross a riser before the leg center.
            int Z=FootLevel-1;
            for(int Y=FMath::FloorToInt32(Part.Min.Y);Y<=FMath::FloorToInt32(Part.Max.Y);Y++)
            for(int X=FMath::FloorToInt32(Part.Min.X);X<=FMath::FloorToInt32(Part.Max.X);X++)
            {
                int B=At({X,Y,Z});
                if(B && B!=Vale::Water && B!=Vale::Needles && B!=Vale::Honey)Supported=true;
            }
        }
        Bounds+=Part;
        Boxes.Add(Part);
    }
    if(!Supported)return false;
    if(Step && FMath::Abs(FootLevel-(CanSwim?FMath::CeilToInt32(C.Pos.Z):FMath::RoundToInt32(C.Pos.Z)))>1)return false;
    if(Commit)
    {
        C.Bounds=Bounds;
        C.Hull.Reset(Boxes.Num());
        C.Hull.Append(Boxes.GetData(),Boxes.Num());
        C.Pos=Pos;
        C.Turn=Yaw;
    }
    return true;
}
