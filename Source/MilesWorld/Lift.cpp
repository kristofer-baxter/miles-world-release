#include "Vale.h"
#include "ProceduralMeshComponent.h"

namespace {
constexpr int MaxReach=16, MaxPieces=256;
int DotCell(FIntVector A,FIntVector B){return A.X*B.X+A.Y*B.Y+A.Z*B.Z;}

// A rotor spins about a grid axis. Every cube and the player share that axis,
// so testing the three world axes and the rotated cube axes is sufficient.
bool HitsRider(const Vale::RotorAssembly& Group,FIntVector Load,FQuat Rotation,FVector Feet)
{
    const FVector Player=Feet+FVector(0,0,.9)-(FVector(Load)+FVector(.5));
    if(Player.SizeSquared()>FMath::Square(Group.Radius+2))return false;
    const FVector Half(.299,.299,.899);
    if(Group.Spindle){
        const FVector D=Player.GetAbs();
        return D.X<.799 && D.Y<.799 && D.Z<1.399;
    }
    const auto X=Rotation.GetAxisX(),Y=Rotation.GetAxisY(),Z=Rotation.GetAxisZ();
    const FVector Bounds=Half+(X.GetAbs()+Y.GetAbs()+Z.GetAbs())*.5;
    const FVector Local=Rotation.UnrotateVector(Player);
    const FVector Ext(.5+(Half|X.GetAbs()),.5+(Half|Y.GetAbs()),.5+(Half|Z.GetAbs()));
    for(auto Cell:Group.Blocks){
        const FVector Offset(Cell-Load);
        FVector D=(Local-Offset).GetAbs();
        if(D.X>=Ext.X || D.Y>=Ext.Y || D.Z>=Ext.Z)continue;
        D=(Player-Rotation.RotateVector(Offset)).GetAbs();
        if(D.X<Bounds.X && D.Y<Bounds.Y && D.Z<Bounds.Z)return true;
    }
    return false;
}
}

bool AValePawn::RotorOverlap(FVector Feet) const
{
    for(const auto& Pair:Rotors)
        if(HitsRider(Assemblies.FindChecked(Pair.Key),Pair.Key,Pair.Value->GetComponentQuat(),Feet))return true;
    return false;
}

void AValePawn::RefreshRotor(const Vale::RotorAssembly& Group)
{
    using namespace Vale;
    TSet<int> Changed;
    for(auto P:Group.Blocks)for(int X:{-1,1})for(int Y:{-1,1}){
        FIntVector Q=P+FIntVector(X,Y,0);
        if(In(Q))Changed.Add((Q.X+Origin)/Chunk+Across*((Q.Y+Origin)/Chunk));
    }
    for(int Id:Changed)if(Detail[Id]==2)Rebuild(Id%Across,Id/Across);
    LampTimer=0;
}

void AValePawn::StartRotor(FIntVector Motor,FIntVector Axis)
{
    using namespace Vale;
    const auto Load=Motor+Axis;
    MotorFaults.Remove(Motor);
    RotorAssembly Group;
    const bool SpikeHead=At(Load)==Spikes;
    Group.Spindle=SpikeHead;
    // A compact spindle fits inside one cell even at 45 degrees.
    // Keep its pedestal fixed and leave the outward face clear for the teeth.
    if(SpikeHead && (!In(Load+Axis)||InFlight(Load+Axis)||(At(Load+Axis)&&At(Load+Axis)!=Water)))return;
    TSet<FIntVector> Joined;
    // The motor plane separates the rotating build from the fixed frame.
    // Only player-built material can propagate the connection into more cells.
    Joined.Add(Load);Group.Blocks.Add(Load);
    for(int I=0;!SpikeHead && I<Group.Blocks.Num();I++){
        auto P=Group.Blocks[I];
        if(InFlight(P)){MotorFaults.Add(Motor,TEXT("Move away from the other rotor"));return;}
        if(Group.Tips.Contains(P))continue;
        for(auto D:MachineAxes){
            auto Q=P+D, R=Q-Load;
            if(!In(Q)||DotCell(R,Axis)<0||Joined.Contains(Q))continue;
            int B=At(Q),Key=Index(Q.X,Q.Y,Q.Z);
            if(!B||(B>=Practice && B!=Spikes)||B==Water||B==Coal||!Data->Changes.Contains(Key)||Data->MovedNatural.Contains(Key))continue;
            if(Group.Blocks.Num()>=MaxPieces || DotCell(R,R)>MaxReach*MaxReach){
                MotorFaults.Add(Motor,TEXT("Shorten arms to 16 blocks and 256 pieces total"));return;
            }
            if(B==Spikes)Group.Tips.Add(Q,D);
            Joined.Add(Q);Group.Blocks.Add(Q);
        }
    }

    const FIntVector U=Axis.X?MachineAxes[2]:MachineAxes[1];
    const FIntVector V=Axis.Z?MachineAxes[2]:MachineAxes[0];
    // In each slice a spinning square covers an annulus. Use doubled grid
    // coordinates to compare squared radii exactly, excluding mere tangency.
    struct Ring {int Inner,Outer;};
    auto Band=[](int X,int Y){
        X=2*FMath::Abs(X);Y=2*FMath::Abs(Y);
        return Ring{FMath::Square(FMath::Max(0,X-1))+FMath::Square(FMath::Max(0,Y-1)),
                    FMath::Square(X+1)+FMath::Square(Y+1)};
    };
    TMap<int,TArray<Ring>> Slices;
    for(auto Q:Group.Blocks){
        auto R=Q-Load;
        Slices.FindOrAdd(DotCell(R,Axis)).Add(Band(DotCell(R,U),DotCell(R,V)));
        Group.Radius=FMath::Max(Group.Radius,FVector(R).Size());
    }
    if(SpikeHead){
        Group.Sweep.Add(Load);
        Group.Sweep.Add(Load+Axis);
        Slices.Reset();
    }
    for(auto& Slice:Slices){
        int MaxRadius=0;
        for(auto B:Slice.Value)MaxRadius=FMath::Max(MaxRadius,B.Outer);
        const int LimitXY=FMath::CeilToInt(FMath::Sqrt(double(MaxRadius))*.5+.5);
        for(int X=-LimitXY;X<=LimitXY;X++)for(int Y=-LimitXY;Y<=LimitXY;Y++){
            auto TestBand=Band(X,Y);
            if(!Slice.Value.ContainsByPredicate([&](Ring R){return R.Inner<TestBand.Outer && TestBand.Inner<R.Outer;}))continue;
            auto Q=Load+Axis*Slice.Key+U*X+V*Y;
            if(!In(Q)||InFlight(Q)||(!Joined.Contains(Q)&&At(Q)&&At(Q)!=Water)){
                MotorFaults.Add(Motor,!In(Q)?FString(TEXT("Move away from the world edge")):
                    InFlight(Q)?FString(TEXT("Move away from the other rotor")):
                    FString::Printf(TEXT("Clear %s at %d, %d, %d"),Name(At(Q)),Q.X,Q.Y,Q.Z));
                return;
            }
            Group.Sweep.Add(Q);
        }
    }
    for(auto Q:Group.Sweep){RotorSpace.Add(Q);if(Group.Tips.Num())ArmedSpace.Add(Q);}
    Mesh M;
    for(auto Q:Group.Blocks){
        RotorOwners.Add(Q,Motor);
        int Material=At(Q);
        if(SpikeHead)continue;
        FVector Center=FVector(Q-Load)*100;
        if(const auto* Direction=Group.Tips.Find(Q)){
            // Recess the teeth into the terminal cell to keep clearance exact.
            const FVector Out(*Direction),Depth=Out.GetAbs(),Plane=FVector(1)-Depth;
            const FVector A=Out.X?FVector::YAxisVector:FVector::XAxisVector,B=Out^A;
            M.Box(Center-Out*31,Plane*49+Depth*19,FColor(34,52,79,28));
            M.Box(Center-Out*18,Plane*50+Depth*5,FColor(255,146,24,105));
            for(int X=-1;X<=1;X++)for(int Y=-1;Y<=1;Y++)for(int J=0;J<3;J++)
                M.Box(Center+A*(31*X)+B*(31*Y)+Out*(-2+20*J),Plane*(13-4*J)+Depth*10,
                    J==2?FColor(255,204,65,175):FColor(252,48+J*37,15,80));
            continue;
        }
        const FIntVector Faces[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
        for(int Face=0;Face<6;Face++)if(!Joined.Contains(Q+Faces[Face]) || Group.Tips.Contains(Q+Faces[Face]))
            M.Face(Center,FVector(50),Face,Tile(Material,Faces[Face].Z),FColor(255,255,255,Material==Lantern?255:19));
    }
    const FVector N(Axis),Along=N.GetAbs(),AcrossFace=FVector(1)-Along;
    if(SpikeHead){
        const FVector A(U),B(V);
        M.Box(-N*4,AcrossFace*34+Along*46,FColor(32,56,82,25));
        M.Box(N*41,AcrossFace*35+Along*4,FColor(245,118,19,90));
        M.Box(N*46,AcrossFace*32+Along*4,FColor(55,76,102,32));
        for(int X=-1;X<=1;X++)for(int Y=-1;Y<=1;Y++)for(int J=0;J<3;J++){
            const auto Color=X==1 && Y==1?FColor(44,255,222,190):
                (J==2?FColor(255,211,84,170):FColor(252,55+J*37,15,85));
            M.Box(A*(X*22)+B*(Y*22)+N*(57+13*J),AcrossFace*(9-3*J)+Along*7,Color);
        }
    }else{
    M.Box(-N*46,AcrossFace*51+Along*4,FColor(38,54,74,35));
    M.Box(-N*45,AcrossFace*51.5+Along*1.6,FColor(247,156,32,110));
    M.Box(FVector(U)*51-N*41,FVector(U)*2+FVector(V)*9+Along*5,FColor(50,255,207,255));
    M.Box(N*51+FVector(U)*30,AcrossFace*7+Along*2,FColor(255,174,39,150));
    }
    auto* Wheel=NewObject<UProceduralMeshComponent>(this);
    Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Wheel->RegisterComponent();
    M.Finish(Wheel,0,Rich && Surface?Surface.Get():Land.Get());
    Wheel->SetWorldLocation((FVector(Load)+FVector(.5))*100);
    Rotors.Add(Load,Wheel);
    Group.Revision=BlockRevision;
    RefreshRotor(Group);
    Assemblies.Add(Load,MoveTemp(Group));
}

void AValePawn::DriveRotors(float Dt)
{
    using namespace Vale;
    if(Dt<=0)return;
    for(auto It=Rotors.CreateIterator();It;++It){
        const auto Load=It.Key(),Motor=RotorOwners.FindChecked(Load),Axis=Load-Motor;
        auto* Wheel=It.Value().Get();
        auto& Group=Assemblies.FindChecked(Load);
        bool Stop=At(Motor)!=Rotor || !Lit.Contains(Motor) || Axis!=MachineAxes[Data->Machines.FindRef(Motor)%6] ||
           FVector::DistSquared(FVector(Motor),Data->Feet)>=48*48;
        if(Group.Revision!=BlockRevision){
            Group.Revision=BlockRevision;
            for(auto Q:Group.Sweep)if((At(Q)!=Air && At(Q)!=Water)!=RotorOwners.Contains(Q)){Stop=true;break;}
        }
        if(Stop){
            // Do not park a blade inside someone walking through the original footprint.
            if(HitsRider(Group,Load,FQuat::Identity,Data->Feet)){Group.Paused=true;continue;}
            Wheel->DestroyComponent();
            for(auto Q:Group.Blocks)RotorOwners.Remove(Q);
            for(auto Q:Group.Sweep){RotorSpace.Remove(Q);ArmedSpace.Remove(Q);}
            It.RemoveCurrent();
            RefreshRotor(Group);
            Assemblies.Remove(Load);
            continue;
        }
        const FVector Pivot=FVector(Load)+FVector(.5);
        const double Angle=FMath::DegreesToRadians(112.5*Dt);
        const int Steps=FMath::Max(1,FMath::CeilToInt(Angle*(Group.Radius+1)/.22));
        const FQuat Delta(FVector(Axis),Angle/Steps);
        Group.Paused=false;
        for(int J=0;J<Steps;J++){
            const FQuat Current=Wheel->GetComponentQuat(),Next=(Delta*Current).GetNormalized();
            const bool Riding=Axis.Z==1 && !Data->Flying && Speed.Z<=0 &&
                HitsRider(Group,Load,Current,Data->Feet-FVector(0,0,.015));
            FVector Feet=Riding?Pivot+Delta.RotateVector(Data->Feet-Pivot):Data->Feet;
            if(HitsRider(Group,Load,Next,Feet)){Group.Paused=true;break;}
            Wheel->SetWorldRotation(Next);
            if(Riding){
                if(Overlap(Feet)){Wheel->SetWorldRotation(Current);Group.Paused=true;break;}
                Data->Feet=Feet;SetActorLocation(Feet*100);
            }
            if(Group.Tips.Num())SweepTips(Group,Load,Next);
        }
    }
}
