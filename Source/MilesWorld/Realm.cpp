#include "StrikeMotion.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace {
FIntVector Tomb(FIntVector Gate){return {Gate.X,Gate.Y,4};}
const TCHAR* Prizes[]={TEXT("Cinder heart"),TEXT("Pearl of rain"),TEXT("Deep root"),TEXT("Gale crown")};
const int Emblems[]={Vale::Coral,Vale::Ocean,Vale::Mint,Vale::Plum};
}

const TCHAR* AValePawn::RelicName(int I){return Prizes[I];}

bool AValePawn::CrownedTown(int I) const
{
    return Data->Owners.Contains(I+1) || Data->Owners.Contains(I+6);
}

void AValePawn::Chambers()
{
    using namespace Vale;
    if(Data->Towns.Num()!=4)return;
    if(Data->Population.Num()!=4)Data->Population.Init(2,4);
    Data->Growth.SetNumZeroed(4);Data->Quarry.SetNumZeroed(4);
    Data->Trek.SetNumZeroed(4);Data->Tamed.SetNumZeroed(4);
    Data->Slain.SetNumZeroed(4);Data->Owners.SetNumZeroed(4);
    for(int I=0;I<4;I++){
        if(!Data->Vaults.IsValidIndex(I)){
            FRandomStream R(WorldSeed+19237+I*799);
            for(int Try=0;Try<700;Try++){
                FVector Point=FVector(Data->Towns[I])+FRotator(0,R.FRand()*360,0).Vector()*R.RandRange(65,151);
                if(!FindGround(Point)||Point.Z<17 || Point.Z>50)continue;
                FIntVector Gate(FMath::FloorToInt32(Point.X),FMath::FloorToInt32(Point.Y),int(Point.Z));
                if(!In(Gate+FIntVector(14,14,0))||!In(Gate-FIntVector(14,14,0)))continue;
                bool Clear=true;
                for(auto T:Data->Towns)if(FVector::Dist2D(Point,FVector(T))<55)Clear=false;
                for(auto T:Data->Vaults)if(FVector::Dist2D(Point,FVector(T))<45)Clear=false;
                for(auto Entry:Data->Changes){
                    int K=(Entry.Key%(Size*Size)+Size*Size)%(Size*Size);
                    if(FMath::Abs(K%Size-Origin-Gate.X)<12 && FMath::Abs(K/Size-Origin-Gate.Y)<12){Clear=false;break;}
                }
                if(!Clear)continue;
                Data->Vaults.Add(Gate);Dirty=true;break;
            }
            if(!Data->Vaults.IsValidIndex(I))break;
        }
        auto Gate=Data->Vaults[I],O=Tomb(Gate);
        auto Put=[&](FIntVector P,int B){Cells[Index(P.X,P.Y,P.Z)]=B;};
        for(int X=-9;X<=9;X++)for(int Y=-7;Y<=7;Y++)for(int Z=-1;Z<=6;Z++){
            int A=FMath::Abs(X),B=FMath::Abs(Y);
            int TileId=Air;
            if(Z==-1 || Z==6 || A==9 || B==7)TileId=(X+Y+Z)%5?Slate:Moss;
            if(Z==-1 && (B==1 || A==6))TileId=Emblems[I];
            if(A==4 && B==5)TileId=Z==3?Lantern:Z%3?Marble:Emblems[I];
            if((A==8 && B==4 || B==6 && X==0) && Z==2)TileId=Lantern;
            Put(O+FIntVector(X,Y,Z),TileId);
        }
        Put(O+FIntVector(-8,0,0),Hatch);
        Put(O+FIntVector(7,0,0),Gold);Put(O+FIntVector(7,0,1),Reliquary);
        for(int D:{-1,1}){
            for(int Z=-2;Z<3;Z++)Put(Gate+FIntVector(0,2*D,Z),Z==1?Emblems[I]:Moss);
            Put(Gate+FIntVector(0,2*D,3),Slate);
        }
        Put(Gate,Hatch);
    }
}

int AValePawn::RemainingGuards(int Room) const
{
    int Mask=Data->Slain[Room] | (Survival?0:TaggedGuardians);
    return 8-FMath::CountBits64(uint64(Mask & 255));
}

void AValePawn::Enter(FIntVector P)
{
    using namespace Vale;
    for(int I=0;I<Data->Vaults.Num();I++){
        auto Gate=Data->Vaults[I],O=Tomb(Gate);
        if(P==O+FIntVector(7,0,1)){
            int& Holder=Data->Owners[I];
            // 0..4 preserve the original village claim. Adding 5 records
            // the player's independent, one-time reward in the same save.
            if(Holder>=5){Tell(TEXT("Relic already claimed"));return;}
            if(ActiveVault!=I || RemainingGuards(I)>0){
                Tell(FString::Printf(TEXT("%s %d more guardians"),Survival?TEXT("Defeat"):TEXT("Tag"),RemainingGuards(I)));
                return;
            }
            Holder+=5;Data->Relics++;Dirty=true;Census=0;
            Discover(I,-1);return;
        }
        if(P!=Gate && P!=O+FIntVector(-8,0,0))continue;
        for(int J=0;J<16;J++){
            FIntVector Pad=P==Gate?O+FIntVector(-7+J/4,J%4-1,0):Gate+FIntVector(0,0,1+J);
            FVector Where=FVector(Pad)+FVector(.5,.5,.002);
            if(Overlap(Where)||!At(Pad-FIntVector(0,0,1)))continue;
            Data->Feet=Where;Speed=FVector::ZeroVector;Data->Look=FRotator(-4,0,0);Grace=4;Dirty=true;
            Stream(true);Tell(P==Gate?FString(TEXT("Crypt   /   "))+Prizes[I]:FString(TEXT("Back outside")),3);return;
        }
        Tell(TEXT("Clear the doorway first"));return;
    }
}

void AValePawn::LoseResident(int I,int Named)
{
    if(!Data->Population.IsValidIndex(I) || !Data->Population[I])return;
    if(Named>=0){
        if(!Present(Named))return;
        Data->Departed|=1<<Named;
        Residents[Named].Active=false;
        if(People.IsValidIndex(Named))People[Named]->SetVisibility(false,true);
        if(Neighbor==Named)Neighbor=-1;
        Exchange.Empty();
    }else if(Data->Population[I]<=Founders(I))return;
    Data->Population[I]--;Data->Growth[I]=0;Dirty=true;
    if(Data->Population[I]<4)RouteType[I]=0;
    if(!Data->Population[I])Living[I]=false;
    Census=0;
}

bool AValePawn::Standing(int I) const
{
    if(!Data->Population[I])return false;
    int N=Data->Built[I],Intact=0;
    if(N<12)return true;
    for(int J=0;J<N;J++){
        auto E=PlansByTown[I][J];
        if(At(E.Key)==E.Value && ++Intact>N/5)return true;
    }
    return false;
}
int AValePawn::Might(int I) const
{
    if(!Living[I] || !Data->Population[I])return 0;
    int Score=Data->Population[I]+Data->Tamed[I]*2;
    for(int Holder:Data->Owners)if(Holder%5==I+1)Score+=24;
    return Score;
}

int AValePawn::PatrolTier(int Town) const
{
    return Data->Quarry.IsValidIndex(Town)?FMath::Clamp(Data->Quarry[Town],0,6):0;
}

// Separate from player aggro. A city duel must never make a neutral hunter hostile.
bool AValePawn::Skirmish(int Id,float Dt,FVector& Goal,bool SeekPrey)
{
    auto& A=Herd[Id];
    int Town=A.Kind-19;
    int Opponent=-1;
    double Best=15;
    if(Data->Season>=FirstRaid && Eligible(Town) && SiegeId<0){
        for(int J=53;J<Herd.Num();J++){
            const auto& B=Herd[J];
            if(!B.Scout() || B.Kind==A.Kind || B.Pos.Z<0 || B.Health<=0 || !Eligible(B.Kind-19))continue;
            double D=FVector::Dist(A.Pos,B.Pos);
            FVector Impact;
            if(D>=Best || Strike(A.Pos+FVector(0,0,1.2),B.Pos+FVector(0,0,1.2),0,Impact,0,true))continue;
            Best=D;Opponent=J;
        }
    }
    if(Opponent<0 && SeekPrey){
        // Stay on a quarry during the wind-up. A rival patrol still takes priority.
        for(int J=0;J<38;J++){
            auto& Prey=Herd[J];
            if(Prey.Pos.Z<0 || Prey.Health<=0 || Prey.Hull.IsEmpty())continue;
            double D=FVector::Dist(A.Pos,Prey.Pos);
            if(D<Best){Best=D;Opponent=J;}
        }
        if(A.DuelTarget>=0 && A.DuelTarget<38){
            auto& Quarry=Herd[A.DuelTarget];
            if(Quarry.Pos.Z>=0 && Quarry.Health>0 && FVector::Dist(A.Pos,Quarry.Pos)<Best+1.5)
                Opponent=A.DuelTarget;
        }
    }
    if(Opponent!=A.DuelTarget){A.DuelTarget=Opponent;A.ClashDraw=0;}
    if(Opponent<0)return false;
    auto& B=Herd[Opponent];
    Goal=B.Pos;
    Vale::PatrolGear Kit(A,Id);
    const bool WildlifeTarget=Opponent<38;
    FVector Contact=B.Pos+FVector(0,0,1);
    if(WildlifeTarget){
        FVector OriginPoint=A.Pos+FVector(0,0,1.12),Hit;
        Best=MAX_dbl;
        for(const auto& Part:B.Hull){
            FVector P=Part.GetClosestPointTo(OriginPoint);
            double D=FVector::Dist(P,OriginPoint);
            if(D<Best){Best=D;Contact=P;}
        }
        if(Best>Kit.Reach || Strike(OriginPoint,Contact,0,Hit,0,true)){A.ClashDraw=0;return true;}
    }else if(Best>Kit.Reach+.52){A.ClashDraw=0;return true;}
    Goal=A.Pos;
    FVector Here=A.Pos;
    Fit(Id,Here,(B.Pos-A.Pos).Rotation().Yaw,true);
    if(A.ClashWait>0)return true;
    if(A.ClashDraw<=0){A.BeginBlow(Id);A.ClashDraw=Kit.Draw;return true;}
    float Volume=FMath::Clamp(1.f-float(FVector::Dist(A.Pos,Data->Feet))/32.f,0.f,1.f);
    float Lead=Kit.Weapon==Vale::Hammer?.23f:.11f;
    if(Volume>.01f && A.ClashDraw>Lead && A.ClashDraw-Dt<=Lead)SwingAudio(Kit.Weapon,Volume*.48f);
    if(Kit.Weapon==Vale::Lance && A.ClashDraw<=.19f)
        Lunge(Id,B.Pos-A.Pos,FMath::Min(double(Dt)*4.,Best-.95));
    if((A.ClashDraw-=Dt)>0)return true;
    A.ClashDraw=0;A.LandBlow(Kit.Recovery);A.ClashWait=Kit.Recovery;
    B.Health=FMath::Max(0,B.Health-(WildlifeTarget?Kit.Damage:B.Absorb(Kit.Damage,A.Pos)));
    if(WildlifeTarget && B.Health>0){
        B.CallIn=0;
        if(B.Defends()){
            if(B.ClashDraw<=0){B.DuelTarget=Id;B.ClashDraw=.42f;}
        }else{
            B.Goal=B.Pos+(B.Pos-A.Pos).GetSafeNormal2D()*5.;
            B.Detour=0;B.Wait=0;
        }
    }
    if(Volume>.01f && NextClash<=MachineClock){
        NextClash=MachineClock+.075;
        Burst(FIntVector(FMath::FloorToInt32(Contact.X),FMath::FloorToInt32(Contact.Y),FMath::FloorToInt32(Contact.Z)),Emblems[Town],false);
        ContactAudio(Kit.Weapon,B.Armor()?Vale::Copper:Vale::Air,Volume*.65f);
    }
    if(B.Health==0){
        if(WildlifeTarget){Data->Tamed[Town]=FMath::Min(30,Data->Tamed[Town]+1);Dirty=true;}
        Shatter(Opponent,false);Stow(Opponent);B.Wait=25;
        if(Threat==Opponent)Threat=-1;
        if(LastHit==Opponent)TargetTime=0;
    }
    return true;
}

// Try a direct stride in open country. At a wall, commit to a short grid
// route, including steps away from the goal to get out of a courtyard.
bool AValePawn::PatrolStep(int Id,FVector Goal,double Distance,float Dt)
{
    using namespace Vale;
    auto& A=Herd[Id];
    auto& Path=A.Waypoints;
    A.ReplanIn-=Dt;
    if(FVector::DistSquared2D(Goal,A.RouteGoal)>36){Path.Reset();A.ReplanIn=0;}
    if(FVector::Dist2D(A.Pos,Goal)<.48){Path.Reset();return false;}
    auto Stride=[&](FVector Point){
        FVector Delta=Point-A.Pos;
        FVector P=A.Pos+Delta.GetSafeNormal2D()*FMath::Min(Distance,Delta.Size2D());
        float Heading=FMath::FixedTurn(A.Turn,float(Delta.Rotation().Yaw),Dt*285);
        return Advance(Id,P,Heading) || (Heading!=A.Turn && Advance(Id,P,A.Turn));
    };
    while(Path.Num() && FVector::Dist2D(Path.Last(),A.Pos)<.065)Path.Pop(EAllowShrinking::No);
    if(Path.Num()){
        if(Stride(Path.Last()))return true;
        Path.Reset();
    }else if(Stride(Goal))return true;
    if(A.ReplanIn>0)return false;
    A.RouteGoal=Goal;
    A.ReplanIn=.48f+.06f*(Id%5);
    const FIntVector Start(FMath::FloorToInt32(A.Pos.X),FMath::FloorToInt32(A.Pos.Y),FMath::RoundToInt32(A.Pos.Z));
    const FIntVector Up(0,0,1);
    const FVector Center(.5,.5,0);
    TArray<FIntVector> Queue;
    TMap<FIntVector,FIntVector> Parent;
    Queue.Add(Start);Parent.Add(Start,Start);
    FIntVector Best=Start;
    double Score=FVector::DistSquared2D(Goal,FVector(Start)+Center);
    constexpr int Budget=512;
    const int Side=Id%2?1:-1;
    const FIntVector Steps[]={{Side,0,0},{0,Side,0},{-Side,0,0},{0,-Side,0}};
    for(int J=0;J<Queue.Num() && J<Budget && Score>.5;J++){
        const FIntVector From=Queue[J];
        for(auto Step:Steps)for(int Rise:{0,1,-1}){
            FIntVector P=From+Step+Up*Rise;
            if(Parent.Contains(P))break;
            if(!In(P+Up) || P.Z<1 || At(P) || At(P+Up) || InFlight(P) || InFlight(P+Up))continue;
            int Floor=At(P-Up);
            if(!Floor || Floor==Water || Floor==Honey || Floor==Needles || InFlight(P-Up))continue;
            if((Rise>0 && At(From+Up*2)) || (Rise<0 && At(P+Up*2)))continue;
            FVector Spot=FVector(P)+Center;
            FBox Body(Spot+FVector(-.32,-.32,.01),Spot+FVector(.32,.32,1.85));
            if(Occupied(Body) || Touching(Body,Id)>=0 || CamperAt(P) ||
                Body.Intersect(FBox(Data->Feet-FVector(.3,.3,0),Data->Feet+FVector(.3,.3,1.8))))break;
            Parent.Add(P,From);Queue.Add(P);
            double Error=FVector::DistSquared2D(Goal,Spot);
            if(Error<Score){Best=P;Score=Error;}
            break;
        }
    }
    for(auto P=Best;P!=Start;P=Parent.FindChecked(P))Path.Add(FVector(P)+Center);
    if(!Path.Num())return false;
    if(FVector::Dist2D(FVector(Start)+Center,A.Pos)>.065)Path.Add(FVector(Start)+Center);
    return Stride(Path.Last());
}

void AValePawn::Realm(float Dt)
{
    using namespace Vale;
    if(Data->Towns.Num()!=4)return;
    NearbyParty=-1;PartyDistance=39;
    if(Herd.Num()<85)Herd.SetNum(85);
    int Room=-1;
    for(int I=0;I<Data->Vaults.Num();I++){
        auto Offset=Data->Feet-FVector(Tomb(Data->Vaults[I]));
        if(FMath::Abs(Offset.X)<13 && FMath::Abs(Offset.Y)<11 && FMath::Abs(Offset.Z)<7)Room=I;
    }
    if(ActiveVault!=Room){
        for(int I=45;I<53;I++)Stow(I);
        ActiveVault=Room;TaggedGuardians=0;Census=0;
    }
    auto Spawn=[&](int Id,int K,int Style,FVector Site){
        auto& A=Herd[Id];
        if(A.Pos.Z>=0){
            FVector Here=A.Pos;
            if(Fit(Id,Here,A.Turn,false))return true;
            Stow(Id);
        }
        if((A.Wait-=Dt)>0)return false;
        A=Critter();A.Kind=K;A.Variant=Style;A.Scale=K==11?1.25f:K==14?.73f:1.f;
        A.Crowned=K>=19 && Style==200 && CrownedTown(K-19);
        if(A.Scout())A.KitTier=PatrolTier(K-19);
        A.Health=A.MaxHealth();
        Species(K,Style,Id);
        for(int J=0;J<25;J++){
            FVector Try=Site+FVector((J+2)%5-2,((J+12)/5)%5-2,0);
            if(Fit(Id,Try,180,true)){
                for(int Part=0;Part<3;Part++)Wildlife[3*Id+Part]->SetVisibility(true);
                A.Goal=Try;return true;
            }
        }
        Stow(Id);A.Wait=1;return false;
    };
    auto WalkTo=[&](int Id,FVector Goal,double Rate){
        auto& A=Herd[Id];
        FVector Delta=Goal-A.Pos;
        float Heading=FMath::FixedTurn(A.Turn,float(Delta.Rotation().Yaw),Dt*285);
        bool Moving=false;
        if(A.Scout() && A.Windup<=0)Moving=PatrolStep(Id,Goal,Rate*Dt,Dt);
        else if(Delta.Size2D()>.48 && A.Windup<=0)for(double Angle:{0.,55.,-55.,90.,-90.}){
            FVector Step=Delta.GetSafeNormal2D().RotateAngleAxis(Angle,FVector::UpVector)*Dt*Rate;
            if(Advance(Id,A.Pos+Step,Heading)){Moving=true;break;}
        }
        if(Moving)A.Phase+=Dt*11;
        FRotator Face(0,A.Turn,0);
        int Code=Blows::PatrolCode(A,Id);
        double TurnBody=0;
        double Lean=0,Plant=0;
        if(Code){
            Blows::Pose Shot(Code);TurnBody=Shot.Twist;
            Lean=Shot.Drive*(Shot.Gear==Lance?11:7)-Shot.Wind*(Shot.Gear==Hammer?7:4);
            if(Shot.Gear==Lance)Plant=14*Shot.Drive;
        }
        for(int J=0;J<3;J++){
            double Stride=J && Moving?FMath::Sin(A.Phase)*(J==1?-1:1):0;
            FRotator Pose=Face;
            if(!J){Pose.Pitch=-Lean;Pose.Yaw+=TurnBody;}
            Wildlife[3*Id+J]->SetWorldLocationAndRotation(A.Pos*100+Face.RotateVector(FVector(Stride*6+(J==1?Plant:0),0,FMath::Max(0.,Stride)*7)),Pose);
        }
        if(A.Scout())PosePatrol(Id,Code);
    };

    if(Room>=0){
        constexpr int Guards[][4]={{12,15,10,11},{13,10,16,13},{16,11,15,10},{17,14,13,14}};
        auto Center=FVector(Tomb(Data->Vaults[Room]));
        for(int J=0;J<8;J++){
            int Id=45+J;
            if(Data->Slain[Room]&(1<<J)){
                if(Herd[Id].Pos.Z>=0)Stow(Id);
                continue;
            }
            FVector Site=Center+FVector(-2.5+(J/2)*2.5,J%2?3.5:-2.5,0);
            if(!Spawn(Id,Guards[Room][J%4],200,Site))continue;
            auto& GuardDog=Herd[Id];
            if(CaughtUntil.FindRef(Id)>MachineClock)continue;
            bool Pursue=Survival && Hunt(Id,Dt);
            if(GuardDog.Pos.Z<0){Data->Slain[Room]|=1<<J;Dirty=true;continue;}
            // Patrol on both sides of the altar, keeping the center aisle open.
            double T=NatureTime*.86+J*1.71;
            FVector Patrol=Site+FVector(1.2*FMath::Sin(T),1.22*FMath::Cos(T),0);
            if(!Survival){GuardDog.Windup=GuardDog.Alert=0;}
            if(!Survival && (TaggedGuardians&(1<<J)))Patrol=Center+FVector(5.8,J-3.5,0);
            WalkTo(Id,Pursue?ClosestScout(GuardDog.Pos):Patrol,Pursue?(GuardDog.Kind==14?5.:2.35):1.32);
        }
    }
    Census-=Dt;
    bool Update=Census<=0;
    if(Update)Census=1;
    Mesh Display;
    auto Trophy=[&](FVector C,int V){
        const FColor Gem[]={FColor(255,39,4,255),FColor(8,147,255,255),FColor(27,234,111,255),FColor(211,89,255,255)};
        FColor Rim(255,166,13,220);
        Display.Box(C,FVector(34,34,8),Rim);
        Display.Box(C+FVector(0,0,54),FVector(21),Gem[V]);
        for(int D:{-1,1}){
            Display.Box(C+FVector(0,D*31,54),FVector(7,6,29),Rim);
            Display.Box(C+FVector(0,D*20,82),FVector(7,13,6),Rim);
            Display.Box(C+FVector(0,0,54+D*30),FVector(11),Gem[V]);
        }
    };
    if(Update && Room>=0 && Data->Owners[Room]<5)Trophy(FVector(Tomb(Data->Vaults[Room]))*100+FVector(750,50,208),Room);
    // During war, two eligible expeditions periodically contest the same frontier.
    if(Update)for(int I=0;I<4;I++)Living[I]=Standing(I);
    int East=-1,West=-1;
    float WarAge=Data->Season-FirstRaid;
    float Interval=FMath::Fmod(WarAge,240.f);
    if(WarAge>=0 && Interval<150 && SiegeId<0){
        for(int J=0;J<4;J++){
            int I=(J+int(WarAge/240))%4;
            if(!Eligible(I) || Data->Population[I]<4)continue;
            if(East<0)East=I;else{West=I;break;}
        }
    }
    for(int I=0;I<4;I++){
        auto O=FVector(Data->Towns[I])+FVector(.5,.5,0);
        int& Pop=Data->Population[I];
        auto& Trek=Data->Trek[I];
        auto& Pack=Data->Tamed[I];
        bool Ready=Living[I] && Data->Stages[I]>0;
        if(Ready && Pop<8+Founders(I) && (Data->Growth[I]+=Dt)>=75){
            Pop++;Data->Growth[I]=0;Dirty=true;
            if(FVector::Dist(O,Data->Feet)<25)Tell(FString(TownName(I))+TEXT(" welcomed a new resident"));
        }
        bool Party=Ready && Pop>=4;
        bool Seek=Party && Pack>=3 && Data->Vaults.IsValidIndex(I) && !Data->Owners[I];
        FVector Site=O;
        RouteType[I]=Party?(Seek?2:1):0;
        PatrolEnd[I]=O;
        const bool Contest=West>=0 && (I==East || I==West);
        if(Contest){
            FVector Field=(FVector(Data->Towns[East])+FVector(Data->Towns[West]))*.5;
            Field+=(O-Field).GetSafeNormal2D()*5.;
            PatrolEnd[I]=Field;
            double Progress=FMath::Clamp(FMath::Min(Interval,150.f-Interval)/60.f,0.f,1.f);
            Site=FMath::Lerp(O,Field,Progress);
            if(Progress>0)FindGround(Site);
        }else if(Party){
            Trek+=Dt;
            int Trip=Data->Quarry[I];
            FVector Field=O+FRotator(0,(WorldSeed%360)+I*93+Trip*137,0).Vector()*28.;
            if(Seek)Field=FVector(Data->Vaults[I]);
            PatrolEnd[I]=Field;
            float Cycle=Seek?130.f:55.f;
            double Fraction=FMath::Clamp(1.5-3.*FMath::Abs(Trek/Cycle-.5),0.,1.);
            Site=FMath::Lerp(O,Field,Fraction);
            if(Fraction>.12)FindGround(Site);
            if(Trek>=Cycle){
                // Resolve distant expeditions even when their region is not streamed.
                if(Seek && ActiveVault!=I && FVector::Dist2D(Field,Data->Feet)>28){
                    FRandomStream Trial(WorldSeed+I*3019+Trip*137);
                    if(Trip>=10 && Might(I)>=Trial.RandRange(19,34)){
                        Data->Owners[I]=I+1;
                        Discover(I,I);
                    }else if(Trip>=10){
                        // An unsuccessful expedition returns to hunt before trying again.
                        Pack=FMath::Max(0,Pack-2);
                    }
                }
                Trip++;Data->Quarry[I]=Trip;Trek=0;Dirty=true;
            }
        }
        const bool Crown=CrownedTown(I);
        if(Party && Crown)RouteType[I]=3;
        PatrolSite[I]=Site;
        PartyFlags[I]=Survival && !Friendly(I) && ActiveVault<0 && SiegeId<0?1:0;
        if(Update && Living[I] && FVector::Dist(O,Data->Feet)<54){
            for(int V=0;V<4;V++)if(Data->Owners[V]%5==I+1){
                Trophy(O*100+FVector(0,500,609),V);
                FVector C=O*100+FVector(0,500,285);
                Display.Box(C,FVector(54,54,8),FColor(255,160,10,164));
            }
        }
        for(int J=0;J<8;J++){
            int Id=53+8*I+J;
            auto& A=Herd[Id];
            bool Hunter=Party && J<(Crown?4:2);
            FVector Post=(Hunter?Site:O)+FVector(Hunter?(Contest?(J-1.5)*2.15:0.):(J%2?1.:-1.),(J%2?1:-1)*(Hunter?1:3+J/2),0);
            if(!Ready || J>=Pop-Founders(I) || FVector::Dist(Post,ClosestScout(Post))>46){
                if(A.Pos.Z>=0)Stow(Id);
                continue;
            }
            if(A.Pos.Z>=0 && ((A.Variant==200)!=Hunter || (Hunter && A.Crowned!=Crown)))Stow(Id);
            if(A.Pos.Z<0 && Hunter && FVector::Dist2D(Post,O)>9)FindGround(Post);
            if(!Spawn(Id,19+I,Hunter?200:201,Post))continue;
            if(Hunter && A.KitTier!=PatrolTier(I)){
                A.KitTier=PatrolTier(I);Species(A.Kind,A.Variant,Id);
                FVector Here=A.Pos;
                if(!Fit(Id,Here,A.Turn,true)){Stow(Id);continue;}
            }
            A.ChainLeft-=Dt;A.StrikePose=FMath::Max(0.f,A.StrikePose-Dt);A.ClashWait-=Dt;
            if(CaughtUntil.FindRef(Id)>MachineClock)continue;
            const bool Hostile=Hunter && PartyFlags[I];
            if(!Hostile)A.Notice=A.Windup=A.Alert=0;
            if(Hostile){
                int Range=FMath::CeilToInt(FVector::Dist(A.Pos,Data->Feet));
                if(Range<PartyDistance){NearbyParty=I;PartyDistance=Range;}
            }
            bool Chase=Hostile && Hunt(Id,Dt);
            if(Chase)PartyFlags[I]|=2;
            FVector Goal=Chase?ClosestScout(A.Pos):Post;
            if(Chase){A.DuelTarget=-1;A.ClashDraw=0;}
            if(Hunter && !Chase)Skirmish(Id,Dt,Goal,!Contest);
            if(!Hunter){
                // Wardens walk the village perimeter. Porters shuttle goods across the plaza.
                double T=NatureTime*.28+J*PI/3;
                if(J%2==0)Goal=O+FVector(FMath::Cos(T)*6,FMath::Sin(T)*6,0);
                else Goal=O+FVector(FMath::Sin(T)*4,2+J*.43,0);
            }
            if(Chase && A.Scout() && FVector::Dist(A.Pos,Goal)<PatrolGear(A,Id).Reach*.85){
                FVector Here=A.Pos;
                Fit(Id,Here,(Goal-A.Pos).Rotation().Yaw,true);Goal=A.Pos;
            }
            A.Goal=Goal;
            WalkTo(Id,Goal,Chase?(Crown?5.65:4.4):Hunter?3.8:1.2);
        }
    }
    if(Update){
        if(!Regalia && Display.Vertices.Num()){
            Regalia=NewObject<UProceduralMeshComponent>(this);
            Regalia->SetCollisionEnabled(ECollisionEnabled::NoCollision);Regalia->RegisterComponent();
        }
        if(Regalia)Display.Finish(Regalia,0,Land);
    }
}