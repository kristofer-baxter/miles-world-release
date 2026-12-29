#include "StrikeMotion.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

void AValePawn::CancelMelee()
{
    ChainGear=-1;StrikeLead=FollowTime=ChainTime=BufferTime=0;ChainIndex=0;
}

void AValePawn::BeginMelee()
{
    ChainIndex=ChainGear==Gear && ChainTime>0?(ChainIndex+1)%3:0;
    ChainGear=Gear;BufferTime=FollowTime=Swing=0;
    float Base=Gear==Vale::Hammer?.45f:Gear==Vale::Lance?.18f:.18f;
    ThrustAxis=FRotator(0,Data->Look.Yaw,0).Vector();
    StrikeLead=ImpactIn=Base*(ChainIndex==1?.85f:ChainIndex==2?1.23f:1.f);
}

int AValePawn::AttackCode() const
{
    if(!Equipped || Blocking || Menu)return 0;
    if(Drawing)return Blows::Encode(Gear,0,Charge*.82f-1.f);
    if(ChainGear!=Gear)return 0;
    if(Pending && StrikeLead>0)return Blows::Encode(Gear,ChainIndex,-ImpactIn/StrikeLead);
    if(FollowTime>0)return Blows::Encode(Gear,ChainIndex,1-FollowTime/FollowLength);
    return 0;
}

void AValePawn::PosePatrol(int Id,int Code)
{
    int First=(Id-53)*4;
    if(First<0 || !PatrolParts.IsValidIndex(First+3) || !PatrolParts[First])return;
    auto& A=Herd[Id];
    const int Weapon=Vale::PatrolGear(A,Id).Weapon;
    Blows::Pose Stroke(Code?Code:Blows::Encode(Weapon,0,1));
    double Pump=FMath::Sin(A.Phase)*9*(1-Stroke.Drive);
    FRotator AttackArm(13+Pump+Stroke.Arm*.88,Stroke.Yaw*.51,-5+Stroke.Roll*.14);
    FRotator GuardArm(19-Pump+Stroke.Wind*28-Stroke.Drive*12,8,6);
    FVector Right(0,31,118),Left(0,-31,118);
    PatrolParts[First]->SetRelativeLocationAndRotation(Right,AttackArm);
    PatrolParts[First+1]->SetRelativeLocationAndRotation(Left,GuardArm);
    auto* Tool=PatrolParts[First+2].Get();
    FVector Grip=Right+AttackArm.RotateVector(FVector(9,3,-42));
    if(Stroke.Sweep()){
        FVector Rest=Right+FRotator(27+Pump,0,-5).RotateVector(FVector(0,0,-44));
        Grip=FMath::Lerp(Rest,Stroke.Hand+FVector(0,0,18),Stroke.Active);
        FVector ToHand=Grip-Right;
        PatrolParts[First]->SetRelativeRotation(FQuat::FindBetweenNormals(FVector(0,0,-1),ToHand.GetSafeNormal()));
        PatrolParts[First]->SetRelativeScale3D(FVector(1,1,ToHand.Size()/44.));
    }else PatrolParts[First]->SetRelativeScale3D(FVector::OneVector);
    if(A.HeavyGrip){
        if(Weapon==Vale::Lance)Grip.Y-=13;
        FVector Reach=Grip+Stroke.WeaponRotation().RotateVector(FVector(0,0,Weapon==Vale::Lance?38.:29.))-Left;
        PatrolParts[First+1]->SetRelativeRotation(FQuat::FindBetweenNormals(FVector(0,0,-1),Reach.GetSafeNormal()));
        PatrolParts[First+1]->SetRelativeScale3D(FVector(1,1,Reach.Size()/44.));
    }else PatrolParts[First+1]->SetRelativeScale3D(FVector::OneVector);
    Tool->SetRelativeLocationAndRotation(Grip,Stroke.WeaponRotation());
    TraceEdge(Id,Code,Tool->GetComponentTransform(),Weapon==Vale::Lance?116:Weapon==Vale::Hammer?72:68,Vale::PatrolGear(A,Id).Damage);
    if(auto* Shield=PatrolParts[First+3].Get()){
        Shield->SetRelativeLocationAndRotation(Left+GuardArm.RotateVector(FVector(16,-8,-37)),
            FRotator(-10+Stroke.Wind*14,-17-Stroke.Drive*22,0));
    }
}

void AValePawn::PoseFighter(int Id,int Code)
{
    if(!Limbs.IsValidIndex(Id*4+3) || !Limbs[Id*4+3])return;
    auto* Arm=Limbs[Id*4+3].Get();
    if(!Code && Id==0 && Equipped && !Blocking && (Gear==Vale::Blade || Gear==Vale::Hammer))
        Code=Blows::Encode(Gear,0,1);
    if(!Code){
        if(Id>=9 && ScoutWeapons.IsValidIndex(Id) && ScoutWeapons[Id])ScoutWeapons[Id]->SetVisibility(false);
        return;
    }
    Blows::Pose Stroke(Code);
    FRotator Rotation(Stroke.Arm,Stroke.Yaw*.5,-4+Stroke.Roll*.18);
    // Rig places the joint at the spine. Compensate so the shoulder stays fixed.
    FVector Pivot(0,34,0);
    Arm->SetRelativeLocationAndRotation(FVector(0,34,100)-Rotation.RotateVector(Pivot),Rotation);
    if(Stroke.Sweep()){
        // Keep a bent carry and let the forearm pump opposite the leading leg.
        double Stride=Id?0.:Gait*FMath::Sin(Walk);
        FVector Shoulder(0,34,100);
        FVector Rest=Shoulder+FRotator(28-18*Stride,0,-5).RotateVector(FVector(0,0,-48));
        FVector Delta=FMath::Lerp(Rest,Stroke.Hand,Stroke.Active)-Shoulder;
        FQuat AimArm=FQuat::FindBetweenNormals(FVector(0,0,-1),Delta.GetSafeNormal());
        Arm->SetRelativeTransform(FTransform(AimArm,Shoulder-AimArm.RotateVector(Pivot),FVector(1,1,Delta.Size()/48)));
        auto* Body=Arm->GetAttachParent();
        // PoseWalker reset the feet this frame. Counter-rotate below the waist.
        Body->AddLocalRotation(FRotator(0,Stroke.Twist,0));
        for(int J=0;J<2;J++)if(auto* Leg=Limbs[Id*4+J].Get())
            Leg->AddLocalRotation(FRotator(0,-Stroke.Twist*.75,0));
    }
    // Open the stance for a thrust, with the rear foot pushing back. PoseWalker
    // restores the base stride every frame. This never moves the collision body.
    if(Stroke.Gear==Vale::Lance || Stroke.Gear==Vale::Hammer){
        double Step=Stroke.Gear==Vale::Lance?26*Stroke.Drive:12*Stroke.Wind+8*Stroke.Drive;
        for(int J=0;J<2;J++){
            auto* Foot=Limbs[Id*4+J].Get();
            FRotator Angle=Foot->GetRelativeRotation();
            Angle.Pitch=FMath::Clamp(Angle.Pitch+(J?Step:-Step),-50.,50.);
            Foot->SetRelativeRotation(Angle);
        }
    }
    if(Id<9)return;
    if(ScoutWeapons.Num()<=Id)ScoutWeapons.SetNum(Id+1);
    auto& Tool=ScoutWeapons[Id];
    if(!Tool){
        Tool=NewObject<UProceduralMeshComponent>(this);
        Tool->SetupAttachment(Arm->GetAttachParent());
        Tool->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Tool->RegisterComponent();
    }
    if(Tool->ComponentTags.IsEmpty() || Tool->ComponentTags[0].GetNumber()!=Stroke.Gear+1){
        Tool->ComponentTags={FName(TEXT("Weapon"),Stroke.Gear+1)};
        Vale::Mesh M;
        const FColor Oak(103,41,9,40),Metal(154,198,220,48),Gold(238,121,12,50);
        if(Stroke.Gear==Vale::Bow || Stroke.Gear==Vale::Volley){
            M.Box({0,0,0},{4,3,31},Oak);
            for(int D:{-1,1})M.Box({-6,0,D*32.},{10,3,4},Gold);
            M.Box({-15,0,0},{1,1,32},Metal);
        }else if(Stroke.Gear==Vale::Staff){
            M.Box({0,0,9},{4,4,55},FColor(51,14,86,65));
            M.Box({0,0,58},{13,5,4},Gold);
            M.Box({0,0,71},{7,7,11},FColor(161,21,255,255));
            M.Box({0,0,73},{4,8,6},FColor(230,119,255,255));
        }else if(Stroke.Gear==Vale::Blade){
            M.Box({0,0,0},{3,3,12},Oak);M.Box({0,0,10},{13,3,3},Gold);
            M.Box({0,0,41},{6,2,29},Metal);
        }else{
            bool Long=Stroke.Gear==Vale::Lance;
            M.Box({0,0,Long?33.:26.},{3.4,3.4,Long?53.:46.},Oak);
            M.Box({0,0,Long?101.:72.},Long?FVector(7,7,16):FVector(31,15,16),Gold);
        }
        M.Finish(Tool,0,Land);
    }
    Tool->SetVisibility(true);
    FVector Grip=Arm->GetRelativeTransform().TransformPosition(FVector(3,34,-48));
    FRotator Facing=Stroke.WeaponRotation();
    if(Vale::TwoHanded(Stroke.Gear) && Limbs[Id*4+2]){
        Facing.Roll+=22*(1-Stroke.Active);
        Limbs[Id*4+2]->SetRelativeTransform(Blows::SupportArm(Grip+Facing.RotateVector(FVector(0,0,Blows::FrontGrip(Stroke.Gear)*1.65))));
    }
    Tool->SetRelativeLocationAndRotation(Grip,Facing);
    TraceEdge(-Id,Code,Tool->GetComponentTransform(),Vale::TwoHanded(Stroke.Gear)?Blows::Edge(Stroke.Gear)*1.65:70,SwingPower(Stroke.Gear,Stroke.Beat));
}
