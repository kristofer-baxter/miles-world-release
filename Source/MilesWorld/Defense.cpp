#include "Vale.h"

void AValePawn::Defense(Vale::Mesh& Parts,FIntVector P,int B,FIntVector Axis,bool On,float Slice)
{
    using namespace Vale;
    // Arm tips are rendered and tested in rotor space, never at their parked cells.
    if(B==Spikes && ArmedSpace.Contains(P))return;
    const FVector Base=FVector(P)+FVector(.5);
    if(BrokenTraps.Contains(P)){
        Parts.Box(Base*100+FVector(0,0,57),FVector(24,24,6),FColor(240,40,8,245));
        return;
    }
    const bool Beam=B==LaserBlock;
    const FVector D(Axis);
    FBox Zone(Base+FVector(-.48,-.48,.5),Base+FVector(.48,.48,1.05));
    const auto* Mount=B==Spikes?RotorOwners.Find(P):nullptr;
    if(Mount){
        const FVector Out(P-*Mount),Extent=FVector(.48)-Out.GetAbs()*.28;
        const FVector Tip=Base+Out*.7;
        Zone=FBox(Tip-Extent,Tip+Extent);
        On=true;
    }else if(Beam){
        Parts.Box((Base+D*.52)*100,FVector(12),On?FColor(255,52,34,255):FColor(95,14,26,52));
        if(!On)return;
        int Range=0;
        for(int I=1;I<=24;I++){
            auto Q=P+Axis*I;
            if(!In(Q)||(At(Q)&&At(Q)!=Water)||InFlight(Q))break;
            Range++;
        }
        if(!Range)return;
        FVector Mid=Base+D*(.5+Range*.5),Span=D.GetAbs()*(Range*.5);
        Zone=FBox(Mid-Span-FVector(.045),Mid+Span+FVector(.045));
        Parts.Box(Mid*100,Span*100+FVector(3),FColor(255,8,27,255));
        for(int J=0;J<Range;J+=2)
            Parts.Box((Base+D*(J+.6+FMath::Fmod(MachineClock*6, .8f)))*100,FVector(5),FColor(255,176,110,255));
        Parts.Box((Base+D*(Range+.47))*100,FVector(9),FColor(255,74,12,255));
    }else if(At(P+FIntVector(0,0,1)) && At(P+FIntVector(0,0,1))!=Water)return;
    bool Shut=false;
    for(int I=0;I<Herd.Num();I++){
        auto& A=Herd[I];
        if(!DefenseTarget(I) || !A.Bounds.Intersect(Zone))continue;
        if(Beam && !A.Hull.ContainsByPredicate([&](const FBox& H){return H.Intersect(Zone);}))continue;
        int Damage=FMath::Max(1,FMath::RoundToInt(Slice*(Beam?85:On?120:60)));
        if(B==Snare){
            float& Until=CaughtUntil.FindOrAdd(I);
            if(Until==0 || MachineClock>Until+1.5f){
                Until=MachineClock+(On?4.f:2.f);A.Windup=0;
                if(FVector::DistSquared(Data->Feet,Base)<225)Sound(true,Copper);
            }
            Shut|=Until>MachineClock;
            continue;
        }
        CreditHit(I,Damage,true);
        TrapHit(I,Damage);
    }
    if(!Shut)ListenForTrap(Zone);
    if(B==Spikes && !Mount)for(int X=-1;X<=1;X++)for(int Y=-1;Y<=1;Y++)for(int J=0;J<3;J++)
        Parts.Box(Base*100+FVector(30*X,30*Y,57+13*J),FVector(11-4*J,11-4*J,7),On?FColor(255,84,32,190):FColor(178+32*J,182+32*J,191+31*J,45));
    if(B==Snare)for(int Sign:{-1,1}){
        int Z=Shut?39:5;
        Parts.Box(Base*100+FVector(Sign*45,0,50+Z),FVector(4,43,Z),FColor(13,118,133,62));
        Parts.Box(Base*100+FVector(Sign*42,0,52+2*Z),FVector(7,44,4),FColor(46,255,214,255));
    }
}
bool AValePawn::DefenseTarget(int I) const
{
    const auto& A=Herd[I];
    if(I==44 || A.Pos.Z<0 || A.Rising>0 || A.Health<=0)return false;
    return A.Kind>=19?(A.Variant==200 && !Friendly(A.Kind-19)):
        A.Kind>=10 || A.Kind==7 || (A.Kind==0 && I%3==0) || A.Alert>0;
}

void AValePawn::TrapHit(int I,int Damage)
{
    auto& A=Herd[I];
    A.Health=FMath::Max(0,A.Health-Damage);
    if(!A.Health){
        Shatter(I);Stow(I);A.Wait=SiegeId>=0?3:25;
        if(Threat==I)Threat=-1;
        if(LastHit==I)TargetTime=0;
    }
}

void AValePawn::SweepTips(Vale::RotorAssembly& Group,FIntVector Load,FQuat Pose)
{
    const FVector Pivot=FVector(Load)+FVector(.5);
    for(int I=0;I<Herd.Num();I++){
        const auto& A=Herd[I];
        if(!DefenseTarget(I) || !A.Bounds.IsValid || Group.NextHit.FindRef(I)>MachineClock ||
            A.Bounds.ComputeSquaredDistanceToPoint(Pivot)>FMath::Square(Group.Radius+1))continue;
        for(const auto& Tip:Group.Tips){
            const FVector N(Tip.Value);
            const FVector Center=Pivot+Pose.RotateVector(FVector(Tip.Key-Load)+N*.18);
            // Three rows of teeth move at most .22 blocks per integration step.
            if(A.Bounds.ComputeSquaredDistanceToPoint(Center)>.81)continue;
            const FVector U=Pose.RotateVector(N.X?FVector::YAxisVector:FVector::XAxisVector)*.31;
            const FVector V=Pose.RotateVector(N)^U;
            const FVector Forward=Pose.RotateVector(N)*.12;
            auto Touches=[&](const FBox& Part){
                if(Part.ComputeSquaredDistanceToPoint(Center)>.81)return false;
                for(int X=-1;X<=1;X++)for(int Y=-1;Y<=1;Y++){
                    const FVector Point=Center+U*X+V*Y;
                    if(Part.ComputeSquaredDistanceToPoint(Point+Forward)<.04 ||
                       Part.ComputeSquaredDistanceToPoint(Point-Forward)<.04)return true;
                }
                return false;
            };
            if(A.Hull.Num()?A.Hull.ContainsByPredicate(Touches):Touches(A.Bounds)){
                Group.NextHit.Add(I,MachineClock+.25f);
                CreditHit(I,30,true);
                TrapHit(I,30);
                if(FVector::DistSquared(Data->Feet,Center)<225)Sound(true,Vale::Copper);
                break;
            }
        }
    }
}
