#include "Vale.h"
#include "DrawDebugHelpers.h"

const TCHAR* Vale::GearName(int Id)
{
    static const TCHAR* Names[]={TEXT("Tunnel pickaxe"),TEXT("Cedar axe"),TEXT("Trail shovel"),
        TEXT("Stone sword"),TEXT("Sun spear"),TEXT("Ranger bow"),TEXT("Violet staff"),TEXT("Copper maul"),TEXT("Splitshot bow")};
    return Names[FMath::Clamp(Id,0,int(GearCount)-1)];
}

void AValePawn::ToolAction()
{
    using namespace Vale;
    if(Survival && Data->Wear.FindRef(Gear)>=Capacity(Gear)){Tell(TEXT("Worn out   /   J to repair"));Delay=.45f;return;}
    Swing=.18f;
    Delay=Gear==Blade?.44f:Gear==Lance?.5f:.28f;
    if(Gear==Staff){
        if(Locked(Staff))return;
        Delay=.38f;
        if(Visiting)CampAction(Request::Attack,FIntVector::ZeroValue,Staff);
        else CastStaff(Data->Feet+FVector(0,0,1.61),Data->Look.Vector());
        return;
    }
    if(ChainGear==Gear && StrikeLead>0){
        // Retain the existing average attack cadence, including the longer anticipation.
        Delay=(Gear==Hammer?1.195f:Gear==Lance?.575f:.515f)-StrikeLead;
        FollowTime=FollowLength=Delay;
        ChainTime=Delay+.38f;
        StrikeLead=0;
    }
    if(Visiting){
        if(Gear==Blade || Gear==Lance || Gear==Hammer)CampAction(Request::Attack,FIntVector::ZeroValue,Gear);
        else Use(false);
        return;
    }
    if(Gear==Hammer)
    {
        FVector Start=Data->Feet+FVector(0,0,1.61),Impact;
        Strike(Start,Start+Data->Look.Vector()*3.1,.52,Impact,HeavyDamage(Gear),false,Gear);
        if(ChainGear!=Gear)Delay=1.12f;
        return;
    }
    if(Gear==Blade || Gear==Lance)
    {
        FVector Start=Data->Feet+FVector(0,0,1.61);
        FVector Impact;
        float Reach=Gear==Blade?3.3f:5.8f;
        Strike(Start,Start+Data->Look.Vector()*Reach,Gear==Blade?.32:.09,Impact,SwingPower(Gear,ChainGear==Gear?ChainIndex:0),false,Gear);
        return;
    }
    if(!Aiming || Target.Z==Bottom)return;
    auto Matches=[this](int B)
    {
        switch(Gear)
        {
        case Pick:return B==Granite || B==Slate || B==Copper || B==Ruby || B==Gold || B==Marble || B==Moss || B==Coal;
        case Axe:return B==Cedar || B==Birch;
        case Spade:return B==Meadow || B==Loam || B==Clay || B==Snow || B==Sand;
        default:return false;
        }
    };
    int First=At(Target);
    if(!Matches(First)){Use(false);return;}
    FIntVector Direction=Target-Adjacent;
    if(Gear==Axe)Direction=FIntVector(0,0,1);
    if(Gear==Spade)
        Direction=FMath::Abs(Data->Look.Vector().X)>.707?FIntVector(0,1,0):FIntVector(1,0,0);
    int Total=0;
    for(int I=0;I<(Gear==Axe?9:3);I++)
    {
        FIntVector Point=Target+Direction*(Gear==Spade && I==2?-1:I);
        if(!In(Point) || Point.Z==Bottom || !Matches(At(Point)))
        {
            if(Gear==Spade)continue;
            break;
        }
        if(I>0 && Hardness(At(Point))>Hardness(First))break;
        if(Mine(Point,Gear,I!=0))Total++;
        else if(I==0 && ToolTier(Gear)<Hardness(First))break;
    }
    if(Total>1)Tell(FString::Printf(TEXT("%s    /    %d blocks"),GearName(Gear),Total),.85f);
}

// Intersect a segment with the voxel grid and the actual wildlife parts. Resolve
// the earliest contact so a shot can't pass through a thin wall at low FPS.
bool AValePawn::Strike(const FVector& Start,const FVector& End,double Width,FVector& Impact,int Damage,bool TerrainOnly,int Source)
{
    using namespace Vale;
    FVector Ray=End-Start;
    double Closest=1.000001;
    int Animal=-1;
    auto Entry=[&](FBox Box)
    {
        double NearT=0,FarT=1;
        for(int I=0;I<3;I++)
        {
            if(FMath::Abs(Ray[I])<1.e-9)
            {
                if(Start[I]<Box.Min[I] || Start[I]>Box.Max[I])return 2.;
                continue;
            }
            double A=(Box.Min[I]-Start[I])/Ray[I],B=(Box.Max[I]-Start[I])/Ray[I];
            NearT=FMath::Max(NearT,FMath::Min(A,B));
            FarT=FMath::Min(FarT,FMath::Max(A,B));
            if(NearT>FarT)return 2.;
        }
        return NearT;
    };
    for(int I=0;!TerrainOnly && I<Herd.Num();I++)
    {
        const auto& C=Herd[I];
        if((C.Kind>=19 && (C.Variant!=200 || Friendly(C.Kind-19))) || I==44 || C.Rising>0 || C.Pos.Z<0 || Entry(C.Bounds.ExpandBy(Width))>=Closest)continue;
        for(auto& Part:C.Hull)
        {
            double T=Entry(Part.ExpandBy(Width));
            if(T<Closest){Closest=T;Animal=I;}
        }
    }
    FIntVector Cell,Step;
    FVector Delta,Next;
    for(int I=0;I<3;I++)
    {
        Cell[I]=FMath::FloorToInt32(Start[I]);
        // A horizontal sight line exactly on a voxel face stays in its
        // starting layer. A zero step time would skip that layer's walls.
        if(Ray[I]==0){Step[I]=0;Next[I]=Delta[I]=2.;continue;}
        Step[I]=Ray[I]>0?1:-1;
        Delta[I]=1./FMath::Max(1.e-10,FMath::Abs(Ray[I]));
        Next[I]=FMath::Abs(Cell[I]+(Step[I]>0)-Start[I])*Delta[I];
    }
    double Along=0;
    while(Along<=Closest && Along<=1.)
    {
        int Block=At(Cell);
        if(Block && Block!=Water)
        {
            Impact=Start+Ray*Along;
            if(Source==-77){Tell(TEXT("Cube hit a block"));return true;}
            if(Source==Staff && Block!=Practice)return true;
            if(!TerrainOnly && Source>=0 && Block!=Practice){
                if(SiegeId>=0 && FortPieces.Contains(Cell)){
                    ContactAudio(Source,Block);
                    if(!ActingScout)Tell(TEXT("Fort piece   /   Use a pick to remove"),.85f);
                }else Mine(Cell,Source);
            }
            if(!TerrainOnly && Block==Practice)
            {
                FVector Local=Impact-FVector(Cell)-FVector(.5);
                double Offset=Local.SizeSquared()-.25;
                int Score=Offset<.016?10:Offset<.10?5:1;
                Hits+=Score;
                Tell(FString::Printf(TEXT("%s   +%d    /    %d points"),Score==10?TEXT("Bullseye!"):TEXT("Hit!"),Score,Hits));
                ContactAudio(Source,Practice);Sound(true,Practice);
            }
            return true;
        }
        int Axis=Next.X<Next.Y?0:1;
        if(Next.Z<Next[Axis])Axis=2;
        Along=Next[Axis]; Next[Axis]+=Delta[Axis]; Cell[Axis]+=Step[Axis];
    }
    if(Animal<0)return false;
    Impact=Start+Ray*Closest;
    if(Source==-77){if(Animal<38)Catch(Animal);else Tell(TEXT("Night monsters resist the cube"));return true;}
    if(Source>=0 && Source!=Staff && !Spend(Source,1))return true;
    auto& C=Herd[Animal];
    ContactAudio(Source,C.Armor()?Copper:Air,Survival?.95f:.58f);
    if(Source==Hammer)Burst({FMath::FloorToInt32(Impact.X),FMath::FloorToInt32(Impact.Y),
        FMath::FloorToInt32(Impact.Z)},Copper,false);
    C.CallIn=0; CallingGuest=Animal; CallDelay=0;
    // Wild animals occupy the first 38 slots. Keep Explore guardian tags and friendly NPCs separate.
    if(Damage>0 && (Survival || Animal<38))
    {
        Damage=FMath::RoundToInt(Damage*(1+.25f*Data->Relics));
        if(Own(Fang))Damage=FMath::RoundToInt(Damage*1.25f);
        if(Partner>=0 && DefenseTarget(Animal) && FVector::Dist(Herd[44].Pos,C.Pos)<16)TeamGain(5);
        Damage=C.Absorb(Damage,Start);
        CreditHit(Animal,Damage);
        C.Health=FMath::Max(0,C.Health-Damage);
        LastHit=Animal; TargetTime=2.5f;
        Tell(FString::Printf(TEXT("%s   /   -%d HP"),Family(C.Kind),Damage),.65f);
        if(!C.Health)
        {
            Shatter(Animal);
            Stow(Animal); C.Wait=25;
            CallingGuest=-1;
            TargetTime=0;
        }
        else if(Survival && C.Defends()){C.Alert=9;C.Panic=0;}
        else C.Panic=3;
    }
    else if(!Survival && Animal>=45 && Animal<53 && ActiveVault>=0){
        const int Bit=1<<(Animal-45);
        bool Seen=(TaggedGuardians & Bit)!=0;
        TaggedGuardians|=Bit;
        Tell(Seen?TEXT("Already tagged"):TEXT("Guardian tagged!"),1);
        if(!Seen)Burst(FIntVector(FMath::FloorToInt(C.Pos.X),FMath::FloorToInt(C.Pos.Y),int(C.Pos.Z)+1),Vale::Gold,true);
    }
    else {C.Panic=1.6f; Tell(TEXT("Tagged!"),.9f);}
    return true;
}

void AValePawn::Shoot()
{
    if(Visiting){
        SwingAudio(Gear);
        CampAction(Request::Attack,FIntVector::ZeroValue,Gear);
        ChainGear=Gear;FollowTime=FollowLength=.24f;StrikeLead=0;
        Drawing=false;Charge=0;Delay=.5f;return;
    }
    if(Survival && Data->Wear.FindRef(Gear)>=Capacity(Gear)){Drawing=false;Charge=0;Tell(TEXT("Worn out   /   J to repair"));return;}
    if(Arrows.Num()>=24)Arrows.RemoveAt(0);
    FVector Start=Data->Feet+FVector(0,0,1.61+FMath::Sin(Walk)*.02);
    int Spread=Gear==Vale::Volley?1:0;
    for(int I=-Spread;I<=Spread;I++)
    {
        auto Aim=Data->Look;Aim.Yaw+=I*5;
        int Power=Spread?9+FMath::RoundToInt(22*Charge):15+FMath::RoundToInt(45*Charge);
        Arrows.Add(Vale::Arrow{Start,Aim.Vector()*(16.+30.*Charge),0,false,Power,Gear});
    }
    ChainGear=Gear;FollowTime=FollowLength=.24f;StrikeLead=0;
    Drawing=false; Charge=0; Delay=Spread?.58f:.26f; Swing=.14f;
    SwingAudio(Gear);
}

void AValePawn::FlyArrows(float Dt)
{
    for(int I=Arrows.Num()-1;I>=0;I--)
    {
        auto& A=Arrows[I];
        A.Age+=Dt;
        if(A.Age>6){Arrows.RemoveAtSwap(I);continue;}
        if(!A.Stuck)
        {
            FVector Dest=A.Tip+A.Velocity*Dt-FVector(0,0,6.*Dt*Dt),Impact;
            A.Velocity.Z-=12.*Dt;
            bool Connected=Strike(A.Tip,Dest,0,Impact,A.Damage,false,A.Source);
            // Keep the actual traversed segments for a moment after contact, including
            // close hits where the arrow spawns and disappears in a single tick.
            FVector Stop=Connected?Impact:Dest;
            double Skip=FMath::Max(0.,55.-(A.Age-Dt)*A.Velocity.Size()*100.);
            if(FVector::Dist(A.Tip,Stop)*100.>Skip){
                // Start the visible wake at the bow, converging onto the true
                // ballistic path. An eye-centred trail otherwise projects to a dot.
                FVector Offset=Third?FVector::ZeroVector:Data->Look.RotateVector(FVector(0,16,-12));
                double From=FMath::Max(0.,1.-(A.Age-Dt)/.075);
                double To=Connected?0.:FMath::Max(0.,1.-A.Age/.075);
                Strokes.FindOrAdd(MIN_int32).Add({Stop*100+Offset*To,
                    A.Tip*100+A.Velocity.GetSafeNormal()*Skip+Offset*From,GetWorld()->GetTimeSeconds(),0,A.Damage,false});
            }
            if(Connected)
            {
                A.Tip=Impact; A.Stuck=true;
                if(Touching(FBox(Impact-FVector(.005),Impact+FVector(.005)))>=0)
                    {Arrows.RemoveAtSwap(I);continue;}
            }
            else A.Tip=Dest;
        }
        else
        {
            FVector P=A.Tip+A.Velocity.GetSafeNormal()*.01;
            if(!At({FMath::FloorToInt32(P.X),FMath::FloorToInt32(P.Y),FMath::FloorToInt32(P.Z)}))
                {Arrows.RemoveAtSwap(I);continue;}
        }
    }
}
