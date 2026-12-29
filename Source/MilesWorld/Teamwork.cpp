#include "Vale.h"
#include "Talents.h"

float AValePawn::Remaining(int Key,int Slot) const
{
    return FMath::Max(0.f,float(SkillEnd.FindRef(4*Key+Slot)-PartnerTime));
}

int AValePawn::Mastery(int Key,int Slot) const
{
    return FMath::Clamp(Data->Training.FindRef(Key*4+Slot)/5,0,4);
}

int AValePawn::Stance(int Key) const
{
    return FMath::Clamp(Data->Stances.FindRef(Key),0,4);
}

void AValePawn::SetStance(int Key,int Mode)
{
    Data->Stances.Add(Key,Mode);
    if(Partner==Key){
        PostPoint=Herd[44].Pos;
        Queued=-1;ScoutDelay=0;
    }
    Dirty=true;Sound(true,Vale::Mint);
}

void AValePawn::TeamGain(float Amount)
{
    if(Partner<0 || !Survival || FallenScout())return;
    float& ChargeLevel=Data->TeamEnergy.FindOrAdd(Partner);
    if(ChargeLevel>=100)return;
    ChargeLevel=FMath::Min(100.f,ChargeLevel+Amount);Dirty=true;
    if(ChargeLevel>=100)Effect(Sfx::Ready);
}

void AValePawn::CancelCommands()
{
    CommandWheel=CommandHeld=false;HoldTime=0;WheelSlot=-1;
    WheelVector=FVector2D::ZeroVector;
}

void AValePawn::CommandTick(bool Down,FVector2D Motion,bool Stick,float Dt)
{
    if(!Down){
        if(CommandHeld){
            if(!CommandWheel)Requested=-2; // Resolve a tap against this frame's threats.
            else if(WheelSlot>=0)Requested=WheelSlot;
        }
        CancelCommands();
        return;
    }
    CommandHeld=true;HoldTime+=Dt;
    if(HoldTime<.21f)return;
    CommandWheel=true;
    WheelVector=Stick?Motion:(WheelVector+Motion*.024).GetClampedToMaxSize(1.);
    WheelSlot=-1;
    double Best=.0;
    if(WheelVector.SizeSquared()<.09)return;
    for(int I=0;I<5;I++){
        const double Dot=FVector2D::DotProduct(WheelVector,Talents::Direction(I));
        if(Dot>Best){Best=Dot;WheelSlot=I;}
    }
}

void AValePawn::ReadCommands(APlayerController* PC,float Dt)
{
    if(Menu || Visiting || HostPaused || FallenScout() || Partner<0 || CubeMode || CubeFlight || Help){
        CancelCommands();return;
    }
    const bool Stick=PC->IsInputKeyDown(EKeys::Gamepad_LeftShoulder);
    if(PC->WasInputKeyJustPressed(EKeys::L))PadActive=false;
    bool Down=Stick || PC->IsInputKeyDown(EKeys::L);
    const bool Pressed=PC->WasInputKeyJustPressed(EKeys::L) || PC->WasInputKeyJustPressed(EKeys::Gamepad_LeftShoulder);
    if(!CommandHeld && !Pressed)return;
    if(!CommandHeld && !Down){Requested=-2;return;}
    float X=0,Y=0;PC->GetInputMouseDelta(X,Y);
    CommandTick(Down,Stick?FVector2D(PadLook.X,-PadLook.Y):FVector2D(X,-Y),Stick,FMath::Min(.1f,Dt));
}

bool AValePawn::Rival(int Id) const
{
    if(!Survival || !Herd.IsValidIndex(Id) || Id==44)return false;
    const auto& A=Herd[Id];
    if(A.Pos.Z<0 || !A.Bounds.IsValid || A.Health<=0 || A.Rising>0)return false;
    if(SiegeId>=0 && (!WaveNo || Id<38 || Id>43))return false;
    if(ActiveVault>=0 && (Id<45 || Id>=53))return false;
    if(A.Kind>=19 && (A.Kind>22 || A.Variant!=200 || Friendly(A.Kind-19)))return false;
    return Id==Threat || (Id==LastHit && TargetTime>0) || A.Alert>0 || (SiegeId>=0 && WaveNo>0);
}

int AValePawn::PickEnemy(int& Nearby)
{
    Nearby=0;
    int Result=-1;
    const int Mode=Stance(Partner);
    const bool Stay=Mode==Talents::Stay;
    const FVector Center=Stay?PostPoint:Data->Feet;
    const float Range=Mode==Talents::Hunter?23:Stay?7:Mode==Talents::Guardian?12:9;
    const auto& Pet=Herd[44];
    // An explicit shot can use the full reach of the animal, even on sentry duty.
    const bool Shot=Requested==1 || (Requested<0 && Queued==1);
    const int Reach=Talents::Profile(Partner).Reach();
    double Best=1.e6;
    for(int Id=0;Id<Herd.Num();Id++){
        if(!Rival(Id))continue;
        const auto& A=Herd[Id];
        double Dist=FVector::Dist(A.Pos,Center);
        if(Dist>Range){
            if(!Shot && Requested!=4)continue;
            FVector Near=Pet.Bounds.GetClosestPointTo(A.Bounds.GetCenter());
            if(A.Bounds.ComputeSquaredDistanceToPoint(Near)>FMath::Square(Reach))continue;
        }
        FVector Hit;
        if(Strike(Pet.Bounds.GetCenter(),A.Bounds.GetCenter(),0,Hit,0,true))continue;
        if(Dist<7)Nearby++;
        double Priority=Dist-(Id==Threat?3:0)-(A.Windup>0?6:0)-(TargetTime>0 && LastHit==Id?4:0);
        if(Priority<Best){Best=Priority;Result=Id;}
    }
    return Result;
}

void AValePawn::ScoutFind(float Dt)
{
    WarningDelay-=Dt;ScoutDelay-=Dt;
    if(WarningDelay<=0){
        for(int Id=53;Id<Herd.Num();Id++){
            const auto& A=Herd[Id];
            if(A.Pos.Z<0 || A.Kind<19 || A.Kind>22 || A.Variant!=200 || Friendly(A.Kind-19) || FVector::Dist(A.Pos,Data->Feet)>25)continue;
            WarningDelay=18;
            Tell(FString::Printf(TEXT("%s spotted %s hunters nearby"),Family(Partner/500),TownName(A.Kind-19)),2);
            Sound(true,Vale::Copper);return;
        }
    }
    if(Stance(Partner)!=Talents::Explorer || ScoutDelay>0 || Threat>=0 || MessageTime>0)return;
    ScoutDelay=10;
    double Best=1.e6;
    FVector Spot{};
    FString What;
    auto Mark=[&](FVector AtPoint,const TCHAR* Desc,double Range){
        double Dist=FVector::Dist2D(Data->Feet,AtPoint);
        if(Dist<2 || Dist>Range || Dist/Range>=Best)return;
        Best=Dist/Range;Spot=AtPoint;What=Desc;
    };
    for(auto Gate:Data->Vaults)Mark(FVector(Gate),TEXT("Crypt"),48);
    for(int Id=0;Id<38;Id++)if(Herd[Id].Pos.Z>0)Mark(Herd[Id].Pos,Family(Herd[Id].Kind),20);
    const auto Here=FIntVector(FMath::FloorToInt(Data->Feet.X),FMath::FloorToInt(Data->Feet.Y),FMath::FloorToInt(Data->Feet.Z));
    for(int X=-7;X<=7;X++)for(int Y=-7;Y<=7;Y++)for(int Z=-4;Z<=3;Z++){
        const auto Cell=Here+FIntVector(X,Y,Z);
        int B=At(Cell);
        if(B==Vale::Ruby || B==Vale::Copper)Mark(FVector(Cell),Vale::Name(B),10);
    }
    if(What.IsEmpty())return;
    double A=FRotator::NormalizeAxis((Spot-Data->Feet).Rotation().Yaw-Data->Look.Yaw);
    Tell(FString::Printf(TEXT("%s    /    %d blocks %s"),*What,int(FMath::RoundToInt(FVector::Dist2D(Spot,Data->Feet))),
        FMath::Abs(A)<40?TEXT("ahead"):FMath::Abs(A)>135?TEXT("behind"):A>0?TEXT("right"):TEXT("left")),3);
}
