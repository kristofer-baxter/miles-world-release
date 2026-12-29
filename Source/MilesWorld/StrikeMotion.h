#pragma once
#include "PatrolGear.h"

namespace Blows {
// Local centimetres from the rear hand, shared by view model, grips and trails.
constexpr double SpearSocket=52, PointLength=19, MaulHead=44;
inline double FrontGrip(int Tool){return Tool==Vale::Lance?29.:20.;}
inline double Edge(int Tool){return Tool==Vale::Lance?SpearSocket+PointLength:Tool==Vale::Hammer?MaulHead:40.;}

// Rotate about the shoulder, compensating for the limb origin at the spine.
inline FTransform SupportArm(FVector Hand){
    FVector Shoulder(0,-34,100),Delta=Hand-Shoulder;
    FQuat Turn=FQuat::FindBetweenNormals(FVector(0,0,-1),Delta.GetSafeNormal());
    return FTransform(Turn,Shoulder-Turn.RotateVector(FVector(0,-34,0)),FVector(1,1,Delta.Size()/48.));
}
inline bool Melee(int Gear){return Gear==Vale::Blade || Gear==Vale::Lance || Gear==Vale::Hammer;}
// -1 starts preparation, zero is the gameplay hit, +1 finishes recovery.
// Reserve zero on the network for ordinary locomotion.
inline int Encode(int Gear,int Beat,float Phase){
    return 1+(Gear*3+Beat)*201+FMath::RoundToInt32(100*FMath::Clamp(Phase+1,0.f,2.f));
}
inline int PatrolCode(const Vale::Critter& A,int Id){
    if(!A.Scout())return 0;
    Vale::PatrolGear Kit(A,Id);
    float Draw=FMath::Max(A.ClashDraw,A.Windup);
    if(Draw>0)return Encode(Kit.Weapon,A.Beat,-Draw/Kit.Draw);
    return A.StrikePose>0?Encode(Kit.Weapon,A.Beat,1-A.StrikePose/.48f):0;
}
struct Pose {
    int Gear,Beat;
    double Wind=0,Drive=0,Carry=0,Arm=0,Yaw=0,Roll=0,Pitch=0;
    FVector Grip{},Hand{};
    double Twist=0,Active=0;
    bool Sweep() const {return Gear==Vale::Hammer || Gear==Vale::Blade;}
    explicit Pose(int Code){
        Gear=(Code-1)/603;Beat=((Code-1)/201)%3;
        double T=((Code-1)%201-100)*.01;
        auto Ease=[T](double A,double B){return FMath::SmoothStep(A,B,T);};
        bool Bow=Gear==Vale::Bow || Gear==Vale::Volley;
        double Finish=1-Ease(.22,1.);
        Wind=Ease(-1.,-.52)*(1-Ease(-.49,.01));
        Drive=Ease(-.49,0)*Finish;
        Carry=Ease(-.015,.22)*Finish;
        double Side=Beat==1?-1.:1.;

        if(Bow){
            double Pull=Ease(-1.,-.15)*(1-Ease(0,.3));
            Arm=76*Pull+36*Drive;
            Pitch=-10*Drive;Roll=Beat==1?12*Pull:-6*Pull;
            Grip=FVector(-9*Drive+4*Carry,0,4*Drive);
        }else if(Gear==Vale::Lance){
            // Set the point first, extend the arm, then recover along the same line.
            double Set=Ease(-1.,-.54)*(1-Ease(.45,.94));
            Drive=Ease(-.62,.01)*(1-Ease(.16,.83));
            double Reach=Beat==2?43.:Beat==1?34.:28.;
            Arm=-13*Wind+96*Drive;
            Pitch=-15*Set-7*Drive;
            Yaw=Side*5*Wind+3*Drive;
            Roll=-6*Set;
            Grip=FVector(-8*Wind+Reach*Drive,-9*Set-9*Drive,Side*3*Wind+10*Drive);
        }else if(Sweep()){
            // Timings are relative to impact. Hands lead the head of the tool.
            // The return cut mirrors the opening cut. Finish on a steeper diagonal.
            const bool Heavy=Gear==Vale::Hammer;
            const double High=Beat==2?1.:0.;
            const double Start=Heavy?-.42:-.62;
            const double End=Heavy?.22:.31;
            Active=Ease(-1.,Start)*(1-Ease(End,.98));
            auto SweepAt=[&](double Time){
                // Accelerate into the centre, then coast to the opposite hip.
                double U=Time<0?Time/-Start:Time/End;
                return FMath::Sin(FMath::Clamp(U,-1.,1.)*PI*.5);
            };
            const double Head=SweepAt(T),Hands=SweepAt(T+(Heavy?.045:.065));
            const double Lift=High*14+(Heavy?7:0);
            Wind=Active*FMath::Max(0.,-Hands);
            Carry=Active*FMath::Max(0.,Hands);
            Drive=Active*(1-Hands*Hands);
            Twist=-Side*(Heavy?39:30)*SweepAt(T+.088)*Active;
            // Close-up hilt coordinates relative to the default carry.
            Grip=FVector(13*Drive-6*Wind+6*Carry,
                (Heavy?-22:-31)*Active-Side*(Heavy?26:30)*Hands*Active,
                (12-(12+Lift*.64)*Hands)*Active-6*Carry);
            // Body-space hand target. The spine contributes the rest of the arc.
            Hand=FVector(33+10*Drive,Heavy?12.:23.,88);
            Hand.Y-=Side*(Heavy?13:19)*Hands;
            Hand.Z+=11*Drive-Hands*(15+Lift);
            Pitch=(-52-(17+Lift)*Head)*Active;
            Yaw=-Side*(Heavy?65:72)*Head*Active;
            Roll=Heavy?0.:-Side*36*Active;
            Arm=50*Active+42*Drive;
        }
    }
    // Twist about the handle so a brass end cap leads the diagonal swing.
    // Local X points down the face normal, local Z runs along the handle.
    FRotator FaceFirst(FRotator Base) const {
        if(Gear!=Vale::Hammer || Active<=0)return Base;
        const double Down=Beat==2?38.:24.;
        const double Across=(Beat==1?1.:-1.)*65.;
        const double Angle=FMath::Atan2(Across,Down)*Active;
        return (Base.Quaternion()*FQuat(FVector::UpVector,Angle)).Rotator();
    }
    FRotator WeaponRotation() const {
        if(Sweep())return FaceFirst(FRotator(-29+Pitch,Yaw-Twist,Roll));
        if(Gear==Vale::Bow || Gear==Vale::Volley)return FRotator(Pitch,Yaw,Roll);
        return FRotator((Gear==Vale::Lance?-62:-22)+Pitch,Yaw,Roll);
    }
};
}
