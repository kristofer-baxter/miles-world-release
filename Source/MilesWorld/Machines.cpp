#include "Vale.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

bool AValePawn::FreeCell(FIntVector P) const
{
    if(!Vale::In(P)||P.Z<=Vale::Bottom||InFlight(P))return false;
    FBox Box(FVector(P)+FVector(.001),FVector(P)+FVector(.999));
    return !Box.Intersect(FBox(Data->Feet-FVector(.3,.3,0),Data->Feet+FVector(.3,.3,1.8))) && !Occupied(Box) && Touching(Box)<0;
}

void AValePawn::Operate(FIntVector P)
{
    if(Visiting){CampAction(Request::Switch,P,0);return;}
    using namespace Vale;
    if(RepairTrap(P))return;
    int B=At(P);
    if(B==Hatch || B==Reliquary){if(SiegeId>=0)return;Enter(P);return;}
    if(B==Lever || B==LiveLever)Change(P,B==Lever?LiveLever:Lever,FortPieces.Contains(P));
    else if(B==Wire){
        int32& Channel=Data->Machines.FindOrAdd(P);
        Channel=Channel==1?0:1;
        Tell(Channel?TEXT("Violet wire   /   Channel 2"):TEXT("Copper wire   /   Channel 1"));
    }
    else if(B==Ram || B==LaserBlock || B==Rotor){
        auto& D=Data->Machines.FindOrAdd(P);
        if(D>=6 || (B==Rotor && Lit.Contains(P))){Tell(TEXT("Switch off before turning"));return;}
        D=(D+1)%6;
        Tell(FString(B==Rotor?TEXT("Motor   /   "):B==Ram?TEXT("Push   /   "):TEXT("Laser   /   "))+AxisNames[D]);
    }else if(B==ChargeBox || B==EchoBox){
        if(!Data->Fuses.Contains(P)){Data->Fuses.Add(P,3);Tell(TEXT("Fuse lit   /   Back up 10 blocks from all charges!"),3);}
    }else Tell(Lit.Contains(P)?TEXT("Powered"):TEXT("Connect to a switch"));
    Sound(true,Copper);CircuitTime=0;Dirty=true;
}

void AValePawn::Blast(FIntVector P,bool Echo)
{
    using namespace Vale;
    // Face-connected charges share one pressure front. Partition large chains into batches.
    TArray<FIntVector> Cluster={P};
    TSet<FIntVector> Seen={P};
    for(int I=0;I<Cluster.Num();I++)for(auto Axis:MachineAxes){
        FIntVector Q=Cluster[I]+Axis;
        if(Seen.Contains(Q) || (At(Q)!=ChargeBox && At(Q)!=EchoBox))continue;
        Seen.Add(Q);
        if(Cluster.Num()<64)Cluster.Add(Q);
        else Data->Fuses.Add(Q,.16f);
    }
    const int N=Cluster.Num();
    double Radius=FMath::Min(7.,FMath::Sqrt(10.)+.85*FMath::Log2(double(N)));
    double Reach=Radius+1.84;
    FVector OriginPoint=FVector(P)+FVector(.5);
    auto Distance=[&](FVector Point){
        double Best=1.e9;
        for(auto Q:Cluster)Best=FMath::Min(Best,FVector::Dist(Point,FVector(Q)+FVector(.5)));
        return Best;
    };
    TSet<int> Changed;
    auto Mark=[&](FIntVector Q){
        for(int A:{-1,1})for(int D:{-1,1})
            Changed.Add((Q.X+Origin+A)/Chunk+Across*((Q.Y+Origin+D)/Chunk));
    };
    TMap<FIntVector,int> Front;
    int Span=FMath::FloorToInt(Radius);
    for(auto Core:Cluster){
        bool Restore=At(Core)==EchoBox;
        SetCell(Core,Air);Mark(Core);
        for(int X=-Span;X<=Span;X++)for(int Y=-Span;Y<=Span;Y++)for(int Z=-Span;Z<=Span;Z++){
            int R=X*X+Y*Y+Z*Z;
            if(R>Radius*Radius+.001)continue;
            FIntVector Q=Core+FIntVector(X,Y,Z);
            int Code=2*R+int(Restore);
            if(int* Old=Front.Find(Q))*Old=FMath::Min(Code,*Old);
            else Front.Add(Q,Code);
        }
    }
    FRandomStream Rand(Index(P.X,P.Y,P.Z));
    Mesh Rubble;
    Scatter Trail;
    Trail.Debris=true;Trail.Time=2.25f;
    bool Visible=Distance(Data->Feet)<48;
    int Removed=0;
    for(auto& Entry:Front){
        auto Q=Entry.Key;
        int B=At(Q);
        if(!B||B==Water||B==Coal||B>=Bed||Q.Z<=Bottom||InFlight(Q))continue;
        int Key=Index(Q.X,Q.Y,Q.Z);
        int Original=(FortPieces.Contains(Q)?(1<<29):0)+B+(Data->Changes.Contains(Key)?256:0)+(Data->MovedNatural.Contains(Key)?512:0)+1024*Data->Fracture.FindRef(Key);
        SetCell(Q,Air);Mark(Q);Removed++;
        if(Entry.Value&1){
            Data->Recover.Add(Q,Original);
            Data->RestoreIn.Add(Q,6.f-1.5f*(Entry.Value/2)/(Radius*Radius));
        }
        if(Visible && Trail.Centers.Num()<384){
            FVector Center=FVector(Q)+FVector(.5);
            FVector Dir=(Center-OriginPoint).GetSafeNormal()+Rand.VRand()*.46;
            double Power=Rand.FRandRange(430,880)*Radius/3.16;
            FVector V=Dir*Power;
            V.Z=FMath::Abs(V.Z)*.56+Rand.FRandRange(250,600);
            Trail.Centers.Add(Center*100);Trail.Velocity.Add(V);
            FVector Extent(Rand.FRandRange(11,35));
            for(int Face=0;Face<6;Face++)Rubble.Face(Center*100,Extent,Face,Tile(B,Face==4?1:Face==5?-1:0),FColor(255,255,255,28));
        }
    }
    if(Survival)for(auto& E:Front)if(!(E.Value&1) && In(E.Key) && !At(E.Key))QueueDrop(E.Key);
    if(Trail.Centers.Num()){
        int Id=Bursts.IndexOfByPredicate([](const Scatter& S){return S.Time<=0;});
        if(Id<0){
            Id=Bursts.AddDefaulted();
            auto* MeshPart=NewObject<UProceduralMeshComponent>(this);
            MeshPart->SetCollisionEnabled(ECollisionEnabled::NoCollision);MeshPart->SetCastShadow(false);MeshPart->RegisterComponent();
            CloudsOfCubes.Add(MeshPart);
        }
        Rubble.Finish(CloudsOfCubes[Id],0,Land);
        Trail.Vertices=MoveTemp(Rubble.Vertices);Bursts[Id]=MoveTemp(Trail);
    }
    if(Test)UE_LOG(LogTemp,Display,TEXT("CHAIN charges=%d radius=%.2f cells=%d"),N,Radius,Removed);
    if(Visible)for(auto D:MachineAxes)Burst(P+D,Echo?Frost:Gold,false);
    for(int Id:Changed)if(Detail.IsValidIndex(Id)&&Detail[Id]==2)Rebuild(Id%Across,Id/Across);
    if(Distance(Data->Feet)<32)Sound(false,Coal);
    for(int I=0;I<Residents.Num();I++){
        auto& Worker=Residents[I];
        if(Worker.Active && Distance(Worker.Feet+FVector(0,0,1))<=Radius)
            LoseResident(I/2,I);
    }
    for(int I=53;I<85 && I<Herd.Num();I++)if(Herd[I].Pos.Z>=0 && Distance(Herd[I].Pos+FVector(0,0,1))<=Radius){
        LoseResident((I-53)/8);Stow(I);
        if(Threat==I)Threat=-1;
        if(LastHit==I)TargetTime=0;
    }
    for(int I=0;I<Data->Towns.Num();I++)if(Distance(FVector(Data->Towns[I]))<30)Living[I]=Standing(I);
    if(!Survival)return;
    for(int I=0;I<Herd.Num();I++){
        auto& C=Herd[I];if((C.Kind>=19 && (C.Variant!=200 || Friendly(C.Kind-19))) || I==44||C.Pos.Z<0 || C.Rising>0)continue;
        double Range=1.e9;
        for(auto Q:Cluster){auto O=FVector(Q)+FVector(.5);Range=FMath::Min(Range,FVector::Dist(C.Bounds.GetClosestPointTo(O),O));}
        if(Range>=Reach)continue;
        C.Health=FMath::Max(0,C.Health-int((Reach-Range)*55));C.Alert=5;
        if(!C.Health){Shatter(I);Stow(I);C.Wait=25;if(Threat==I)Threat=-1;if(LastHit==I)TargetTime=0;}
    }
    double Dist=Distance(Data->Feet+FVector(0,0,1));
    if(Dist<Reach && Grace<=0){
        Health-=float((Reach-Dist)*17*(100-Protection())*.01);Flash=.45f;Recovery=8;
        if(Health<=0){if(SiegeId>=0){FallInSiege();return;}Homeward();Health=100;Grace=6;Tell(TEXT("Back at camp"));}
    }
}

void AValePawn::MachineTick(float Dt)
{
    using namespace Vale;
    MachineClock+=Dt;DriveRotors(Dt);CircuitTime-=Dt;if(CircuitTime>0)return;
    float Slice=.1f-CircuitTime;CircuitTime=.1f;
    TArray<FIntVector> PendingKeys;
    Data->RestoreIn.GetKeys(PendingKeys);
    TSet<int> Updates;
    int SparkBudget=7;bool Chimed=false;
    for(auto P:PendingKeys){
        float& Remaining=Data->RestoreIn[P];
        Remaining-=Slice;
        if(SparkBudget>0 && Remaining<=.32f && Remaining+Slice>.32f && FVector::DistSquared(Data->Feet,FVector(P))<24*24){
            SparkBudget--;Burst(P,Mint,true);
            for(int I=1;I<=4;I++){
                auto& Chip=Fragments[(Cursor-I)%36];
                Chip.Vel=((FVector(P)+FVector(.5))*100-Chip.Pos)/.32+FVector(0,0,158);
            }
        }
        if(Remaining>0 || !FreeCell(P))continue;
        if(At(P) && At(P)!=Water){Data->RestoreIn.Remove(P);Data->Recover.Remove(P);continue;}
        int Code=Data->Recover.FindRef(P),Key=Index(P.X,P.Y,P.Z);
        SetCell(P,Code&255,(Code&(1<<29))!=0);
        Code&=~(1<<29);
        if(!(Code&256))Data->Changes.Remove(Key);
        if(Code&512)Data->MovedNatural.Add(Key);
        if(Code>=1024)Data->Fracture.Add(Key,Code/1024);
        if(!Chimed && (Key&7)==0 && FVector::Dist(Data->Feet,FVector(P))<12){Sound(true,Mint);Chimed=true;}
        for(int A=-1;A<=1;A+=2)for(int D=-1;D<=1;D+=2)
            Updates.Add((P.X+Origin+A)/Chunk+Across*((P.Y+Origin+D)/Chunk));
    }
    for(int Id:Updates)if(Detail.IsValidIndex(Id)&&Detail[Id]==2)Rebuild(Id%Across,Id/Across);
    Data->Fuses.GetKeys(PendingKeys);
    for(auto P:PendingKeys)if(Data->Fuses.Contains(P) && (Data->Fuses[P]-=Slice)<=0){
        Data->Fuses.Remove(P);
        if(At(P)==EchoBox||At(P)==ChargeBox)Blast(P,At(P)==EchoBox);
    }
    Lit.Reset();
    Data->Machines.GetKeys(PendingKeys);
    // Switches and loads have universal terminals. Only matching wires join.
    auto Joins=[&](FIntVector A,FIntVector B){
        return Data->Machines.Contains(B) && (At(A)!=Wire || At(B)!=Wire ||
            (Data->Machines.FindRef(A)==1)==(Data->Machines.FindRef(B)==1));
    };
    TMap<FIntVector,int> Steps;
    TArray<FIntVector> Bus;
    for(auto P:PendingKeys)if(At(P)==LiveLever){Bus.Add(P);Lit.Add(P);}
    for(int I=0;I<Bus.Num();I++)for(auto D:MachineAxes){
        auto Q=Bus[I]+D;
        if(Lit.Contains(Q)||!Joins(Bus[I],Q)||At(Q)==Lever)continue;
        Lit.Add(Q);
        if(At(Q)==Wire){Steps.Add(Q,Steps.FindRef(Bus[I])+1);Bus.Add(Q);}
    }
    // Mount before drawing defenses, independent of switch/placement order.
    for(auto Motor:PendingKeys)if(At(Motor)==Rotor && Lit.Contains(Motor) &&
        FVector::DistSquared(FVector(Motor),Data->Feet)<48*48){
        auto Axis=MachineAxes[Data->Machines.FindRef(Motor)%6];
        if(At(Motor+Axis)==Spikes && !InFlight(Motor+Axis))StartRotor(Motor,Axis);
    }
    for(double& R:TrapRangeSq)R=81.;
    Mesh Parts,FortParts;
    for(auto P:PendingKeys){
        int B=At(P);
        bool On=Lit.Contains(P);
        if(On && (B==Rotor || B==Ram || B==LaserBlock))CompleteStep(16);
        int State=Data->Machines.FindRef(P);
        if(B==Ram){
            bool Pulsing=false;
            for(auto Axis:MachineAxes)if(At(P+Axis)==Rotor && Lit.Contains(P+Axis))Pulsing=true;
            if(Pulsing){On=FMath::Fmod(MachineClock,1.6f)<.8f;if(On)Lit.Add(P);else Lit.Remove(P);}
            auto D=MachineAxes[State%6],Q=P+D;
            if(On && State<6 && FreeCell(Q)){
                int Block=At(Q);
                auto Beyond=Q+D;
                if(Block && Block<Practice && Block!=Water && Block!=Coal && !At(Beyond) && FreeCell(Beyond)){
                    bool Natural=!Data->Changes.Contains(Index(Q.X,Q.Y,Q.Z))||Data->MovedNatural.Contains(Index(Q.X,Q.Y,Q.Z));
                    Change(Beyond,Block,FortPieces.Contains(Q));
                    if(Natural)Data->MovedNatural.Add(Index(Beyond.X,Beyond.Y,Beyond.Z));
                    Change(Q,Air);
                }
                if(!At(Q)){Change(Q,Shaft);Data->Machines[P]=State+6;}
            }else if(!On && State>=6){
                if(At(Q)==Shaft)Change(Q,Air);
                Data->Machines[P]=State-6;
            }
        }
        if(On && (B==ChargeBox||B==EchoBox) && !Data->Fuses.Contains(P))Operate(P);
        if(FVector::DistSquared(FVector(P),Data->Feet)>48*48)continue;
        FVector C=FVector(P)*100+FVector(50);
        FColor Hue=On?FColor(35,252,198,255):FColor(201,82,14,33);
        if(B==Ram)Parts.Box(C+FVector(MachineAxes[State%6])*53,FVector(12),Hue);
        if(B==Rotor){
            const FIntVector Axis=MachineAxes[State%6], Load=P+Axis;
            const FVector N(Axis);
            const FVector U=Axis.X ? FVector::YAxisVector : FVector::XAxisVector;
            const FVector V=FVector::CrossProduct(N,U);
            const FVector Along=N.GetAbs(),AcrossFace=U.GetAbs()+V.GetAbs();
            const int Material=At(Load);
            if(On && Material && Material<Practice && Material!=Water && Material!=Coal && !InFlight(Load))
                StartRotor(P,Axis);
            // A single contrasting tooth makes the direction clear even without a load.
            if(!Material){
                double A=On?MachineClock*PI*.625:0;
                Parts.Box(C+N*54,AcrossFace*14+Along*5,Hue);
                for(int J=0;J<8;J++){
                    double T=A+J*PI/4;
                    Parts.Box(C+N*54+(U*FMath::Cos(T)+V*FMath::Sin(T))*31,AcrossFace*8+Along*5,
                        J==0?FColor(255,165,30,220):Hue);
                }
            }
            // Arrow on each casing side points at the output, even before wiring.
            for(FVector Normal:{U,-U,V,-V}){
                FVector Tip=C+Normal*51+N*36;
                FVector Tangent=FVector::CrossProduct(N,Normal);
                Parts.Box(Tip,FVector(3),Hue);
                for(double Sign:{-1.,1.})for(int K=1;K<=2;K++)
                    Parts.Box(Tip+(Tangent*Sign-N)*(5*K),FVector(3),Hue);
            }
        }
        if(B>=LaserBlock){
            bool Fade=FortSight && FortPieces.Contains(P) && B!=LaserBlock;
            Defense(Fade?FortParts:Parts,P,B,MachineAxes[State%6],On,Slice);
        }
        if(B==Beacon && On)Parts.Box(C,FVector(51),FColor(255,210,47,255));
        if(B==Wire){
            const bool Violet=State==1;
            const FColor Track=Violet?(On?FColor(184,67,255,135):FColor(94,40,145,10)):
                (On?FColor(16,232,170,125):FColor(192,70,12,9));
            const bool Pulse=On && (int(MachineClock*7)-Steps.FindRef(P))%5==0;
            FIntVector Links[6];
            int CountLinks=0;
            for(auto D:MachineAxes)if(Joins(P,P+D))Links[CountLinks++]=D;
            const FIntVector Faces[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
            for(int F=0;F<6;F++){
                const int FaceBlock=At(P+Faces[F]);
                if(FaceBlock && FaceBlock!=Water)continue;
                const FVector N(Faces[F]),Plane=FVector(1)-N.GetAbs();
                const FVector Center=C+N*50.5;
                for(int I=0;I<CountLinks;I++){
                    const FVector Dir(Links[I]);
                    if(FVector::DotProduct(N,Dir)!=0)continue;
                    Parts.Face(Center+Dir*31,Plane*9+Dir.GetAbs()*10,F,White,Track);
                }
                Parts.Face(Center+N*.3,Plane*13,F,White,Track);
                Parts.Face(Center+N*.6,Plane*(Violet?6:8),F,White,
                    Pulse?FColor(255,248,190,240):On?FColor(156,223,255,105):FColor(14,19,35,3));
            }
        }
        if(Data->Fuses.Contains(P))Parts.Box(C+FVector(0,0,61),FVector(8,8,12),FColor(255,50,6,255));
    }
    for(const auto& Pair:Rotors){
        const auto* Group=Assemblies.Find(Pair.Key);
        if(!Group || Group->Paused || !Pair.Value)continue;
        const FQuat Pose=Pair.Value->GetComponentQuat();
        for(const auto& Tip:Group->Tips){
            if(BrokenTraps.Contains(Tip.Key))continue;
            FVector Point=FVector(Pair.Key)+FVector(.5)+Pose.RotateVector(FVector(Tip.Key-Pair.Key)+FVector(Tip.Value)*.18);
            ListenForTrap(FBox(Point-FVector(.3),Point+FVector(.3)));
        }
    }
    PlayTrapTicks();
    if(!MachineArt && (Parts.Vertices.Num() || FortParts.Vertices.Num())){
        MachineArt=NewObject<UProceduralMeshComponent>(this);MachineArt->SetCollisionEnabled(ECollisionEnabled::NoCollision);MachineArt->RegisterComponent();
    }
    if(MachineArt)Parts.Finish(MachineArt,0,Land);
    if(MachineArt && FortSight)FortParts.Finish(MachineArt,1,FortSight);
}