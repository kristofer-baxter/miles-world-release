#include "StrikeMotion.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Camera/CameraComponent.h"

namespace
{
const FColor Jade(21,205,186,45),MotionRimColor(142,255,243,55),Blue(6,52,81,35),Brass(240,115,14,48),Oak(100,36,9,28),Leather(32,13,9,28);
void Cube(Vale::Mesh& M,int B,double Radius)
{
    for(int I=0;I<6;I++)M.Face(FVector::ZeroVector,FVector(Radius),I,Vale::Tile(B,I==4?1:I==5?-1:0),FColor(255,255,255,B==Vale::Lantern?255:24));
}
}

void AValePawn::BuildHands(int Id)
{
    using namespace Vale;
    if(HandId<0)
    {
        Mesh Sleeve;
        Sleeve.Box({-6,0,0},{5,4.5,4.5},Leather);
        Sleeve.Box({-11,0,0},{2,5.5,5.5},Brass);
        Sleeve.Box({-66,0,0},{53,5,5},Blue);
        Sleeve.Finish(Forearm,0,Land);
    }
    if(Id>=Count && TwoHanded(Gear)){
        Mesh Support;
        Support.Box({0,0,0},{4,4,4},Leather);
        Support.Box({-6,0,0},{2,5,5},Brass);
        Support.Box({-35,0,0},{27,4.5,4.5},Blue);
        Support.Finish(Guard,0,Land);
    }else{
        Mesh S;
        for(int I=-3;I<=3;I++)
        {
            double H=20-I*I*.88;
            S.Box({0,I*5.,0},{1.7,2.45,H},I%2?Oak:Leather);
            for(int D:{-1,1})S.Box({0,I*5.,D*H},{2.2,2.5,1.6},Brass);
        }
        for(int D:{-1,1})
        {
            S.Box({0,D*16.,0},{2.4,1.8,12},Blue);
            S.Box({0,0,D*8.},{2.1,15,1.1},Blue);
        }
        S.Box({0,0,0},{3,7,7},Blue);
        S.Box({0,0,0},{3.4,5,5},Brass);
        S.Box({0,0,0},{4,3,3},Jade);
        if(Own(Bulwark))
        {
            S.Box({0,0,0},{4.2,4,4},FColor(231,18,44,120));
            for(int D:{-1,1})S.Box({0,D*13.,0},{3,1,15},Brass);
        }
        S.Finish(Guard,0,Land);
    }
    HandId=Id;
    Mesh M;
    if(Id<Count)Cube(M,Id,10);
    else
    {
        M.Box({0,0,0},{4,4,5},Leather);
        if(Gear==Staff){
            M.Box({0,0,5},{1.9,1.9,29},FColor(51,14,86,65));
            for(double Z:{-22.,7.,23.,30.})M.Box({0,0,Z},{2.6,2.6,1.4},Brass);
            for(int D:{-1,1}){
                M.Box({D*4.,0,29},{3,2,1.6},Brass);
                M.Box({D*6.,0,33},{1.4,1.4,4},FColor(125,39,255,255));
            }
            M.Box({0,0,36},{3.7,3.7,5},FColor(145,12,255,255));
            M.Box({0,0,37},{2,4,3},FColor(240,121,255,255));
            M.Box({0,0,42},{2,2,1.5},FColor(235,170,255,255));
        }
        else if(Gear==Bow || Gear==Volley)
        {
            if(Gear==Volley)for(int D:{-1,1})M.Box({-1,0,D*10.},{3,3,3},FColor(255,21,34,90));
            for(int D:{-1,1})for(int I=0;I<8;I++)
                M.Box({-.22*I*I,0,D*(5.+I*3)},{2.5,1.6,1.7},I==7||I==1?Brass:I==2?Jade:Oak);
        }
        else
        {
            double H=Gear==Blade?9:Gear==Lance?Blows::SpearSocket:Gear==Hammer?Blows::MaulHead:26;
            double Radius=TwoHanded(Gear)?2.05:1.55;
            M.Box({0,0,(H-12)/2},{Radius,Radius,(H+12)/2},Oak);
            if(TwoHanded(Gear)){
                double Front=Blows::FrontGrip(Gear);
                M.Box({0,0,Front},{2.25,2.25,7},Leather);
                for(int D:{-1,1})M.Box({0,0,Front+7*D},{2.45,2.45,.8},Brass);
            }
            for(int J:{-10,-6,6})M.Box({0,0,double(J)},{2,2,1},Brass);
            if(Gear==Blade || Gear==Lance)
            {
                M.Box({0,0,H},{Gear==Blade?10.:4.,2,1.5},Brass);
                M.Box({0,0,H},{2.4,2.4,2.4},Blue);
                double Length=Gear==Blade?31:Blows::PointLength;
                for(int I=0;I<4;I++)
                {
                    double Z=H+(I+.5)*Length/4;
                    double W=(I==3?1.7:3.4)*(Gear==Lance?1.22:1.);
                    M.Box({0,0,Z},{W,.96,Length/8},Gear==Blade?(Own(Forge)?FColor(235,12,38,105):FColor(94,112,130,30)):Jade);
                    M.Box({W,0,Z},{.48,1,Length/8},MotionRimColor);
                    M.Box({-W,0,Z},{.48,1,Length/8},Blue);
                    M.Box({0,0,Z},{.48,1.1,Length/8},MotionRimColor);
                }
            }
            if(Gear==Hammer)
            {
                M.Box({0,0,H},{17,8,9},FColor(135,41,12,30));
                for(int D:{-1,1})M.Box({D*16.,0,H},{3,9,10},Brass);
                M.Box({0,0,H},{5,9,5},Jade);
            }
            FColor Head=ToolTier(Pick)==2?FColor(120,138,157,30):ToolTier(Pick)==3?FColor(226,78,28,38):ToolTier(Pick)==4?FColor(231,13,47,94):Jade;
            if(Gear==Pick)for(int I=-4;I<=4;I++)
                M.Box({I*3.,0,H-I*I*.36},{1.6,1.7,3-FMath::Abs(I)*.5},FMath::Abs(I)==4?MotionRimColor:Head);
            if(Gear==Axe || Gear==Spade)
            {
                M.Box({3,0,H},{6,2,5},Blue);
                M.Box({8,0,H},{4,1.5,7},Jade);
                M.Box({12,0,H},{1,.9,7},MotionRimColor);
                if(Gear==Spade)M.Box({-5,0,H},{4,1.5,6},Jade);
            }
        }
    }
    M.Finish(Held,0,Land);
}

void AValePawn::Burst(FIntVector Point,int Id,bool Place)
{
    if(!Land || Id==Vale::Water)return;
    FRandomStream Rand(Vale::Index(Point.X,Point.Y,Point.Z)+int(Walk*10));
    for(int I=0;I<(Place?4:9);I++)
    {
        if(Chips.Num()<36)
        {
            auto* Part=NewObject<UProceduralMeshComponent>(this);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetCastShadow(false);
            Part->RegisterComponent();
            Chips.Add(Part);Fragments.AddDefaulted();
        }
        int N=Cursor++%36;
        Vale::Mesh M;
        Cube(M,Id,Rand.FRandRange(2,6));
        M.Finish(Chips[N],0,Land);
        FVector V=Rand.VRand();
        Fragments[N]={(FVector(Point)+FVector(.5))*100+V*(Place?65:24),V*170+FVector(0,0,120),.36f};
        Chips[N]->SetVisibility(true);
    }
}

void AValePawn::Animate(float Dt)
{
    using namespace Vale;
    while(Shafts.Num()<Arrows.Num())
    {
        auto* Shaft=NewObject<UProceduralMeshComponent>(this);
        Shaft->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Shaft->RegisterComponent();
        Mesh M;
        M.Box({-38,0,0},{34,.8,.8},Oak);
        M.Box({-5,0,0},{4,2,2},Jade);
        M.Box({-1,0,0},{1,1,1},MotionRimColor);
        M.Box({-66,0,0},{6,.6,3},Brass);
        M.Box({-66,0,0},{6,3,.6},Brass);
        M.Finish(Shaft,0,Land);
        Shafts.Add(Shaft);
    }
    for(int I=0;I<Shafts.Num();I++)
    {
        Shafts[I]->SetVisibility(I<Arrows.Num());
        if(I<Arrows.Num())
        {
            const auto& A=Arrows[I];
            FRotator Dir=A.Velocity.Rotation();
            Dir.Roll=A.Age*270;
            Shafts[I]->SetWorldLocationAndRotation(A.Tip*100,Dir);
        }
    }
    for(int I=0;I<Fragments.Num();I++)
    {
        auto& F=Fragments[I];
        if(F.Life<=0)continue;
        F.Life-=Dt;
        if(F.Life<=0){Chips[I]->SetVisibility(false);continue;}
        F.Vel.Z-=980*Dt;
        FVector P=F.Pos+F.Vel*Dt;
        if(At({FMath::FloorToInt32(P.X/100),FMath::FloorToInt32(P.Y/100),FMath::FloorToInt32(P.Z/100)}))F.Vel*=-.26;
        else F.Pos=P;
        Chips[I]->SetWorldLocationAndRotation(F.Pos,FRotator(420*F.Life,180*F.Life,I*19));
        Chips[I]->SetWorldScale3D(FVector(FMath::Min(1.f,F.Life*7)));
    }
    int Id=Equipped?int(Count)+Gear:HeldBlock();
    if(Id!=HandId){BuildHands(Id);SwapTime=.22f;}
    bool Visible=!Menu && !FallenScout();
    Forearm->SetVisibility(Visible && !Third && Equipped);
    Held->SetVisibility(Visible);
    Guard->SetVisibility(Visible && (HeavyGrip()?!Third:Own(Shield)));
    Cord->SetVisibility(Visible && Equipped && (Gear==Bow || Gear==Volley));
    if(!Visible){Strokes.Reset();if(NearRibbon)NearRibbon->SetVisibility(false);if(FarRibbon)FarRibbon->SetVisibility(false);return;}
    Raise=FMath::FInterpConstantTo(Raise,Blocking?1.f:0.f,Dt,6.f);
    Recoil=FMath::Max(0.f,Recoil-Dt*5);
    SwapTime=FMath::Max(0.f,SwapTime-Dt);
    Weight=FMath::FInterpTo(Weight,Ground?FMath::Min(1.f,float(Speed.Size2D()/6)):0.f,Dt,8.f);
    auto Turn=(Data->Look-Previous).GetNormalized();
    Previous=Data->Look;
    Lag=(Lag+FVector2D(-Turn.Yaw,-Turn.Pitch)*.13).GetClampedToMaxSize(3.)*FMath::Exp(-12*Dt);
    double Lift=FMath::SmoothStep(0.f,1.f,Raise);
    double Arc=Swing>.22f?-.15*FMath::SmoothStep(0.f,.035f,.255f-Swing):
        Swing>.18f?1.-1.15*FMath::SmoothStep(.18f,.22f,Swing):FMath::SmoothStep(0.f,.18f,Swing);
    double Bob=FMath::Sin(Walk)*Weight*1.3+.33*FMath::Sin(NatureTime*2.2);
    double Sway=FMath::Cos(Walk*.5)*Weight*1.6;
    bool Thrust=Equipped && Gear==Lance;
    bool Archery=Equipped && (Gear==Bow || Gear==Volley);
    int Code=AttackCode();
    if(Archery || Code)Arc=0;
    FVector Eye=Data->Feet*100+FVector(0,0,161+FMath::Sin(Walk)*2);
    FTransform Frame(Data->Look,Eye);
    FVector Grip(53+Arc*(Thrust?27:12),31+Lag.X+Sway-Arc*17-Charge*24,-20+Bob+Lag.Y+Arc*8+Charge*15-12*Lift-18*SwapTime/.22);
    FRotator Rot(Archery?0:Thrust?-67-18*Arc:-26-66*Arc,Archery?-8:-17-Arc*14,Archery?12-Charge*10:8-Arc*23);
    if(Archery)Grip.X+=13;
    if(Equipped && Gear==Staff){
        double Pulse=FMath::Sin(PI*FMath::Clamp(Swing/.18f,0.f,1.f));
        Grip=FVector(49-6*Pulse,29+Lag.X+Sway,-23+Bob-3*Pulse);
        Rot=FRotator(-33-14*Arc+10*Pulse,-12,5);
    }
    FVector Off(58-Recoil*4,-48+16*Lift+Sway,-38+18*Lift+Bob);
    if(Third)
    {
        Frame=FTransform(FRotator(0,Data->Look.Yaw,0),Data->Feet*100);
        Grip=FVector(18+20*Arc,34,54+16*Arc);
        Off=FVector(22+15*Lift,-34+18*Lift,65+18*Lift);
    }
    if(Third && Equipped && Gear==Staff && Limbs.IsValidIndex(3)){
        Grip=Limbs[3]->GetRelativeTransform().TransformPosition(FVector(3,34,-48));
        Rot=FRotator(-28-48*Arc,0,0);
    }
    // Keep the grip on the walking hand between strikes as well.
    const bool ArmedThird=Third && Equipped && (Archery || Blows::Melee(Gear));
    const bool Cutting=Equipped && (Gear==Blade || Gear==Hammer);
    const double Run=Cutting?Weight*(1-Lift):0;
    const double Pump=FMath::Sin(Walk)*Run;
    double SwingBlend=0;
    if(Code || ArmedThird || Cutting){
        Blows::Pose Stroke(Code?Code:Blows::Encode(Gear,0,1));
        SwingBlend=Stroke.Active;
        if(Third){
            Frame=Explorer->GetComponentTransform();
            auto* Arm=Limbs[3].Get();
            Grip=Arm->GetRelativeTransform().TransformPosition(FVector(3,34,-48));
            Rot=Stroke.WeaponRotation();
            if(Cutting)Rot.Pitch-=Run*(29+6*FMath::Sin(Walk-.48))*(1-SwingBlend);
        }else{
            if(!Archery || !Drawing)Grip+=Stroke.Grip;
            Rot+=FRotator(Stroke.Pitch,Stroke.Yaw,Stroke.Roll);
            // Keep the guard clear of the crossing hand and the spear off the sightline.
            if(Thrust){
                Grip.Y+=7*Stroke.Drive;
                Rot.Yaw-=6*Stroke.Drive;
            }else if(Cutting){
                // Lower the point alongside the runner. Offset grip and blade
                // timing so the tip trails the arm on each change of direction.
                double CarryWeight=1-SwingBlend;
                Grip+=FVector(-6*Pump,-4*Run+2*Pump,-6*Run+2*Pump)*CarryWeight;
                // Keep the tip above the hilt at contact. Looking straight
                // down the blade makes the first-person slash disappear.
                Grip.Z-=SwingBlend*(Gear==Blade?8:5);
                Rot=FRotator(-29+Stroke.Pitch+(Gear==Blade?28:17)*SwingBlend,Stroke.Yaw,Stroke.Roll);
                Rot.Pitch-=(30*Run+8*FMath::Sin(Walk-.46)*Run)*CarryWeight;
                Rot.Yaw+=(12+9*Pump-14*Run)*CarryWeight;
                Rot.Roll+=(11+5*Pump)*CarryWeight;
                Rot=Stroke.FaceFirst(Rot);
                Off.Y-=SwingBlend*15;
                Off.Z-=SwingBlend*9;
            }
            Off.Y-=Stroke.Drive*5;Off.Z+=Stroke.Wind*4;
        }
    }
    for(auto* Part:{Held.Get(),Guard.Get(),Cord.Get()})
    {
        auto Type=Third?EFirstPersonPrimitiveType::None:EFirstPersonPrimitiveType::FirstPerson;
        if(Part->FirstPersonPrimitiveType!=Type)Part->SetFirstPersonPrimitiveType(Type);
    }
    // The close-up first-person models are smaller than the patrol weapons.
    double HeldScale=Third && Equipped && Gear==Staff?1.95:ArmedThird && !Archery?(Gear==Blade?2.:1.65):1.;
    if(HeavyGrip() && !Third){
        Grip+=FVector(Thrust?-5:-3,-9,-3)+FVector(4,-7,24-Recoil*4)*Lift;
        Rot.Roll+=58*Lift;
    }else if(HeavyGrip() && Third && Limbs.IsValidIndex(2) && Limbs[2]){
        Rot.Roll+=22*(1-SwingBlend)+32*Lift;
        Limbs[2]->SetRelativeTransform(Blows::SupportArm(Grip+Rot.RotateVector(FVector(0,0,Blows::FrontGrip(Gear)*HeldScale))));
    }
    if(Forearm->IsVisible()){
        // The wrist follows the grip, but the elbow stays below the right edge of the view.
        FVector Elbow(8,37-18*SwingBlend,-43);
        if(Cutting)Elbow.Y+=FMath::Clamp(Grip.Y-25.,-40.,25.)*.28*SwingBlend;
        FVector Reach=Grip-Elbow;
        Forearm->SetWorldTransform(FTransform(Reach.Rotation(),Grip,FVector(Reach.Size()/65.,1,1))*Frame);
    }
    FTransform LocalTool(Rot,Grip,FVector(HeldScale));
    Held->SetWorldTransform(LocalTool*Frame);
    if(Code && Blows::Melee(Gear))
        TraceEdge(0,Code,Third?Held->GetComponentTransform():LocalTool,Blows::Edge(Gear),SwingPower(Gear,ChainIndex),!Third);
    PaintStrokes(Frame);
    if(HeavyGrip() && !Third){
        FVector Hand=LocalTool.TransformPosition(FVector(0,0,Blows::FrontGrip(Gear)));
        FVector Reach=Hand-FVector(9,-32,-43);
        Guard->SetWorldTransform(FTransform(Reach.Rotation(),Hand,FVector(Reach.Size()/62.,1,1))*Frame);
    }else Guard->SetWorldTransform(FTransform(FRotator(Recoil*14,-30+25*Lift,8),Off)*Frame);
    if(Archery)
    {
        Cord->SetWorldTransform(Held->GetComponentTransform());
    }
    if(Archery && BuiltCharge!=Charge)
    {
        BuiltCharge=Charge;
        Mesh Line;
        double Pull=-13-17*Charge;
        for(int D:{-1,1})
        {
            int Start=Line.Vertices.Num();
            FVector Axis(-11-Pull,2.7,D*26.);
            Line.Box({0,0,0},{Axis.Size()/2,.18,.18},MotionRimColor);
            auto Q=Axis.ToOrientationQuat();
            for(int I=Start;I<Line.Vertices.Num();I++)
            {
                Line.Vertices[I]=Q.RotateVector(Line.Vertices[I])+Axis*.5+FVector(Pull,-2.7,0);
                Line.Normals[I]=Q.RotateVector(Line.Normals[I]);
            }
        }
        Line.Box({Pull+22,-2.7,0},{22,.5,.5},Brass);
        Line.Box({Pull+44,-2.7,0},{2,1,1},Jade);
        Line.Finish(Cord,0,Land);
    }
    Cam->FieldOfView=FMath::FInterpTo(Cam->FieldOfView,91.f-Charge*9+Weight*2,Dt,9);
}
