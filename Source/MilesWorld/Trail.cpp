#include "Vale.h"

// Look just above and below the feet so a canopy doesn't become the ground.
bool AValePawn::Advance(int Id,FVector Next,float Yaw,bool Commit)
{
    const auto& C=Herd[Id];
    int X=FMath::FloorToInt32(Next.X),Y=FMath::FloorToInt32(Next.Y);
    const bool CanSwim=Id<38 || Id==44;
    int Floor=CanSwim?FMath::CeilToInt32(C.Pos.Z):FMath::RoundToInt32(C.Pos.Z);
    for(int Offset:{0,1,-1})
    {
        Next.Z=Floor+Offset;
        int B=At({X,Y,Floor+Offset-1});
        if(B==Vale::Needles || B==Vale::Honey)continue;
        if(B==Vale::Water){
            if(!CanSwim || At({X,Y,Floor+Offset}))continue;
            // Keep the head clear. The fractional water pose moves the hit boxes too.
            const double Draft=FMath::Clamp(C.Scale*(C.Kind==2?.20:C.Kind==0?.32:.48),.12,.82);
            FVector FloatPos=Next;
            FloatPos.Z-=FMath::Min(.94,1.-WaterTop({X,Y,Floor+Offset-1})+Draft);
            if(Fit(Id,FloatPos,Yaw,Commit,true))return true;
            // When the rear feet still touch the bank, wade at bank height.
        }
        if(Fit(Id,Next,Yaw,Commit,true))return true;
    }
    return false;
}

// Remember a world-space escape heading, even if the target keeps turning.
// Probe with the current body orientation so a long tail can back out before turning.
bool AValePawn::SteerAnimal(int Id,FVector Direction,double Distance,float Heading,bool CanRam,bool GuardPost)
{
    auto& A=Herd[Id];
    auto Allowed=[&](FVector P){
        return !GuardPost || FVector::Dist2D(P,PostPoint)<=FMath::Max(3.,FVector::Dist2D(A.Pos,PostPoint));
    };
    if(A.Detour>0){
        FVector Slide=FRotator(0,A.Sidestep,0).Vector();
        FVector P=A.Pos+Slide*FMath::Min(Distance,double(A.Detour));
        if(Allowed(P) && Advance(Id,P,A.Turn)){
            A.Detour-=Distance;
            return true;
        }
        A.Detour=0;
    }
    FVector Direct=A.Pos+Direction*Distance;
    if(Allowed(Direct)){
        if(Advance(Id,Direct,Heading))return true;
        if(CanRam && Topple(Id,Direct,Heading) && Advance(Id,Direct,Heading))return true;
        if(Heading!=A.Turn && Advance(Id,Direct,A.Turn))return true;
    }
    // Favor a clear lane over a tiny forward step that immediately dead-ends.
    const double Run=FMath::Clamp(A.Bounds.GetExtent().Size2D()*1.25,1.2,4.5);
    double Best=0;
    FVector Route=FVector::ZeroVector;
    for(double Angle:{45.,-45.,90.,-90.,135.,-135.,180.}){
        FVector D=Direction.RotateAngleAxis(Angle,FVector::UpVector);
        double Clear=0;
        for(int J=0;J<=5;J++){
            double Travel=FMath::Lerp(Distance,Run,J*.2);
            FVector P=A.Pos+D*Travel;
            if(!Allowed(P) || !Advance(Id,P,A.Turn,false))break;
            Clear=Travel;
        }
        if(Clear>Best){Best=Clear;Route=D;}
        if(Clear>=Run)break;
    }
    if(Best<=0 || !Advance(Id,A.Pos+Route*Distance,A.Turn))return false;
    A.Detour=Best-Distance;
    A.Sidestep=Route.Rotation().Yaw;
    return true;
}

bool AValePawn::Topple(int Id,FVector Next,float Yaw)
{
    using namespace Vale;
    auto& C=Herd[Id];
    if(!Survival || C.Kind<4 || C.Kind>8 || C.RamIn>0)return false;
    C.RamIn=.25f;
    FTransform Pose(FRotator(0,Yaw,0),Next);
    TArray<FBox> Parts;
    for(auto& Part:C.Parts)Parts.Add(Part.TransformBy(Pose));
    int CX=FMath::FloorToInt32(Next.X),CY=FMath::FloorToInt32(Next.Y);
    for(int X=CX-8;X<=CX+8;X++)for(int Y=CY-8;Y<=CY+8;Y++)
    {
        const FIntPoint* Tree=Trees.Find({X,Y});
        if(!Tree)continue;
        int Root=Tree->X,Top=Root+Tree->Y;
        FBox Crown(FVector(X-2,Y-2,Root),FVector(X+3,Y+3,Top+1));
        if(!C.Bounds.ExpandBy(1.).Intersect(Crown))continue;
        TArray<FIntVector> Clear;
        bool Hit=false;
        for(int Z=Root;Z<=Top;Z++)for(int A=X-2;A<=X+2;A++)for(int B=Y-2;B<=Y+2;B++)
        {
            FIntVector P(A,B,Z);
            int Block=At(P);
            if(!Block || Data->Changes.Contains(Index(A,B,Z)))continue;
            if(Block==Cedar || Block==Birch)
            {
                if(A!=X || B!=Y || Z>Top-2)continue;
            }
            else if(Z<Root+2 || !(Block==Needles || Block==Honey || (Block==Snow && Z>=Top-1 && At({A,B,Z-1})!=Loam)))continue;
            Clear.Add(P);
            if(!Hit)for(auto& Part:Parts)
                if(Part.Intersect(FBox(FVector(P),FVector(P)+FVector(1)))){Hit=true;break;}
        }
        if(!Hit)continue;
        TSet<FIntPoint> DirtyChunks;
        int CountFX=0;
        for(auto P:Clear)
        {
            int Key=Index(P.X,P.Y,P.Z);
            if(CountFX++%9==0)Burst(P,Cells[Key],false);
            Cells[Key]=Air; Data->Changes.Add(Key,Air);Disturb(P);Data->Fracture.Remove(Key);
            for(int A=(P.X+Origin-1)/Chunk;A<=(P.X+Origin+1)/Chunk;A++)
            for(int B=(P.Y+Origin-1)/Chunk;B<=(P.Y+Origin+1)/Chunk;B++)
                if(A>=0 && A<Across && B>=0 && B<Across)DirtyChunks.Add(FIntPoint(A,B));
        }
        for(auto K:DirtyChunks)if(Detail[K.X+Across*K.Y]==2)Rebuild(K.X,K.Y);
        Trees.Remove({X,Y});
        C.RamIn=1.35f;
        Sound(false,Cedar);
        Dirty=true;
        return true;
    }
    return false;
}
